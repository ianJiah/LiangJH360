// Burn - Rom Loading module
#include "burnint.h"

struct BurnRomStreamCtx {
	UINT8* Dest;
	INT32  z;
	INT32  nGap;
	INT32  nGroup;
	INT32  nUnitSize;
	INT32  nInvert;
	INT32  nByteswap;
	INT32  nReverse;
	INT32  nXor;
	INT32  nNibbles;
	INT32  nNibblesHiLo;
	INT32  nFlags;
	INT32  nPendingLen;
	UINT8  Pending[16];
};

static void BurnRomStreamEmitUnit(BurnRomStreamCtx* ctx, const UINT8* unit, INT32 validBytes)
{
	UINT8* Dest = ctx->Dest;
	INT32 z = ctx->z;
	for (INT32 sub = 0; sub < validBytes; sub += ctx->nGroup, z += ctx->nGap) {
		if (ctx->nNibbles) {
			UINT8 v = unit[sub ^ ctx->nByteswap] ^ ctx->nInvert;
			Dest[z + 0] = v & 0xf;
			Dest[z + 1] = v >> 4;
		} else if (ctx->nNibblesHiLo) {
			UINT8 v = unit[sub ^ ctx->nByteswap] ^ ctx->nInvert;
			if (ctx->nFlags & LD_HI_NIBBLE) {
				Dest[z] = (Dest[z] & 0x0f) | (v << 4);
			} else {
				Dest[z] = (Dest[z] & 0xf0) | (v & 0xf);
			}
		} else if (ctx->nReverse) {
			for (INT32 j = 0; j < ctx->nGroup; j++) {
				INT32 nXorData = ctx->nInvert;
				if (ctx->nXor) nXorData ^= Dest[z + j];
				Dest[z + j] = unit[(sub + ((ctx->nGroup - 1) - j)) ^ ctx->nByteswap] ^ nXorData;
			}
		} else {
			for (INT32 j = 0; j < ctx->nGroup; j++) {
				INT32 nXorData = ctx->nInvert;
				if (ctx->nXor) nXorData ^= Dest[z + j];
				Dest[z + j] = unit[(sub + j) ^ ctx->nByteswap] ^ nXorData;
			}
		}
	}
	ctx->z = z;
}

static INT32 __cdecl BurnRomStreamCallback(const UINT8* pChunk, INT32 nChunkLen, void* pRawCtx)
{
	BurnRomStreamCtx* ctx = (BurnRomStreamCtx*)pRawCtx;
	INT32 pos = 0;

	// Fast path for PGM2 / 16-bit interleaved loads (LD_GROUP(2), nGap=4, no extra transforms)
	if (ctx->nGroup == 2 && ctx->nGap == 4 && !ctx->nByteswap && !ctx->nInvert &&
		!ctx->nReverse && !ctx->nXor && !ctx->nNibbles && !ctx->nNibblesHiLo)
	{
		UINT8* Dest = ctx->Dest;
		INT32 z = ctx->z;
		if (ctx->nPendingLen == 1 && nChunkLen >= 1) {
			Dest[z + 0] = ctx->Pending[0];
			Dest[z + 1] = pChunk[0];
			z += 4;
			ctx->nPendingLen = 0;
			pos = 1;
		}
		while (pos + 2 <= nChunkLen) {
			Dest[z + 0] = pChunk[pos + 0];
			Dest[z + 1] = pChunk[pos + 1];
			z += 4;
			pos += 2;
		}
		if (pos < nChunkLen) {
			ctx->Pending[0] = pChunk[pos];
			ctx->nPendingLen = 1;
		}
		ctx->z = z;
		return 0;
	}

	const INT32 unitSize = ctx->nUnitSize;
	if (ctx->nPendingLen > 0) {
		while (ctx->nPendingLen < unitSize && pos < nChunkLen) {
			ctx->Pending[ctx->nPendingLen++] = pChunk[pos++];
		}
		if (ctx->nPendingLen == unitSize) {
			BurnRomStreamEmitUnit(ctx, ctx->Pending, unitSize);
			ctx->nPendingLen = 0;
		}
	}

	while (pos + unitSize <= nChunkLen) {
		BurnRomStreamEmitUnit(ctx, pChunk + pos, unitSize);
		pos += unitSize;
	}

	while (pos < nChunkLen) {
		ctx->Pending[ctx->nPendingLen++] = pChunk[pos++];
	}

	return 0;
}

// Load a rom and separate out the bytes by nGap
// Dest is the memory block to insert the rom into
INT32 BurnLoadRomExt(UINT8 *Dest, INT32 i, INT32 nGap, INT32 nFlags)
{
	INT32 nRet = 0, nLen = 0;
	struct BurnRomInfo ri;

	if (BurnExtLoadRom == NULL) return 1; // Load function was not defined by the application

	// Find the length of the rom (as given by the current driver)
	{
		ri.nType = 0;
		ri.nLen = 0;
		BurnDrvGetRomInfo(&ri,i);
		if (ri.nType == 0) return 0; // Empty rom slot - don't load anything and return success
		nLen = ri.nLen;
	}

	char* RomName = ""; //added by emufan
	BurnDrvGetRomName(&RomName, i, 0);

	if (nLen <= 0) return 1;

	if ((nGap>1) || (nFlags & LD_NIBBLES) || (nFlags & LD_XOR) || (nFlags & (LD_HI_NIBBLE | LD_LO_NIBBLE)))
	{
		INT32 nGroup = (LD_GROUP(nFlags) > 0) ? LD_GROUP(nFlags) : 1;
		INT32 nInvert = (nFlags & LD_INVERT) ? 0xff : 0;
		INT32 nByteswap = (nFlags & LD_BYTESWAP) ? 1 : 0;
		INT32 nReverse = (nGroup > 1) ? (nFlags & LD_REVERSE) : 0;
		INT32 nXor = (nFlags & LD_XOR) ? 1 : 0;
		INT32 nNibbles = (nFlags & LD_NIBBLES) ? 1 : 0;
		INT32 nNibblesHiLo = (nFlags & (LD_HI_NIBBLE | LD_LO_NIBBLE)) ? 1 : 0;

		if (nNibbles) { nGroup = 1; nGap = 2; }

		// Stream directly through a small chunk buffer when possible (avoids full-ROM temp alloc on memory-constrained hosts like Xbox 360)
		INT32 nUnitSize = (nGroup > 1) ? nGroup : (nByteswap ? 2 : 1);
		if (!bDoIpsPatch && BurnExtLoadRomStream != NULL &&
			nUnitSize <= (INT32)sizeof(((BurnRomStreamCtx*)0)->Pending) &&
			!(nByteswap && nGroup > 1 && (nGroup & 1)))
		{
			BurnRomStreamCtx ctx;
			memset(&ctx, 0, sizeof(ctx));
			ctx.Dest = Dest;
			ctx.nGap = nGap;
			ctx.nGroup = nGroup;
			ctx.nUnitSize = nUnitSize;
			ctx.nInvert = nInvert;
			ctx.nByteswap = nByteswap;
			ctx.nReverse = nReverse;
			ctx.nXor = nXor;
			ctx.nNibbles = nNibbles;
			ctx.nNibblesHiLo = nNibblesHiLo;
			ctx.nFlags = nFlags;

			INT32 nStreamRet = BurnExtLoadRomStream(i, nLen, BurnRomStreamCallback, &ctx);
			if (nStreamRet == 0) {
				if (ctx.nPendingLen > 0) {
					memset(ctx.Pending + ctx.nPendingLen, 0, nUnitSize - ctx.nPendingLen);
					BurnRomStreamEmitUnit(&ctx, ctx.Pending, ctx.nPendingLen);
				}
				return 0;
			}
			if (nStreamRet > 0) {
				return 1;
			}
			// nStreamRet < 0: unsupported archive type (e.g. 7z), fall back to full-buffer path
		}

		// Use temporary memory to load ROM, ips patching is also done here, enough space must be reserved.
		if (bDoIpsPatch) {
			if (0 == nIpsMemExpLen[EXP_FLAG]) {			// Unspecified nIpsMemExpLen[LOAD_ROM].
				IpsApplyPatches(NULL, RomName, ri.nCrc, true);	// Get the maximum offset of ips.
				if (nIpsMemExpLen[LOAD_ROM] > nLen) {	// ips offset is greater than rom length.
					nLen = nIpsMemExpLen[LOAD_ROM];
				}
			} else {									// Customized nIpsMemExpLen[LOAD_ROM].
				nLen += nIpsMemExpLen[LOAD_ROM];
			}
		}

		INT32 nLoadLen = 0;
		UINT8* Load = (UINT8*)BurnMalloc(nLen);
		if (Load == NULL) return 1;
		memset(Load, 0, nLen);

		// Load in the file
		nRet = BurnExtLoadRom(Load, &nLoadLen, i);
		if (bDoIpsPatch) IpsApplyPatches(Load, RomName, ri.nCrc);
		if (nRet != 0) { if (Load) { BurnFree(Load); Load = NULL; } return 1; }

		if (nLoadLen < 0) nLoadLen = 0;
		if (nLoadLen > nLen || bDoIpsPatch) nLoadLen = nLen;

		UINT8 *Src = Load;

		for (INT32 n = 0, z = 0; n < nLoadLen; n += nGroup, z += nGap) {
			if (nNibbles)
			{
				Dest[z + 0] = (Src[n ^ nByteswap] ^ nInvert) & 0xf;
				Dest[z + 1] = (Src[n ^ nByteswap] ^ nInvert) >> 4;
			}
			else if (nNibblesHiLo)
			{
				if (nFlags & LD_HI_NIBBLE) {
					Dest[z] = (Dest[z] & 0x0f) | ((Src[n ^ nByteswap] ^ nInvert) << 4);
				} else {
					Dest[z] = (Dest[z] & 0xf0) | ((Src[n ^ nByteswap] ^ nInvert) & 0xf);
				}
			}
			else
			{
				if (nReverse) {
					for (INT32 j = 0; j < nGroup; j++) {
						INT32 nXorData = nInvert;
						if (nXor) nXorData ^= Dest[z + j];
						Dest[z + j] = Src[(n + ((nGroup - 1) - j)) ^ nByteswap] ^ nXorData;
					}
				} else {
					for (INT32 j = 0; j < nGroup; j++) {
						INT32 nXorData = nInvert;
						if (nXor) nXorData ^= Dest[z + j];
						Dest[z + j] = Src[(n + j) ^ nByteswap] ^ nXorData;
					}
				}
			}
		}

		if (Load) {
			BurnFree(Load);
			Load = NULL;
		}
	} else {
 		// If no XOR, and gap of 1, just copy straight in
		nRet = BurnExtLoadRom(Dest, NULL, i);
		if (bDoIpsPatch) {
			IpsApplyPatches(NULL, RomName, ri.nCrc, true);	// Get the maximum offset of ips. & megadrive needs.
			IpsApplyPatches(Dest, RomName, ri.nCrc);
		}
		if (nRet != 0) return 1;

		if (nFlags & LD_INVERT) {
			for (INT32 n = 0; n < nLen; n++) {
				Dest[n] ^= 0xff;
			}
		}

		if (nFlags & LD_BYTESWAP) {
			BurnByteswap(Dest, nLen);
		}
	}

	return 0;
}

INT32 BurnLoadRom(UINT8 *Dest, INT32 i, INT32 nGap)
{
	return BurnLoadRomExt(Dest, i, nGap, 0);
}

INT32 BurnXorRom(UINT8 *Dest, INT32 i, INT32 nGap)
{
	return BurnLoadRomExt(Dest, i, nGap, LD_XOR);
}

// Separate out a bitfield into Bit number 'nField' of each nibble in pDest
// (end result: each dword in memory carries the 8 pixels of a tile line).
INT32 BurnLoadBitField(UINT8 *pDest, UINT8 *pSrc, INT32 nField, INT32 nSrcLen)
{
	INT32 nPix = 0;

	for (nPix = 0; nPix < (nSrcLen << 3); nPix++)
	{
		INT32 nBit;
		// Get the bitplane pixel value (on or off)
		nBit = (*pSrc) >> (7 - (nPix & 7)); nBit &= 1;
		nBit<<=nField; // Move to correct bit for this field

		// use low nibble for each even pixel
		if ((nPix & 1) == 1) nBit <<= 4; // use high nibble for each odd pixel

		*pDest|=nBit; // OR into destination
		if ((nPix & 1) == 1) pDest++;
		if ((nPix & 7) == 7) pSrc++;
  	}

	return 0;
}


// PGM2 Draw - Video rendering (IGS037 video chip)
// Direct pixel rendering: sprites, BG 32x32 tiles (7bpp), FG 8x8 tiles (4bpp)
// Based on MAME pgm2_v.cpp (David Haywood) adapted to FBNeo conventions
// API: pgm2InitDraw / pgm2ExitDraw / pgm2DoDraw / pgm2SnapshotOam / pgm2SnapshotScroll / pgm2ScanDraw

#include "pgm2.h"
#include "burnint.h"

// ---------------------------------------------------------------------------
// Internal sprite render buffer
//   0x8000 = transparent
//   bit 12 = priority (1=behind BG, 0=in front of BG)
//   bits 11:0 = direct index into Pgm2SpPal[]
// ---------------------------------------------------------------------------
#define PGM2_SPRBUF_W   512
#define PGM2_SPRBUF_H   240

static UINT16 *Pgm2SpriteBuf = NULL;

// Per-row sprite bounds per priority layer (skips empty rows/spans during blit)
static UINT16 s_spr_min_x[2][PGM2_SPRBUF_H];
static UINT16 s_spr_max_x[2][PGM2_SPRBUF_H]; // exclusive (0 = row empty)
static INT32  s_spr_min_y[2];
static INT32  s_spr_max_y[2];                // inclusive (-1 = layer empty)

// Pre-converted palette caches (avoids per-pixel BurnHighCol indirect call)
static UINT32 s_sp_pal_raw[0x1000];
static UINT32 s_sp_pal_col[0x1000];
static UINT32 s_bg_pal_raw[0x0800];
static UINT32 s_bg_pal_col[0x0800];
static UINT32 s_tx_pal_raw[0x0200];
static UINT32 s_tx_pal_col[0x0200];
static INT32  s_pal_bpp = 0;
static UINT32 (__cdecl *s_pal_fn)(INT32, INT32, INT32, INT32) = NULL;

// OAM double-buffer (8KB snapshot taken at vblank)
#define OAM_SNAPSHOT_SIZE  0x2000
static UINT8  OamSnapshot[OAM_SNAPSHOT_SIZE];

// Scroll/lineram snapshot (captured at vblank before IRQ fires)
#define LINERAM_SNAPSHOT_SIZE 0x400
static UINT8  SnapLineRAM[LINERAM_SNAPSHOT_SIZE];
static UINT32 SnapBgScroll;    // VideoRegs[0] at 0x30120000
static UINT32 SnapFgScroll;    // VideoRegs[2] at 0x30120008
static UINT32 SnapVidMode;     // VideoRegs[3] at 0x3012000C

// ROM geometry cached at init
static UINT32 nSprMaskBase;    // byte offset in SprROM where mask data starts
static UINT32 nSprMaskLen;     // total mask data bytes
static UINT32 nSprColBase;     // byte offset in SprROM where colour data starts
static UINT32 nSprColLen;      // total colour data bytes
static UINT32 nBgRomLen;       // BG tile ROM length

// ---------------------------------------------------------------------------
// Palette conversion cache (called once per frame)
// ---------------------------------------------------------------------------
static void pgm2_sync_pal(const UINT32 *src, UINT32 *raw_cache, UINT32 *col_cache,
	INT32 count, bool force)
{
	if (!src) return;
	UINT32 (__cdecl *conv)(INT32, INT32, INT32, INT32) = BurnHighCol;
	if (force) {
		for (INT32 i = 0; i < count; i++) {
			UINT32 raw = src[i];
			raw_cache[i] = raw;
			UINT32 rgb = BURN_ENDIAN_SWAP_INT32(raw);
			col_cache[i] = conv((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF, 0);
		}
	} else {
		for (INT32 i = 0; i < count; i++) {
			UINT32 raw = src[i];
			if (raw != raw_cache[i]) {
				raw_cache[i] = raw;
				UINT32 rgb = BURN_ENDIAN_SWAP_INT32(raw);
				col_cache[i] = conv((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF, 0);
			}
		}
	}
}

// ---------------------------------------------------------------------------
// Init / Exit
// ---------------------------------------------------------------------------

void pgm2InitDraw()
{
	GenericTilesInit();
	GenericTilesClearClip();

	Pgm2SpriteBuf = (UINT16*)BurnMalloc(PGM2_SPRBUF_W * PGM2_SPRBUF_H * sizeof(UINT16));

	// Cache ROM geometry for sprite mask/colour windows
	nSprMaskBase = (Pgm2MaskROMOffset > 0) ? (UINT32)Pgm2MaskROMOffset : 0u;
	nSprMaskLen  = (Pgm2MaskROMLen > 0) ? (UINT32)Pgm2MaskROMLen : 0u;
	nSprColBase  = (Pgm2ColourROMOffset > 0) ? (UINT32)Pgm2ColourROMOffset : 0u;
	nSprColLen   = (Pgm2SprROMLen > (INT32)nSprColBase)
		? (UINT32)(Pgm2SprROMLen - nSprColBase) : 0u;
	nBgRomLen    = (Pgm2BgROMLen > 0) ? (UINT32)Pgm2BgROMLen : 0u;

	memset(OamSnapshot, 0, sizeof(OamSnapshot));
	memset(SnapLineRAM, 0, sizeof(SnapLineRAM));
	SnapBgScroll = 0;
	SnapFgScroll = 0;
	SnapVidMode  = 0;
	s_pal_bpp = 0;
	s_pal_fn  = NULL;
}

void pgm2ExitDraw()
{
	GenericTilesExit();
	BurnFree(Pgm2SpriteBuf);
	Pgm2SpriteBuf = NULL;
}

// ---------------------------------------------------------------------------
// OAM / Scroll snapshot (called from pgm2Frame at vblank)
// ---------------------------------------------------------------------------

void pgm2SnapshotOam()
{
	if (Pgm2SpOAM)
		memcpy(OamSnapshot, Pgm2SpOAM, OAM_SNAPSHOT_SIZE);
}

void pgm2SnapshotScroll()
{
	if (Pgm2VideoRegs) {
		SnapBgScroll = Pgm2VideoRegs[0];
		SnapFgScroll = Pgm2VideoRegs[2];
		SnapVidMode  = Pgm2VideoRegs[3];
	}
	if (Pgm2LineRAM)
		memcpy(SnapLineRAM, Pgm2LineRAM, LINERAM_SNAPSHOT_SIZE);
}

// ---------------------------------------------------------------------------
// Sprite rendering (1bpp mask + 6bpp colour, per-bit zoom from ZoomRAM)
// ---------------------------------------------------------------------------

static inline INT32 popcount32(UINT32 x)
{
	x = x - ((x >> 1) & 0x55555555);
	x = (x & 0x33333333) + ((x >> 2) & 0x33333333);
	return (((x + (x >> 4)) & 0x0F0F0F0F) * 0x01010101) >> 24;
}

static inline void pgm2_skip_sprite_chunk(UINT32 &palette_offset, UINT32 maskdata,
	bool reverse, UINT32 colour_mask)
{
	INT32 bits = popcount32(maskdata);
	if (!reverse) palette_offset += bits;
	else          palette_offset -= bits;
	palette_offset &= colour_mask;
}

static inline void pgm2_record_span(UINT32 pri, INT32 y, INT32 min_x, INT32 max_x)
{
	if (max_x <= min_x) return;
	if ((UINT16)min_x < s_spr_min_x[pri][y]) s_spr_min_x[pri][y] = (UINT16)min_x;
	if ((UINT16)max_x > s_spr_max_x[pri][y]) s_spr_max_x[pri][y] = (UINT16)max_x;
	if (y < s_spr_min_y[pri]) s_spr_min_y[pri] = y;
	if (y > s_spr_max_y[pri]) s_spr_max_y[pri] = y;
}

static void pgm2_draw_sprite_chunk(const UINT8 *col_rom, UINT32 colour_mask,
	UINT16 *spr_row, INT32 max_w,
	UINT32 &palette_offset, INT32 x, UINT16 pal,
	UINT32 maskdata, UINT32 zoomx_bits, UINT8 repeats,
	INT32 &realxdraw, INT32 realdraw_inc, INT32 palette_inc,
	INT32 &line_min_x, INT32 &line_max_x)
{
	// Fast skip for fully transparent 32-pixel mask chunk
	if (maskdata == 0) {
		INT32 advance = popcount32(zoomx_bits);
		if (repeats != 0) advance += (INT32)repeats * 32;
		realxdraw += realdraw_inc * advance;
		return;
	}

	// Fast path for unscaled 1:1 sprites (most common case)
	if (repeats == 0 && zoomx_bits == 0xFFFFFFFFu) {
		INT32 rx = x + realxdraw;
		if (palette_inc == -1) {
			for (INT32 xchunk = 0; xchunk < 32; xchunk++) {
				if ((maskdata >> xchunk) & 1u) {
					if ((UINT32)rx < (UINT32)max_w) {
						UINT8 pix = col_rom[palette_offset & colour_mask] & 0x3F;
						spr_row[rx] = (UINT16)(pix + pal);
						if (rx < line_min_x) line_min_x = rx;
						if (rx + 1 > line_max_x) line_max_x = rx + 1;
					}
					palette_offset = (palette_offset - 1u) & colour_mask;
				}
				rx += realdraw_inc;
			}
		} else {
			for (INT32 xchunk = 0; xchunk < 32; xchunk++) {
				if ((maskdata >> (31 - xchunk)) & 1u) {
					if ((UINT32)rx < (UINT32)max_w) {
						UINT8 pix = col_rom[palette_offset & colour_mask] & 0x3F;
						spr_row[rx] = (UINT16)(pix + pal);
						if (rx < line_min_x) line_min_x = rx;
						if (rx + 1 > line_max_x) line_max_x = rx + 1;
					}
					palette_offset = (palette_offset + 1u) & colour_mask;
				}
				rx += realdraw_inc;
			}
		}
		realxdraw = rx - x;
		return;
	}

	// General zoomed/repeated path
	for (INT32 xchunk = 0; xchunk < 32; xchunk++)
	{
		INT32 shift = (palette_inc == -1) ? xchunk : (31 - xchunk);
		UINT8 pix = (maskdata >> shift) & 1u;
		UINT8 xzoombit = (zoomx_bits >> shift) & 1u;

		if (pix) {
			UINT16 val = (UINT16)((col_rom[palette_offset & colour_mask] & 0x3F) + pal);
			if (repeats != 0) {
				INT32 count = (INT32)repeats + (INT32)xzoombit;
				for (INT32 i = 0; i < count; i++) {
					INT32 rx = x + realxdraw;
					if ((UINT32)rx < (UINT32)max_w) {
						spr_row[rx] = val;
						if (rx < line_min_x) line_min_x = rx;
						if (rx + 1 > line_max_x) line_max_x = rx + 1;
					}
					realxdraw += realdraw_inc;
				}
			} else if (xzoombit) {
				INT32 rx = x + realxdraw;
				if ((UINT32)rx < (UINT32)max_w) {
					spr_row[rx] = val;
					if (rx < line_min_x) line_min_x = rx;
					if (rx + 1 > line_max_x) line_max_x = rx + 1;
				}
				realxdraw += realdraw_inc;
			}
			palette_offset = (palette_offset + palette_inc) & colour_mask;
		} else {
			INT32 adv = (INT32)repeats + (INT32)xzoombit;
			if (adv != 0) realxdraw += realdraw_inc * adv;
		}
	}
}

static void pgm2_draw_sprite_line(const UINT8 *mask_rom, UINT32 mask_mask,
	const UINT8 *col_rom, UINT32 colour_mask, UINT32 realspritekey,
	UINT32 &mask_offset, UINT32 &palette_offset,
	INT32 x, INT32 realy, INT32 max_w, INT32 max_h,
	bool flipx, bool reverse, UINT16 sizex, UINT16 pal, UINT32 pri,
	UINT32 zoomx_bits, UINT8 xrepeats)
{
	if ((UINT32)realy >= (UINT32)max_h) {
		// Still advance mask_offset and palette_offset for offscreen rows
		for (INT32 xdraw = 0; xdraw < sizex; xdraw++) {
			UINT32 moff = mask_offset & mask_mask;
			UINT32 maskdata = ((UINT32)mask_rom[moff + 0] << 24)
				| ((UINT32)mask_rom[moff + 1] << 16)
				| ((UINT32)mask_rom[moff + 2] << 8)
				| ((UINT32)mask_rom[moff + 3]);
			if (!Pgm2RomPreDecrypted) maskdata ^= realspritekey;
			if (reverse) mask_offset -= 4;
			else         mask_offset += 4;
			mask_offset &= mask_mask;
			pgm2_skip_sprite_chunk(palette_offset, maskdata, reverse, colour_mask);
		}
		return;
	}

	UINT16 *spr_row = Pgm2SpriteBuf + realy * PGM2_SPRBUF_W;
	INT32 realxdraw = 0;
	if (flipx ^ reverse)
		realxdraw = (popcount32(zoomx_bits) * sizex) - 1;

	INT32 realdraw_inc = (flipx ^ reverse) ? -1 : 1;
	INT32 palette_inc  = reverse ? -1 : 1;
	INT32 line_min_x = max_w;
	INT32 line_max_x = 0;

	for (INT32 xdraw = 0; xdraw < sizex; xdraw++)
	{
		UINT32 moff = mask_offset & mask_mask;
		UINT32 maskdata = ((UINT32)mask_rom[moff + 0] << 24)
			| ((UINT32)mask_rom[moff + 1] << 16)
			| ((UINT32)mask_rom[moff + 2] << 8)
			| ((UINT32)mask_rom[moff + 3]);
		if (!Pgm2RomPreDecrypted)
			maskdata ^= realspritekey;

		if (reverse) mask_offset -= 4;
		else         mask_offset += 4;
		mask_offset &= mask_mask;

		pgm2_draw_sprite_chunk(col_rom, colour_mask, spr_row, max_w,
			palette_offset, x, pal, maskdata, zoomx_bits, xrepeats,
			realxdraw, realdraw_inc, palette_inc, line_min_x, line_max_x);
	}

	if (line_max_x > line_min_x)
		pgm2_record_span(pri, realy, line_min_x, line_max_x);
}

static void pgm2_draw_sprites(INT32 w, INT32 h)
{
	s_spr_min_y[0] = s_spr_min_y[1] = h;
	s_spr_max_y[0] = s_spr_max_y[1] = -1;

	if (!Pgm2SpriteBuf || !Pgm2SprROM) return;
	if (!nSprMaskLen || !nSprColLen) return;

	// Clear visible region of sprite buffer to 0x8000 (2 pixels per 32-bit write)
	UINT32 clear_dwords = (UINT32)(w + 1) >> 1;
	for (INT32 y = 0; y < h; y++) {
		UINT32 *row32 = (UINT32*)(Pgm2SpriteBuf + y * PGM2_SPRBUF_W);
		for (UINT32 x = 0; x < clear_dwords; x++)
			row32[x] = 0x80008000u;
		s_spr_min_x[0][y] = 0xFFFF;
		s_spr_max_x[0][y] = 0;
		s_spr_min_x[1][y] = 0xFFFF;
		s_spr_max_x[1][y] = 0;
	}

	UINT32 *oam = (UINT32*)OamSnapshot;

	// Sprite mask encryption key (bitswap<32>(key ^ 0x90055555, 0..31))
	UINT32 realspritekey = 0;
	if (Pgm2VideoRegs) {
		UINT32 v = BURN_ENDIAN_SWAP_INT32(Pgm2VideoRegs[0x38 / 4]) ^ 0x90055555;
		v = ((v >> 1) & 0x55555555) | ((v & 0x55555555) << 1);
		v = ((v >> 2) & 0x33333333) | ((v & 0x33333333) << 2);
		v = ((v >> 4) & 0x0F0F0F0F) | ((v & 0x0F0F0F0F) << 4);
		v = ((v >> 8) & 0x00FF00FF) | ((v & 0x00FF00FF) << 8);
		v = (v >> 16) | (v << 16);
		realspritekey = v;
	}

	// Find end-of-list (w2 bit 31)
	INT32 eol_dword = -1;
	for (INT32 di = 0; di < (OAM_SNAPSHOT_SIZE / 4); di += 4)
		if (BURN_ENDIAN_SWAP_INT32(oam[di + 2]) & 0x80000000u)
			{ eol_dword = di; break; }
	if (eol_dword == -1) return;

	UINT32 *zoom_tab = Pgm2SpZoom;
	const UINT8 *mask_rom = Pgm2SprROM + nSprMaskBase;
	const UINT8 *col_rom  = Pgm2SprROM + nSprColBase;
	UINT32 mask_mask   = nSprMaskLen - 1;
	UINT32 colour_mask = nSprColLen - 1;

	for (INT32 di = 0; di < eol_dword - 2; di += 4)
	{
		UINT32 w0 = BURN_ENDIAN_SWAP_INT32(oam[di + 0]);
		if (w0 & 0x40000000) continue; // disable bit

		UINT32 w1 = BURN_ENDIAN_SWAP_INT32(oam[di + 1]);
		INT32  sizex = (INT32)(w1 & 0x3Fu);
		INT32  sizey = (INT32)((w1 >> 6) & 0x1FFu);
		if (!sizex || !sizey) continue;

		UINT32 w2 = BURN_ENDIAN_SWAP_INT32(oam[di + 2]);
		UINT32 w3 = BURN_ENDIAN_SWAP_INT32(oam[di + 3]);

		INT32  sx = (INT32)(w0 & 0x7FFu); if (sx & 0x400) sx -= 0x800;
		INT32  sy = (INT32)((w0 >> 11) & 0x7FFu); if (sy & 0x400) sy -= 0x800;
		INT32  pal = (INT32)((w0 >> 22) & 0x3Fu);
		UINT32 pri = (w0 >> 31) & 1u;

		INT32  zoomx_i = (INT32)((w1 >> 16) & 0x7Fu);
		INT32  flipx   = (INT32)((w1 >> 23) & 1);
		INT32  zoomy_i = (INT32)((w1 >> 24) & 0x7Fu);
		INT32  reverse = (INT32)((w1 >> 31) & 1);

		UINT32 mask_off = (w2 << 1);
		UINT32 col_off  = w3;

		UINT32 zx_bits = zoom_tab ? BURN_ENDIAN_SWAP_INT32(zoom_tab[zoomx_i & 0x7F]) : 0xFFFFFFFFu;
		UINT32 zy_bits = zoom_tab ? BURN_ENDIAN_SWAP_INT32(zoom_tab[zoomy_i & 0x7F]) : 0xFFFFFFFFu;
		INT32 xrepeats = (zoomx_i & 0x60) >> 5;
		INT32 yrepeats = (zoomy_i & 0x60) >> 5;

		// pal_base: bits 11:0 = pal * 64, bit 12 = priority
		UINT16 pal_base = (UINT16)((pal * 0x40) | (pri << 12));

		if (reverse) mask_off -= 2;
		mask_off &= mask_mask;
		col_off  &= colour_mask;

		INT32 realy = sy;
		INT32 sourceline = 0;

		if (yrepeats == 0) {
			for (INT32 ydraw = 0; ydraw < sizey; ydraw++, sourceline++) {
				UINT8 zy_bit = (zy_bits >> (sourceline & 0x1F)) & 1u;
				pgm2_draw_sprite_line(mask_rom, mask_mask, col_rom, colour_mask,
					realspritekey, mask_off, col_off, sx, realy, w, h,
					flipx != 0, reverse != 0, (UINT16)sizex, pal_base, pri,
					zx_bits, (UINT8)xrepeats);
				if (zy_bit) realy++;
			}
		} else {
			for (INT32 ydraw = 0; ydraw < sizey; ydraw++, sourceline++) {
				UINT8 zy_bit = (zy_bits >> (sourceline & 0x1F)) & 1u;
				UINT32 pre_mask_off = mask_off;
				UINT32 pre_col_off  = col_off;
				INT32 total_reps = yrepeats + (zy_bit ? 1 : 0);
				for (INT32 rept = 0; rept < total_reps; rept++) {
					mask_off = pre_mask_off;
					col_off  = pre_col_off;
					pgm2_draw_sprite_line(mask_rom, mask_mask, col_rom, colour_mask,
						realspritekey, mask_off, col_off, sx, realy, w, h,
						flipx != 0, reverse != 0, (UINT16)sizex, pal_base, pri,
						zx_bits, (UINT8)xrepeats);
					realy++;
				}
			}
		}
	}
}

// Blit one priority layer from sprite buffer to screen (cached palette, row-span clipped)
static void pgm2_blit_sprites(INT32 w, INT32 h, INT32 pri)
{
	if (!Pgm2SpriteBuf || !Pgm2SpPal) return;
	INT32 y0 = s_spr_min_y[pri];
	INT32 y1 = s_spr_max_y[pri];
	if (y1 < y0) return;
	if (y0 < 0) y0 = 0;
	if (y1 >= h) y1 = h - 1;

	UINT16 pri_mask = (UINT16)(pri << 12);
	if (nBurnBpp >= 4) {
		for (INT32 y = y0; y <= y1; y++) {
			UINT16 x0 = s_spr_min_x[pri][y];
			UINT16 x1 = s_spr_max_x[pri][y];
			if (x1 == 0) continue;
			if (x1 > (UINT16)w) x1 = (UINT16)w;
			UINT16 *src = Pgm2SpriteBuf + y * PGM2_SPRBUF_W;
			UINT32 *dst = (UINT32*)(pBurnDraw + y * nBurnPitch);
			for (INT32 x = x0; x < x1; x++) {
				UINT16 pix = src[x];
				if (pix != 0x8000 && (pix & 0x1000) == pri_mask)
					dst[x] = s_sp_pal_col[pix & 0xFFF];
			}
		}
	} else if (nBurnBpp == 2) {
		for (INT32 y = y0; y <= y1; y++) {
			UINT16 x0 = s_spr_min_x[pri][y];
			UINT16 x1 = s_spr_max_x[pri][y];
			if (x1 == 0) continue;
			if (x1 > (UINT16)w) x1 = (UINT16)w;
			UINT16 *src = Pgm2SpriteBuf + y * PGM2_SPRBUF_W;
			UINT16 *dst = (UINT16*)(pBurnDraw + y * nBurnPitch);
			for (INT32 x = x0; x < x1; x++) {
				UINT16 pix = src[x];
				if (pix != 0x8000 && (pix & 0x1000) == pri_mask)
					dst[x] = (UINT16)s_sp_pal_col[pix & 0xFFF];
			}
		}
	} else {
		for (INT32 y = y0; y <= y1; y++) {
			UINT16 x0 = s_spr_min_x[pri][y];
			UINT16 x1 = s_spr_max_x[pri][y];
			if (x1 == 0) continue;
			if (x1 > (UINT16)w) x1 = (UINT16)w;
			UINT16 *src = Pgm2SpriteBuf + y * PGM2_SPRBUF_W;
			UINT8  *dst_row = pBurnDraw + y * nBurnPitch;
			for (INT32 x = x0; x < x1; x++) {
				UINT16 pix = src[x];
				if (pix != 0x8000 && (pix & 0x1000) == pri_mask)
					PutPix(dst_row + x * nBurnBpp, s_sp_pal_col[pix & 0xFFF]);
			}
		}
	}
}

// ---------------------------------------------------------------------------
// BG tilemap  (32x32 pixel tiles, 64x32 tile map, 7bpp)
// Tile data: raw bytes in Pgm2SprROM[0..BgROMLen-1], pen = byte & 0x7F
// VRAM entry: bits 17:0 = tile number, bits 21:18 = colour (×128), bits 24:23 = flipxy
// ---------------------------------------------------------------------------
static void pgm2_draw_bg(INT32 w, INT32 h)
{
	if (!Pgm2BgVRAM || !Pgm2SprROM || !Pgm2BgPal) return;

	UINT32 *vram = (UINT32*)Pgm2BgVRAM;
	UINT32 bgscroll = BURN_ENDIAN_SWAP_INT32(SnapBgScroll);
	INT32  scroll_x = (INT32)(bgscroll & 0xFFFF);
	INT32  scroll_y = (INT32)((bgscroll >> 16) & 0xFFFF);

	const INT32 MAP_W = 64, MAP_H = 32;
	const INT32 TILE_W = 32, TILE_H = 32;
	const INT32 VIRT_W = MAP_W * TILE_W;       // 2048
	const INT32 VIRT_H = MAP_H * TILE_H;       // 1024
	const UINT32 BG_TILE_SZ = TILE_W * TILE_H; // 1024 bytes per tile
	const UINT32 bg_tile_count = (nBgRomLen >= BG_TILE_SZ) ? (nBgRomLen >> 10) : 0u;
	if (bg_tile_count == 0) return;

	const bool tile_count_pow2 = (bg_tile_count & (bg_tile_count - 1)) == 0;
	const UINT32 bg_tile_mask = bg_tile_count - 1;
	UINT32 *lineram = (UINT32*)SnapLineRAM;
	const INT32 bpp = nBurnBpp;

	for (INT32 py = 0; py < h; py++)
	{
		INT32 src_y  = (py + scroll_y) & (VIRT_H - 1);
		INT32 ty     = src_y >> 5;
		INT32 ty_off = src_y & 31;

		// Per-line BG scroll (packed: even line = low 16, odd line = high 16)
		UINT32 lrval = BURN_ENDIAN_SWAP_INT32(lineram[(py >> 1) & 0xFF]);
		UINT16 ls16 = (py & 1) ? (UINT16)((lrval >> 16) & 0xFFFF) : (UINT16)(lrval & 0xFFFF);
		INT32 line_scroll_x = scroll_x + (INT32)(INT16)ls16;

		UINT32 *vram_row = vram + (ty << 6);
		UINT8  *dst_row  = pBurnDraw + py * nBurnPitch;
		UINT32 *dst32    = (UINT32*)dst_row;
		UINT16 *dst16    = (UINT16*)dst_row;

		INT32 px = 0;
		while (px < w)
		{
			INT32 src_x    = (px + line_scroll_x) & (VIRT_W - 1);
			INT32 tx       = src_x >> 5;
			INT32 tx_start = src_x & 31;

			UINT32 entry  = BURN_ENDIAN_SWAP_INT32(vram_row[tx]);
			UINT32 tileno = entry & 0x3FFFFu;
			UINT32 colour = (entry >> 18) & 0xFu;
			UINT8  flipxy = (entry >> 24) & 3u;

			if (tile_count_pow2) tileno &= bg_tile_mask;
			else                 tileno %= bg_tile_count;

			INT32 tx_end = TILE_W;
			if (px + (tx_end - tx_start) > w) tx_end = tx_start + (w - px);

			UINT32 tile_base = tileno << 10;
			if (tile_base + BG_TILE_SZ <= nBgRomLen) {
				INT32 fy = (flipxy & 2) ? (TILE_H - 1 - ty_off) : ty_off;
				const UINT8  *tile_row = Pgm2SprROM + tile_base + (fy << 5);
				const UINT32 *pal_ptr  = s_bg_pal_col + (colour << 7);

				if (bpp >= 4) {
					if (!(flipxy & 1)) {
						for (INT32 tx_off = tx_start; tx_off < tx_end; tx_off++, px++) {
							UINT8 pix = tile_row[tx_off] & 0x7F;
							if (pix) dst32[px] = pal_ptr[pix];
						}
					} else {
						for (INT32 tx_off = tx_start; tx_off < tx_end; tx_off++, px++) {
							UINT8 pix = tile_row[(TILE_W - 1) - tx_off] & 0x7F;
							if (pix) dst32[px] = pal_ptr[pix];
						}
					}
				} else if (bpp == 2) {
					if (!(flipxy & 1)) {
						for (INT32 tx_off = tx_start; tx_off < tx_end; tx_off++, px++) {
							UINT8 pix = tile_row[tx_off] & 0x7F;
							if (pix) dst16[px] = (UINT16)pal_ptr[pix];
						}
					} else {
						for (INT32 tx_off = tx_start; tx_off < tx_end; tx_off++, px++) {
							UINT8 pix = tile_row[(TILE_W - 1) - tx_off] & 0x7F;
							if (pix) dst16[px] = (UINT16)pal_ptr[pix];
						}
					}
				} else {
					for (INT32 tx_off = tx_start; tx_off < tx_end; tx_off++, px++) {
						INT32 fx = (flipxy & 1) ? ((TILE_W - 1) - tx_off) : tx_off;
						UINT8 pix = tile_row[fx] & 0x7F;
						if (pix) PutPix(dst_row + px * bpp, pal_ptr[pix]);
					}
				}
			} else {
				px += (tx_end - tx_start);
			}
		}
	}
}

// ---------------------------------------------------------------------------
// FG (text) tilemap  (8x8 tiles, 4bpp packed, 96×64 tile map)
// gfx_8x8x4_packed_lsb: even pixel = low nibble, odd pixel = high nibble
// VRAM entry: bits 17:0 = tile number, bits 22:18 = colour (×16), bits 24:23 = flipxy
// ---------------------------------------------------------------------------
static void pgm2_draw_fg(INT32 w, INT32 h)
{
	if (!Pgm2FgVRAM || !Pgm2TileROM || !Pgm2TxPal) return;

	UINT32 *vram = (UINT32*)Pgm2FgVRAM;
	UINT32 fgscroll = BURN_ENDIAN_SWAP_INT32(SnapFgScroll);
	INT32  scroll_x = (INT32)(fgscroll & 0xFFFF);
	INT32  scroll_y = (INT32)((fgscroll >> 16) & 0xFFFF);

	const INT32 MAP_W = 96, MAP_H = 64;
	const INT32 TILE_W = 8, TILE_H = 8;
	const INT32 VIRT_W = MAP_W * TILE_W;   // 768
	const INT32 VIRT_H = MAP_H * TILE_H;   // 512
	const UINT32 FG_TILE_SZ = 32;          // 8×8 4bpp = 32 bytes per tile
	const UINT32 fg_rom_len = (Pgm2TileROMLen > 0) ? (UINT32)Pgm2TileROMLen : 0u;
	const UINT32 fg_tile_count = (fg_rom_len >= FG_TILE_SZ) ? (fg_rom_len >> 5) : 0u;
	if (fg_tile_count == 0) return;

	const bool tile_count_pow2 = (fg_tile_count & (fg_tile_count - 1)) == 0;
	const UINT32 fg_tile_mask = fg_tile_count - 1;
	const INT32 bpp = nBurnBpp;

	INT32 start_src_x = scroll_x;
	if (start_src_x < 0 || start_src_x >= VIRT_W) {
		start_src_x %= VIRT_W;
		if (start_src_x < 0) start_src_x += VIRT_W;
	}

	for (INT32 py = 0; py < h; py++)
	{
		INT32 src_y  = (py + scroll_y) & (VIRT_H - 1);
		INT32 ty     = src_y >> 3;
		INT32 ty_off = src_y & 7;

		UINT32 *vram_row = vram + ty * MAP_W;
		UINT8  *dst_row  = pBurnDraw + py * nBurnPitch;
		UINT32 *dst32    = (UINT32*)dst_row;
		UINT16 *dst16    = (UINT16*)dst_row;

		INT32 src_x = start_src_x;
		INT32 px = 0;
		while (px < w)
		{
			INT32 tx       = src_x >> 3;
			INT32 tx_start = src_x & 7;

			UINT32 entry  = BURN_ENDIAN_SWAP_INT32(vram_row[tx]);
			UINT32 tileno = entry & 0x3FFFFu;
			UINT32 colour = (entry >> 18) & 0x1Fu;
			UINT8  flipxy = (entry >> 24) & 3u;

			if (tile_count_pow2) tileno &= fg_tile_mask;
			else                 tileno %= fg_tile_count;

			INT32 tx_end = TILE_W;
			if (px + (tx_end - tx_start) > w) tx_end = tx_start + (w - px);
			INT32 span = tx_end - tx_start;

			INT32 fy = (flipxy & 2) ? (TILE_H - 1 - ty_off) : ty_off;
			UINT32 tile_row_base = (tileno << 5) + (fy << 2);

			if (tile_row_base + 4u <= fg_rom_len) {
				const UINT8  *tile_bytes = Pgm2TileROM + tile_row_base;
				const UINT32 *pal_ptr    = s_tx_pal_col + (colour << 4);

				if (bpp >= 4) {
					if (!(flipxy & 1)) {
						for (INT32 tx_off = tx_start; tx_off < tx_end; tx_off++, px++) {
							UINT8 bv  = tile_bytes[tx_off >> 1];
							UINT8 pix = (tx_off & 1) ? (bv >> 4) : (bv & 0x0F);
							if (pix) dst32[px] = pal_ptr[pix];
						}
					} else {
						for (INT32 tx_off = tx_start; tx_off < tx_end; tx_off++, px++) {
							INT32 fx  = 7 - tx_off;
							UINT8 bv  = tile_bytes[fx >> 1];
							UINT8 pix = (fx & 1) ? (bv >> 4) : (bv & 0x0F);
							if (pix) dst32[px] = pal_ptr[pix];
						}
					}
				} else if (bpp == 2) {
					if (!(flipxy & 1)) {
						for (INT32 tx_off = tx_start; tx_off < tx_end; tx_off++, px++) {
							UINT8 bv  = tile_bytes[tx_off >> 1];
							UINT8 pix = (tx_off & 1) ? (bv >> 4) : (bv & 0x0F);
							if (pix) dst16[px] = (UINT16)pal_ptr[pix];
						}
					} else {
						for (INT32 tx_off = tx_start; tx_off < tx_end; tx_off++, px++) {
							INT32 fx  = 7 - tx_off;
							UINT8 bv  = tile_bytes[fx >> 1];
							UINT8 pix = (fx & 1) ? (bv >> 4) : (bv & 0x0F);
							if (pix) dst16[px] = (UINT16)pal_ptr[pix];
						}
					}
				} else {
					for (INT32 tx_off = tx_start; tx_off < tx_end; tx_off++, px++) {
						INT32 fx  = (flipxy & 1) ? (7 - tx_off) : tx_off;
						UINT8 bv  = tile_bytes[fx >> 1];
						UINT8 pix = (fx & 1) ? (bv >> 4) : (bv & 0x0F);
						if (pix) PutPix(dst_row + px * bpp, pal_ptr[pix]);
					}
				}
			} else {
				px += span;
			}

			src_x += span;
			if (src_x >= VIRT_W) src_x -= VIRT_W;
		}
	}
}

// ---------------------------------------------------------------------------
// Main draw function (called from pgm2Frame after all scanlines)
// ---------------------------------------------------------------------------

INT32 pgm2DoDraw()
{
	if (!pBurnDraw) return 0;

	// Determine screen size from video mode (snapshotted at vblank)
	INT32 w = 320, h = 240;
	{
		UINT32 vmode = BURN_ENDIAN_SWAP_INT32(SnapVidMode);
		switch ((vmode >> 16) & 3) {
			case 1: w = 448; h = 224; break;
			case 2: w = 512; h = 240; break;
		}
	}
	if (w > nScreenWidth) w = nScreenWidth;
	if (h > nScreenHeight) h = nScreenHeight;

	// Sync palette conversion cache (dirty-checked; avoids per-pixel BurnHighCol)
	bool force_pal = (s_pal_bpp != nBurnBpp) || (s_pal_fn != BurnHighCol);
	if (force_pal) {
		s_pal_bpp = nBurnBpp;
		s_pal_fn  = BurnHighCol;
	}
	pgm2_sync_pal(Pgm2SpPal, s_sp_pal_raw, s_sp_pal_col, 0x1000, force_pal);
	pgm2_sync_pal(Pgm2BgPal, s_bg_pal_raw, s_bg_pal_col, 0x0800, force_pal);
	pgm2_sync_pal(Pgm2TxPal, s_tx_pal_raw, s_tx_pal_col, 0x0200, force_pal);

	// Fill entire output with BG palette entry 0
	UINT32 bg_col = Pgm2BgPal ? s_bg_pal_col[0] : 0;
	if (nBurnBpp >= 4) {
		for (INT32 y = 0; y < nScreenHeight; y++) {
			UINT32 *dst = (UINT32*)(pBurnDraw + y * nBurnPitch);
			for (INT32 x = 0; x < nScreenWidth; x++)
				dst[x] = bg_col;
		}
	} else if (nBurnBpp == 2) {
		UINT16 bg16 = (UINT16)bg_col;
		for (INT32 y = 0; y < nScreenHeight; y++) {
			UINT16 *dst = (UINT16*)(pBurnDraw + y * nBurnPitch);
			for (INT32 x = 0; x < nScreenWidth; x++)
				dst[x] = bg16;
		}
	} else {
		for (INT32 y = 0; y < nScreenHeight; y++) {
			UINT8 *dst_row = pBurnDraw + y * nBurnPitch;
			for (INT32 x = 0; x < nScreenWidth; x++)
				PutPix(dst_row + x * nBurnBpp, bg_col);
		}
	}

	// Layer compositing (matches MAME screen_update):
	//   1. hi-pri sprites (behind BG)
	//   2. BG tilemap (32×32 tiles, 7bpp)
	//   3. lo-pri sprites (above BG, below FG)
	//   4. FG text tilemap (8×8 tiles, 4bpp)
	pgm2_draw_sprites(w, h);
	pgm2_blit_sprites(w, h, 1);
	pgm2_draw_bg(w, h);
	pgm2_blit_sprites(w, h, 0);
	pgm2_draw_fg(w, h);

	return 0;
}

// ---------------------------------------------------------------------------
// State save/restore for draw module
// ---------------------------------------------------------------------------

void pgm2ScanDraw(INT32 nAction)
{
	if (nAction & ACB_VOLATILE) {
		ScanVar(OamSnapshot, sizeof(OamSnapshot), "PGM2 OAM Snapshot");
		ScanVar(SnapLineRAM, sizeof(SnapLineRAM), "PGM2 Line Scroll Snap");
		SCAN_VAR(SnapBgScroll);
		SCAN_VAR(SnapFgScroll);
		SCAN_VAR(SnapVidMode);
		if (nAction & ACB_WRITE) {
			s_pal_fn = NULL;
		}
	}
}

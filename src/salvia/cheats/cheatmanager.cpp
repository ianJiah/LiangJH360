#include <cheats/cheatmanager.h>

#include <errno.h>
#include <map>
#include <set>
#include <stdint.h>
#include <cstdlib>

#include <io/filelist.h>
#include <libretro/libretro.h>
#include <utils/logger.h>
#include "text_encoding.h"

#ifdef LJH_BYTE_CHEATS
extern "C" int ljh_cheat_valid(const char *code);
#endif

// ---------------------------------------------------------------------------
// Helpers locales
// ---------------------------------------------------------------------------
static std::string trimStr(const std::string& s) {
	const char* ws = " \t\r\n";
	std::size_t a = s.find_first_not_of(ws);
	if (a == std::string::npos) return "";
	std::size_t b = s.find_last_not_of(ws);
	return s.substr(a, b - a + 1);
}

static std::string stripUtf8Bom(const std::string& s) {
	if (s.size() >= 3 &&
		(unsigned char)s[0] == 0xEF &&
		(unsigned char)s[1] == 0xBB &&
		(unsigned char)s[2] == 0xBF) {
		return s.substr(3);
	}
	return s;
}

// Quita comillas dobles envolventes si las hay.
static std::string unquote(const std::string& s) {
	std::string t = trimStr(s);
	if (t.size() >= 2 && t[0] == '"' && t[t.size() - 1] == '"')
		return t.substr(1, t.size() - 2);
	return t;
}

static std::string unescapeHtmlEntities(const std::string& input) {
	if (input.find('&') == std::string::npos) return input;
	std::string out;
	out.reserve(input.size());
	for (std::size_t i = 0; i < input.size(); ++i) {
		if (input[i] == '&') {
			if (input.compare(i, 5, "&amp;") == 0) { out.push_back('&'); i += 4; continue; }
			if (input.compare(i, 4, "&lt;") == 0) { out.push_back('<'); i += 3; continue; }
			if (input.compare(i, 4, "&gt;") == 0) { out.push_back('>'); i += 3; continue; }
			if (input.compare(i, 6, "&quot;") == 0) { out.push_back('"'); i += 5; continue; }
			if (input.compare(i, 5, "&#39;") == 0) { out.push_back('\''); i += 4; continue; }
			if (input.compare(i, 5, "&#34;") == 0) { out.push_back('"'); i += 4; continue; }
			if (input.compare(i, 6, "&apos;") == 0) { out.push_back('\''); i += 5; continue; }
			if (input.compare(i, 6, "&nbsp;") == 0) { out.push_back(' '); i += 5; continue; }
		}
		out.push_back(input[i]);
	}
	return out;
}

static std::string decodeCheatDesc(const std::string& raw) {
	if (raw.empty()) return raw;
	std::string utf8;
	if (IsValidUtf8(raw.c_str())) {
		utf8 = raw;
	} else {
#ifdef _XBOX
		std::string decoded = DecodeGbkText(raw.c_str());
		utf8 = (!decoded.empty() && IsValidUtf8(decoded.c_str())) ? decoded : SanitizeToUtf8(raw);
#else
		utf8 = SanitizeToUtf8(raw);
#endif
	}
	return unescapeHtmlEntities(utf8);
}

static bool parseUnsigned(const std::string& raw, unsigned long& out) {
	std::string s = unquote(raw);
	if (s.empty()) return false;
	if (s[0] == '-') return false;
	int base = 10;
	if (s.size() > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X'))
		base = 16;
	errno = 0;
	char* end = NULL;
	unsigned long v = strtoul(s.c_str(), &end, base);
	if (errno != 0 || end == s.c_str() || *end != '\0')
		return false;
	out = v;
	return true;
}

static bool parseBoolVal(const std::string& raw) {
	std::string s = unquote(raw);
	for (std::size_t i = 0; i < s.size(); ++i) {
		if (s[i] >= 'A' && s[i] <= 'Z') s[i] = (char)(s[i] + 32);
	}
	return (s == "true" || s == "1" || s == "yes");
}

// Descompone una clave "cheat<idx>_<field>" en su indice y su campo.
// Devuelve false si no encaja (p.ej. la clave "cheats" no tiene digitos).
static bool parseCheatKey(const std::string& key, int& idx, std::string& field) {
	const std::string prefix = "cheat";
	if (key.size() <= prefix.size()) return false;
	if (key.compare(0, prefix.size(), prefix) != 0) return false;

	std::size_t start = prefix.size();
	std::size_t p = start;
	while (p < key.size() && key[p] >= '0' && key[p] <= '9') ++p;

	if (p == start) return false;                 // no hay digitos ("cheats", ...)
	if (p >= key.size() || key[p] != '_') return false;

	idx   = std::atoi(key.substr(start, p - start).c_str());
	field = key.substr(p + 1);
	return true;
}

struct RawCheatEntry {
	std::string   desc;
	std::string   descZh;
	std::string   descEn;
	std::string   code;
	bool          hasHandler;
	unsigned long handler;
	bool          hasAddress;
	unsigned long address;
	bool          hasValue;
	unsigned long value;
	bool          hasSearchSize;
	unsigned long searchSize;
	bool          hasCheatType;
	unsigned long cheatType;
	bool          bigEndian;
	bool          hasAddrMask;
	unsigned long addrMask;

	RawCheatEntry()
		: hasHandler(false), handler(0),
		  hasAddress(false), address(0),
		  hasValue(false), value(0),
		  hasSearchSize(false), searchSize(3),
		  hasCheatType(false), cheatType(1),
		  bigEndian(false),
		  hasAddrMask(false), addrMask(0) {}
};

// ---------------------------------------------------------------------------
// CheatManager
// ---------------------------------------------------------------------------
int CheatManager::loadFromFile(const std::string& path) {
	cheats.clear();
	currentPath = path;
	skippedEmpty = 0;
	skippedInvalid = 0;
	hasEnabledMemory = false;

	std::vector<std::string> lines;
	if (path.empty() || !FileList::cargarVector(path, lines))
		return 0;

	// Acumulamos por indice; soportamos codigo nativo ("code") y escritura directa
	// en RAM de RetroArch (handler=2 + address/value/memory_search_size). El estado
	// "enable" del fichero se ignora a proposito: todos arrancan desactivados.
	std::map<int, RawCheatEntry> byIndex;
	std::set<int> seenIndices;
	for (std::size_t i = 0; i < lines.size(); ++i) {
		std::string rawLine = (i == 0) ? stripUtf8Bom(lines[i]) : lines[i];
		std::string line = trimStr(rawLine);
		if (line.empty() || line[0] == '#' || line[0] == ';' || line[0] == '[') continue;

		std::size_t eq = line.find('=');
		if (eq == std::string::npos) continue;

		std::string key = trimStr(line.substr(0, eq));
		std::string val = line.substr(eq + 1);

		int idx;
		std::string field;
		if (!parseCheatKey(key, idx, field)) continue;   // ignora "cheats = N", basura, etc.

		seenIndices.insert(idx);
		RawCheatEntry& entry = byIndex[idx];
		unsigned long num = 0;
		if (field == "desc") {
			entry.desc = decodeCheatDesc(unquote(val));
		} else if (field == "desc_zh") {
			entry.descZh = decodeCheatDesc(unquote(val));
		} else if (field == "desc_en") {
			entry.descEn = decodeCheatDesc(unquote(val));
		} else if (field == "code") {
			entry.code = unquote(val);
		} else if (field == "handler" && parseUnsigned(val, num)) {
			entry.hasHandler = true;
			entry.handler = num;
		} else if (field == "address" && parseUnsigned(val, num)) {
			entry.hasAddress = true;
			entry.address = num;
		} else if (field == "value" && parseUnsigned(val, num)) {
			entry.hasValue = true;
			entry.value = num;
		} else if (field == "memory_search_size" && parseUnsigned(val, num)) {
			entry.hasSearchSize = true;
			entry.searchSize = num;
		} else if (field == "cheat_type" && parseUnsigned(val, num)) {
			entry.hasCheatType = true;
			entry.cheatType = num;
		} else if (field == "big_endian") {
			entry.bigEndian = parseBoolVal(val);
		} else if (field == "address_mask" && parseUnsigned(val, num)) {
			entry.hasAddrMask = true;
			entry.addrMask = num;
		}
	}

#ifndef LJH_BYTE_CHEATS
	const uint8_t* sysRam = (const uint8_t*)retro_get_memory_data(RETRO_MEMORY_SYSTEM_RAM);
	const std::size_t sysRamSize = (sysRam != NULL) ? retro_get_memory_size(RETRO_MEMORY_SYSTEM_RAM) : 0;
#endif

	for (std::set<int>::iterator sit = seenIndices.begin(); sit != seenIndices.end(); ++sit) {
		const int idx = *sit;
		std::map<int, RawCheatEntry>::iterator it = byIndex.find(idx);
		if (it == byIndex.end()) {
			++skippedEmpty;
			continue;
		}
		const RawCheatEntry& raw = it->second;

		// Caso 1: cheat basado en "code" (Game Genie / PAR / GameShark / byte-cheat).
		if (!raw.code.empty()) {
#ifdef LJH_BYTE_CHEATS
			// Validate against the CPUs registered by the loaded game.
			if (!ljh_cheat_valid(raw.code.c_str())) {
				++skippedInvalid;
				LOG_WARN("Cheats: skipped invalid entry #%d in %s (code: %s)",
					idx, currentFilename().c_str(), raw.code.c_str());
				continue;
			}
#endif
			Cheat c;
			c.desc = raw.desc.empty() ? raw.code : raw.desc;
			c.desc_zh = raw.descZh;
			c.desc_en = raw.descEn;
			c.code = raw.code;
			cheats.push_back(c);
			continue;
		}

		// Caso 2: cheat de escritura directa en RAM de RetroArch (handler=2).
		const bool wantsMemory = (raw.hasHandler && raw.handler == 2) ||
		                         (!raw.hasHandler && raw.hasAddress && raw.hasValue);
		if (wantsMemory) {
#ifdef LJH_BYTE_CHEATS
			// Los cores de bytes (FBNeo/FBA/MAME/NGP) usan cpu:addr:val en ljh_byte_write.
			++skippedInvalid;
			LOG_WARN("Cheats: skipped memory-poke entry #%d in %s (unsupported on byte-cheat core)",
				idx, currentFilename().c_str());
			continue;
#else
			if (!raw.hasAddress || !raw.hasValue || (raw.hasCheatType && raw.cheatType != 1)) {
				++skippedInvalid;
				LOG_WARN("Cheats: skipped invalid/unsupported memory entry #%d in %s",
					idx, currentFilename().c_str());
				continue;
			}
			unsigned char width = 1;
			if (raw.hasSearchSize) {
				if (raw.searchSize == 3) width = 1;
				else if (raw.searchSize == 4) width = 2;
				else if (raw.searchSize == 5) width = 4;
				else {
					++skippedInvalid;
					LOG_WARN("Cheats: skipped entry #%d in %s (unsupported search_size=%lu)",
						idx, currentFilename().c_str(), raw.searchSize);
					continue;
				}
			} else {
				if (raw.value > 0xFFFFul) width = 4;
				else if (raw.value > 0xFFul) width = 2;
				else width = 1;
			}
			// Solo soportamos escrituras alineadas a byte sin mascara parcial.
			if (raw.hasAddrMask && raw.addrMask != 0) {
				unsigned long fullMask = (width == 1) ? 0xFFul : ((width == 2) ? 0xFFFFul : 0xFFFFFFFFul);
				if ((raw.addrMask & fullMask) != fullMask) {
					++skippedInvalid;
					LOG_WARN("Cheats: skipped masked memory entry #%d in %s (mask=0x%lX)",
						idx, currentFilename().c_str(), raw.addrMask);
					continue;
				}
			}
			if (sysRamSize == 0 || (std::size_t)raw.address >= sysRamSize ||
				(std::size_t)width > sysRamSize - (std::size_t)raw.address) {
				++skippedInvalid;
				LOG_WARN("Cheats: skipped out-of-range memory entry #%d in %s (addr=0x%lX, width=%u, ram=%u)",
					idx, currentFilename().c_str(), raw.address, (unsigned)width, (unsigned)sysRamSize);
				continue;
			}
			Cheat c;
			c.isMemory = true;
			c.address = raw.address;
			c.value = raw.value;
			c.byteWidth = width;
			c.bigEndian = raw.bigEndian;
			c.desc_zh = raw.descZh;
			c.desc_en = raw.descEn;
			if (!raw.desc.empty()) {
				c.desc = raw.desc;
			} else {
				char buf[64];
				_snprintf(buf, sizeof(buf) - 1, "RAM 0x%lX = %lu", raw.address, raw.value);
				buf[sizeof(buf) - 1] = '\0';
				c.desc = buf;
			}
			cheats.push_back(c);
			continue;
#endif
		}

		++skippedEmpty;
	}

	if (skippedEmpty > 0 || skippedInvalid > 0) {
		LOG_WARN("Cheats: loaded %u from %s (skipped %u without code, %u invalid)",
			(unsigned)cheats.size(), currentFilename().c_str(),
			(unsigned)skippedEmpty, (unsigned)skippedInvalid);
	} else if (!cheats.empty()) {
		LOG_INFO("Cheats: loaded %u from %s", (unsigned)cheats.size(), currentFilename().c_str());
	}

	return (int)cheats.size();
}

std::size_t CheatManager::enabledCount() const {
	std::size_t count = 0;
	for (std::size_t i = 0; i < cheats.size(); ++i) {
		if (cheats[i].enabled) ++count;
	}
	return count;
}

void CheatManager::applyToCore() {
	if (enabledCount()) usedCheat = true;
	// Misma semantica que RetroArch: reset y luego indice compactado solo de los
	// cheats habilitados.
	retro_cheat_reset();
	hasEnabledMemory = false;
	unsigned idx = 0;
	for (std::size_t i = 0; i < cheats.size(); ++i) {
		if (!cheats[i].enabled) continue;
		if (cheats[i].isMemory) {
			hasEnabledMemory = true;
		} else if (!cheats[i].code.empty()) {
			retro_cheat_set(idx, true, cheats[i].code.c_str());
			++idx;
		}
	}
	applyMemoryCheats();
}

void CheatManager::applyMemoryCheats() {
#ifndef LJH_BYTE_CHEATS
	if (!hasEnabledMemory) return;
	uint8_t* ram = (uint8_t*)retro_get_memory_data(RETRO_MEMORY_SYSTEM_RAM);
	std::size_t ramSize = (ram != NULL) ? retro_get_memory_size(RETRO_MEMORY_SYSTEM_RAM) : 0;
	if (ram == NULL || ramSize == 0) return;

	for (std::size_t i = 0; i < cheats.size(); ++i) {
		const Cheat& c = cheats[i];
		if (!c.enabled || !c.isMemory) continue;
		if ((std::size_t)c.address >= ramSize || (std::size_t)c.byteWidth > ramSize - (std::size_t)c.address)
			continue;
		for (unsigned char b = 0; b < c.byteWidth; ++b) {
			unsigned int shift = c.bigEndian
				? (unsigned int)((c.byteWidth - 1 - b) * 8)
				: (unsigned int)(b * 8);
			ram[c.address + b] = (uint8_t)((c.value >> shift) & 0xFFu);
		}
	}
#endif
}

void CheatManager::disableAll() {
	for (std::size_t i = 0; i < cheats.size(); ++i)
		cheats[i].enabled = false;
	applyToCore();
}

void CheatManager::clear() {
	// Se llama en closeGame con el core aun cargado, asi que el reset es seguro.
	retro_cheat_reset();
	cheats.clear();
	currentPath.clear();
	sourceName.clear();
	suggestedPath.clear();
	skippedEmpty = 0;
	skippedInvalid = 0;
	hasEnabledMemory = false;
}

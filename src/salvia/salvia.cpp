#pragma once

//Evita errores al usar el min o max de windows.h al incluir el filtro "io/xbrz/xbrz.h"
#define NOMINMAX 

#include <string>
#include <map>
#include <algorithm>
#include <stdio.h>
#include <stdlib.h>
#include <zlib.h>

#include <SDL.h>
#include <SDL_ttf.h>
#include <SDL_thread.h>

#include <libretro/libretro.h>
#include <libretro/vfs.h>

#include <menus/gameMenu.h>
#include <audio/musicplayer.h>
#include <const/menuconst.h>
#include <image/icons.h>
#include <uiobjects/listmenu.h>
#include <uiobjects/tilemap.h>
#include <unzip/unziptool.h>
#include <utils/langmanager.h>
#include <io/cfgloader.h>
#include <io/crccache.h>
#include <io/dirutil.h>
#include <io/filelist.h>
#include <io/inputsmenu.h>
#include <io/inputscore.h>
#include <io/dischelper.h>
#include <io/refresco50.h>
#include <so/launcher.h>
#include <so/soutils.h>
#include <video/shaderpreset.h>
#include <cheats/cheatmanager.h>
#include <cheats/rdbreader.h>
#include <cheats/cheatlocator.h>
#include <http/httputil.h>
#include <http/scrapper.h>
#include <http/gamefaqs.h>
#include "launch_context.h"
#include "play_stats.h"
#include "core_identity.h"
#include <menus/quickoverlay.h>
#include "platform_launcher.h"

#ifndef _XBOX
#include <windows.h>
#endif

CfgLoader *cfgLoader;
GameMenu *gameMenu;
ListMenu *listMenu;
Logger *logger;
TileMap *tileMap;

/* Musica de menu.  Suena en todo estado menos partida en marcha y overlay sobre
 * ella (ver musicWantedFor en salvia.cpp).  Es posible gracias a que el
 * dispositivo esta permanentemente abierto: antes habria que haberlo abierto y
 * cerrado al entrar y salir de cada juego.
 *
 * La cancion NO esta fijada en el codigo: la elige applyMenuMusic() segun el
 * core activo (clave 'music_file' de su .cfg) con configMain[cfg::musicFile]
 * como respaldo, y configMain[cfg::musicEnabled] la apaga del todo.
 *
 * Puntero y no objeto global a proposito: AudioBuffer crea un evento del kernel
 * en su constructor, y como global eso correria ANTES de main.  Se reserva en
 * main, como gameMenu y listMenu. */
MusicPlayer* g_music = NULL;

/* ---------- Memory map descriptors from the core ----------
 * Capturados cuando el core llama RETRO_ENVIRONMENT_SET_MEMORY_MAPS.
 * Se usan para obtener punteros a regiones de memoria que no estan
 * disponibles via retro_get_memory_data (ej. HRAM en Game Boy). */
#define MAX_LIBRETRO_MEM_DESCRIPTORS 32
static struct retro_memory_descriptor g_mem_descriptors[MAX_LIBRETRO_MEM_DESCRIPTORS];
static unsigned g_num_mem_descriptors = 0;

// 1. Usa un buffer persistente para evitar allocs constantes al convertir desde ARGB8888
enum retro_pixel_format fmt = RETRO_PIXEL_FORMAT_RGB565;
// 1. Declara una variable global o estática para guardar el callback del core
retro_keyboard_event_t core_key_callback = nullptr;

void closeGame();
void init_sdl_audio(double sample_rate);

//Maximo de 30 MB. Los CHD que son grandes no debemos cargarlos en memoria. Ya se encarga
//la implementacion de vfs
const int MAX_FILE_LOAD_MEMORY = 1024 * 2014 * 30; 
const int maxJoyTargets = RETRO_DEVICE_ID_JOYPAD_R3 + 1;

const char* gameCategories[] = {"dipswitch", "cheat", "ips", "romdata"};

volatile uint32_t Constant::totalTicks = 0;
int Constant::EXEC_METHOD = launch_batch;
static uint16_t* conversion_buffer = NULL;
static std::size_t buffer_size = 0;
// Rotacion de pantalla solicitada por el core via RETRO_ENVIRONMENT_SET_ROTATION.
// Valores 0..3 = 0/90/180/270 grados en sentido antihorario (CCW),
// segun la convencion libretro. Cores como FBNeo lo emiten automaticamente
// para juegos verticales (Cave, agallet, ddonpach, etc.).
static unsigned g_screen_rotation = 0;
static uint16_t* rotation_buffer = NULL;
static std::size_t rotation_buffer_size = 0;
int audio_opened = 0;
// En tu clase/global:
volatile bool audio_closing = false;

/* Tasa a la que se PIDE abrir el dispositivo de audio.  Se abre una sola vez al
 * arrancar y no se vuelve a tocar en toda la sesion: en Xbox 360 el ciclo
 * SDL_OpenAudio/SDL_CloseAudio repetido cuelga libSDLx360 (ver closeGame).  Cada
 * core entrega su audio a su propia tasa y lo adapta AudioRateControl.
 *
 * 48000 y no 44100 porque en la 360 el mastering voice de XAudio2 ya trabaja a
 * 48000, asi que pedir esa misma tasa evita un segundo remuestreo dentro de
 * XAudio2 (SDL_xboxaudio.c, XboxDX_OpenAudio crea el source voice con
 * spec->freq). */
#define AUDIO_DEVICE_RATE 48000

/* Tasa REAL con la que quedo abierto el dispositivo.  Puede no ser
 * AUDIO_DEVICE_RATE: init_sdl_audio lee el `obtained` de SDL, asi que si un
 * driver de Windows abre a otra tasa el resampler usa esta y todo sigue
 * cuadrando en vez de salir desafinado. */
static int g_audio_device_rate = AUDIO_DEVICE_RATE;

/* Tasa REAL de consumo del dispositivo, en miliherzios, 0 hasta la primera
 * ventana.  La publica `sdl_audio_callback` (hilo de audio, contando los frames
 * que el dispositivo se lleva de verdad) y la saca al log `updateGame` (hilo
 * principal).  La declarada de arriba viene del `obtained` de SDL y nunca se ha
 * comprobado; esto es lo que la comprueba.  Ver el bloque largo del callback. */
static volatile unsigned int g_audio_dev_rate_mhz = 0;

/* Ultimos fps/sample_rate que el frontend aplico del core.  Son la guarda de
 * delta del recheck de av_info: tras un cambio de core-options se reconsulta
 * retro_get_system_av_info y solo se reaplica (reset del limitador y del
 * resampler) si de verdad cambiaron.  Hace falta porque algunos cores cambian
 * su temporizado al vuelo (p.ej. nestopia al forzar la region) pero NO emiten
 * RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO, asi que el frontend se quedaria con el
 * fps viejo (limitador capado a la tasa anterior). */
static double g_applied_core_fps         = 0.0;
static double g_applied_core_sample_rate = 0.0;
/* Se pone a true cuando el core avisa de un cambio de opciones (via
 * GET_VARIABLE_UPDATE) para reconsultar av_info una sola vez tras ese retro_run. */
static bool   g_recheck_avinfo_pending   = false;

t_rom_paths romPaths;

/* LiangJH CoreRunner 模式下保存的启动上下文（用于“换个游戏”回跳）。 */
static bool playedFrame = false;
static bool nesRunner = false;
static bool nesCpuJam = false;
static unsigned nesFirstPicture = 0, nesFrames = 0, nesVideoFrames = 0;
static bool videoFailure = false;
static bool coreShutdownRequested = false;

/* 核心上报的端口 0 手柄按键功能名（供悬浮菜单按键设置页展示）。 */
static std::string g_liangjhInputDesc[16];

/* 游戏加载失败诊断采集（供街机/通用加载失败弹窗展示具体缺件、驱动或内存原因）。 */
static std::vector<std::string> g_loadDiagMissing;
static bool g_loadDiagDriverError = false;
static bool g_loadDiagOom = false;
static std::string g_loadDiagLastError;

static void resetLoadDiagnostics()
{
    g_loadDiagMissing.clear();
    g_loadDiagDriverError = false;
    g_loadDiagOom = false;
    g_loadDiagLastError.clear();
}

static void addDiagMissingUnique(const std::string& item)
{
    if (item.empty() || g_loadDiagMissing.size() >= 4)
        return;
    for (std::size_t i = 0; i < g_loadDiagMissing.size(); ++i)
    {
        if (g_loadDiagMissing[i] == item)
            return;
    }
    g_loadDiagMissing.push_back(item);
}

static void collectLoadDiagnosticLine(enum retro_log_level level, const char* msg)
{
    if (!msg || msg[0] == '\0')
        return;
    std::string s(msg);
    while (!s.empty() && (s[s.size() - 1] == '\r' || s[s.size() - 1] == '\n' || s[s.size() - 1] == ' '))
        s.erase(s.size() - 1);
    if (s.empty())
        return;

    if (level == RETRO_LOG_ERROR)
        LOG_ERROR("CORE: %s", s.c_str());

    if (s.find("Failed allocating") != std::string::npos ||
        s.find("Out of memory") != std::string::npos ||
        s.find("out of memory") != std::string::npos)
    {
        g_loadDiagOom = true;
    }

    if (s.find("Game driver not found") != std::string::npos ||
        s.find("Cannot find driver") != std::string::npos ||
        s.find("marked as not working") != std::string::npos ||
        s.find("Failed initializing driver") != std::string::npos)
    {
        g_loadDiagDriverError = true;
    }

    /* FBNeo: "[FBNeo] ROM at index %d with name <name> and CRC ..." */
    std::size_t p = s.find("with name ");
    if (p != std::string::npos)
    {
        std::size_t start = p + 10;
        std::size_t end = s.find(" and CRC", start);
        if (end == std::string::npos) end = s.find(' ', start);
        std::string name = (end != std::string::npos) ? s.substr(start, end - start) : s.substr(start);
        addDiagMissingUnique(name);
    }

    /* FBNeo: "Clone <name> is missing parent" */
    if (s.find("missing parent") != std::string::npos)
    {
        addDiagMissingUnique("parent ROM");
    }

    /* FBA: "[FBA] Failed to find archive: <path>" */
    p = s.find("Failed to find archive:");
    if (p != std::string::npos)
    {
        std::string path = s.substr(p + 23);
        while (!path.empty() && path[0] == ' ') path.erase(0, 1);
        std::size_t slash = path.find_last_of("\\/");
        if (slash != std::string::npos && slash + 1 < path.size())
            path = path.substr(slash + 1);
        addDiagMissingUnique(path);
    }

    /* MAME: "<file> NOT FOUND" */
    p = s.find(" NOT FOUND");
    if (p != std::string::npos && p > 0)
    {
        std::size_t start = s.find_last_of(" \t:", p - 1);
        std::string name = (start == std::string::npos) ? s.substr(0, p) : s.substr(start + 1, p - start - 1);
        addDiagMissingUnique(name);
    }

    if (level == RETRO_LOG_ERROR)
        g_loadDiagLastError = s;
}

// Only inspect FC boot frames. Stop reading pixels once the first picture appears.
static void observeNesFrame(const void* data, unsigned w, unsigned h, size_t pitch)
{
    if (!data || !w || !h || pitch < w*4 || fmt != RETRO_PIXEL_FORMAT_XRGB8888)
        return;
    if (!nesVideoFrames++)
        LOG_INFO("FC video %ux%u pitch=%u XRGB8888", w, h, (unsigned)pitch);
    if (nesFirstPicture || nesFrames >= 900) return;
    const unsigned step = (nesFrames % 30 == 0) ? 1 : 8;
    const uint32_t first = *(const uint32_t*)data & 0xFFFFFF;
    for (unsigned y = 0; y < h; y += step) {
        const uint32_t* row = (const uint32_t*)((const uint8_t*)data + y*pitch);
        for (unsigned x = 0; x < w; x += step) {
            if ((row[x] & 0xFFFFFF) != first) {
                nesFirstPicture = nesFrames + 1;
                LOG_INFO("FC first picture frame=%u", nesFirstPicture);
                return;
            }
        }
    }
}
#ifndef _XBOX
static int coreTestFrame = -1;
#ifdef LJH_BYTE_CHEATS
#include "../../test/unit/byte_cheat_probe.h"
#endif
#endif
static bool finishedSession = false;
static PlaySession playSession;
LaunchContext g_liangjhLaunchContext;
bool g_liangjhHasLaunchContext = false;
/* XGetLaunchData 只允许在进程启动阶段可靠读取一次。缓存读取结果，避免
 * GameMenu 初始化和 loadGameAtStart 重复消费启动数据。 */
static bool g_liangjhLaunchContextRead = false;
extern bool g_liangjhCaptureOverlay;
extern bool g_liangjhSlotTest;
extern bool g_liangjhGuideTest;
extern bool g_liangjhCheatTest;
/* 街机核心一键投币脉冲计数（帧数）：倒计时期间对 port 0 注入 JOYPAD_SELECT。 */
static int g_liangjhCoinPulseFrames = 0;
static bool liangjhHasPsxBios();

// Current ROM path (needed to persist last disc index on closeGame) and to add information
// to the exception
static std::string g_currentRompath;

//Indica si el core puede arrancar sin disco introducido
bool g_currentCoreSupportsNoGame;

bool g_start_from_exception = false;
static std::string g_excp_emulator_path;

struct retro_core_variable {
   const char *key;    // Nombre técnico: "nestopia_region"
   const char *value;  // Nombre visual y opciones: "Region; Auto|NTSC|PAL"
};

struct t_progress_load{
	float loading_progress;
	int total_rom_files;
	int current_rom_file;

	t_progress_load(){
		reset();
	}

	void reset(){
		loading_progress = 0.0f;
		total_rom_files = 10; // Valor estimado o calculado abriendo el zip
		current_rom_file = 0;
	}

} progress_loader;

//Audio Callbacks for Libretro
// Callback para una sola muestra (menos eficiente, pero requerido)
/* Acumulador de la ruta de muestra suelta (ver retro_audio_sample).  A fichero y
 * no static dentro de la funcion para que closeGame pueda vaciarlo y un juego no
 * herede las muestras a medio bloque del anterior. */
#define RETRO_SAMPLE_BLOCK 256
static int16_t     g_singleSampleBlock[RETRO_SAMPLE_BLOCK * 2];
static std::size_t g_singleSampleFrames = 0;


// ─────────────────────────────────────────────
// Helper: split "opt1|opt2|opt3" → vector
// ─────────────────────────────────────────────
namespace {
	std::vector<std::string> splitOptions(const std::string& raw) {
		std::vector<std::string> out;
		std::istringstream ss(raw);
		std::string token;
		while (std::getline(ss, token, '|')) {
			if (!token.empty()) out.push_back(token);
		}
		return out;
	}

	/** Necesitamos borrar ciertos elementos porque sino da la sensacion de que tenemos 
	*   opciones del core duplicadas. Por ejemplo:
	*
	* Key: fbneo-dipswitch-msx_lic2kill-BIOS_-_NOTE__Changes_require_re-start!, Selected: 0
	* Key: fbneo-dipswitch-msx_007tld-BIOS_-_NOTE__Changes_require_re-start!, Selected: 0
	* Key: fbneo-dipswitch-msx_10yard-BIOS_-_NOTE__Changes_require_re-start!, Selected: 0
	*/
	void cleanPrefix(std::map<std::string, std::unique_ptr<cfg::t_emu_props> > &data) {
		const std::string prefijo = "fbneo-dipswitch";
    
		auto it = data.begin();
		while (it != data.end()) {
			// Comprobar si la clave empieza por el prefijo
			if (it->first.compare(0, prefijo.length(), prefijo) == 0) {
				// Guardar el iterador actual y avanzarlo antes de borrar
				auto it_borrar = it++; 
				data.erase(it_borrar);
			} else {
				// Avanzar normalmente si no cumple la condición
				++it;
			}
		}
	}
	/** Necesitamos borrar ciertos elementos porque sino da la sensacion de que tenemos 
	*   opciones del core duplicadas. Por ejemplo:
	*
	* Key: fbneo-dipswitch-msx_lic2kill-BIOS_-_NOTE__Changes_require_re-start!, Selected: 0
	* Key: fbneo-dipswitch-msx_007tld-BIOS_-_NOTE__Changes_require_re-start!, Selected: 0
	* Key: fbneo-dipswitch-msx_10yard-BIOS_-_NOTE__Changes_require_re-start!, Selected: 0
	*
	* Este metodo devolvera la key sin incluir el juego en particular: 
	*      fbneo-dipswitch-msx-BIOS_-_NOTE__Changes_require_re-start!
	*/
	std::string cleanPerGameKey(std::string key){
		std::string validKey = key;
		const std::string prefijo = "fbneo-dipswitch";
		if (validKey.compare(0, prefijo.length(), prefijo) == 0) {
			std::size_t posUnderscore = validKey.find_first_of("_");
			if (posUnderscore != string::npos){
				std::size_t nextMinus = validKey.substr(posUnderscore).find_first_of("-");
				if (nextMinus != string::npos){
					validKey = validKey.substr(0, posUnderscore) + 
						validKey.substr(posUnderscore + nextMinus);
				}
			}
		}
		return validKey;
	}

	// Crea o actualiza una entrada preservando `selected` si ya existía.
	void applyEntry(std::map<std::string, std::unique_ptr<cfg::t_emu_props> > &data,
					const std::string& key,
					std::string description,        // Pasamos por valor para mover
					std::vector<std::string> values, // Pasamos por valor para mover
					int defaultIdx,
					std::vector<std::string> labels,
					const std::string& category = "")
	{
		std::string validKey = cleanPerGameKey(key);

		auto it = data.find(validKey);
		if (it != data.end()) {
			if (it->second->description.empty())
				it->second->description = description;

			if (it->second->values.empty())
				it->second->values = values;

			if (it->second->labels.empty() && !labels.empty())
				it->second->labels = labels;

			if (it->second->cachedValue.empty() && !it->second->values.empty())
				it->second->cachedValue = it->second->values[it->second->selected];

			it->second->isForThisGame = true;
			it->second->category = category;
			// El default lo declara el core (no se persiste); lo refrescamos
			// siempre, incluso en claves ya cargadas de config, para "restaurar".
			it->second->defaultSelected = defaultIdx;

			LOG_DEBUG("[Core Options] SET. Key already defined %s", validKey.c_str());
			return;
		}

		cfg::t_emu_props *raw = new cfg::t_emu_props();
		raw->description = std::move(description);
		raw->values      = std::move(values);
		raw->labels      = std::move(labels);
		raw->selected    = defaultIdx;
		raw->defaultSelected = defaultIdx;
		raw->isForThisGame = true;
		raw->category    = category;

		if (!raw->values.empty())
			raw->cachedValue = raw->values[defaultIdx];

		LOG_DEBUG("[Core Options] SET %s = %s", validKey.c_str(), raw->cachedValue.c_str());
		data[validKey] = std::unique_ptr<cfg::t_emu_props>(raw); 
	}

	void applyEntry(std::map<std::string, std::unique_ptr<cfg::t_emu_props> > &data,
					const std::string& key,
					std::string description,
					std::vector<std::string> values,
					int defaultIdx = 0)
	{
		std::vector<std::string> emptyLabels;
		applyEntry(data, key, description, values, defaultIdx, emptyLabels);
	}
} // anonim namespace


// CRC32 estilo No-Intro de una ROM en memoria. Salta la cabecera iNES (NES, 16B) y
// el header de copier (SNES, 512B) para que el CRC cuadre con el de No-Intro.
static inline uint32_t computeRomCrc(const uint8_t* data, std::size_t size){
	if (!data || size == 0) return 0;
	std::size_t off = 0;
	if (size >= 16 && data[0]=='N' && data[1]=='E' && data[2]=='S' && data[3]==0x1A)
		off = 16;                          // cabecera iNES
	else if ((size % 1024) == 512)
		off = 512;                         // cabecera de copier (SNES, etc.)
	if (off >= size) off = 0;
	uLong c = crc32(0L, Z_NULL, 0);
	c = crc32(c, data + off, (uInt)(size - off));
	return (uint32_t)c;
}

// CRC32 estilo No-Intro de una ROM en disco, para cores need_fullpath (memoryBuffer
// == NULL, solo hay fichero extraido). Streaming por bloques + skip de cabecera
// iNES/SNES. Devuelve 0 si no se puede abrir o si el fichero es demasiado grande:
// las imagenes de CD (cientos de MB) no se hashean -- su CRC no cuadra con No-Intro
// y evitamos el retardo en cada carga (caeria al match por nombre).
static inline uint32_t computeRomCrcFromFile(const std::string& path){
	if (path.empty()) return 0;
	FILE* f = fopen(path.c_str(), "rb");
	if (!f) return 0;
	uint32_t crc = 0;
	do {
		if (fseek(f, 0, SEEK_END) != 0) break;
		long sz = ftell(f);
		if (sz <= 0) break;
		const long CRC_FILE_MAX = 96L * 1024 * 1024;   // tope: no hashear imagenes de CD
		if (sz > CRC_FILE_MAX) break;

		if (fseek(f, 0, SEEK_SET) != 0) break;
		unsigned char head[4] = {0, 0, 0, 0};
		std::size_t nh = fread(head, 1, 4, f);
		long off = 0;
		if (nh >= 4 && head[0]=='N' && head[1]=='E' && head[2]=='S' && head[3]==0x1A)
			off = 16;                        // cabecera iNES
		else if ((sz % 1024) == 512)
			off = 512;                       // cabecera de copier (SNES, etc.)
		if (off >= sz) off = 0;

		if (fseek(f, off, SEEK_SET) != 0) break;
		uLong c = crc32(0L, Z_NULL, 0);
		unsigned char buf[32768];
		std::size_t r;
		while ((r = fread(buf, 1, sizeof(buf), f)) > 0)
			c = crc32(c, buf, (uInt)r);
		if (!ferror(f) && ftell(f) == sz) crc = (uint32_t)c;
	} while (0);
	fclose(f);
	return crc;
}

// A full-path core may have already read the entire ROM from USB.
// Only repeat that read when a local hash lookup or explicit download needs it.
static std::string pendingDiskRom;
static void ensureDiskRomCrc(){
	if (pendingDiskRom.empty()) return;
	if (pendingDiskRom == romPaths.rompath) {
		CrcCache cache(cheatsDataDir("rom_crc.cache"));
		cache.getCrc(pendingDiskRom, g_currentRomCrc, computeRomCrcFromFile);
	} else {
		// Extracted files reuse the same temporary name.
		g_currentRomCrc = computeRomCrcFromFile(pendingDiskRom);
	}
	pendingDiskRom.clear();
}

static bool hasLocalHashLookup(const std::string& sys){
	if (dirutil::fileExists(rdbLocalPath(sys).c_str())) return true;
	dirutil dir;
	const std::string mask = dir.getFolder(romPaths.cht) + Constant::getFileSep() +
		hex8(crcStr(sys)) + "_*.cht";
	WIN32_FIND_DATAA fd;
	HANDLE h = FindFirstFileA(mask.c_str(), &fd);
	if (h != INVALID_HANDLE_VALUE) { FindClose(h); return true; }
	const DWORD err = GetLastError();
	return err != ERROR_FILE_NOT_FOUND && err != ERROR_PATH_NOT_FOUND && err != ERROR_NO_MORE_FILES;
}

static void unescape_newlines(std::string& str) {
    std::string::size_type pos = 0;
    // Busca "\\n" (representado en código como "\\\\n")
    while ((pos = str.find("\\n", pos)) != std::string::npos) {
        str.replace(pos, 2, "\n"); // Reemplaza 2 caracteres por 1 salto de línea
        ++pos; // Avanza para evitar bucles infinitos
    }
}

void retro_log_printf(enum retro_log_level level, const char *fmt, ...) {
    if (nesRunner && level >= RETRO_LOG_WARN && fmt) {
        if (strstr(fmt, "Cpu: Jammed")) {
            if (!nesCpuJam) LOG_ERROR("FC CPU jam at frame %u", nesFrames + 1);
            nesCpuJam = true;
        } else if (!gameMenu->romLoaded) {
            char detail[256];
            va_list args;
            va_start(args, fmt);
            _vsnprintf_s(detail, sizeof(detail), _TRUNCATE, fmt, args);
            va_end(args);
            LOG_WARN("FC: %s", detail);
        }
    }
    #ifndef DEBUG_LOG
    if (level != RETRO_LOG_ERROR && gameMenu->romLoaded) {
        return;
    }
    #endif

	const unsigned int MAX_BUFFER = 256;
	char buffer[MAX_BUFFER] = {0}; 
    va_list args;
    va_start(args, fmt);
    int len = _vsnprintf_s(buffer, MAX_BUFFER, _TRUNCATE, fmt, args);
    va_end(args);
    buffer[MAX_BUFFER - 1] = '\0';

	if (!gameMenu->romLoaded && (level >= RETRO_LOG_WARN || strstr(buffer, "missing parent") != NULL || strstr(buffer, "NOT FOUND") != NULL)) {
		collectLoadDiagnosticLine(level, buffer);
	}

	//This code is intended to detect loading process for fbanext and mame
    if (!gameMenu->romLoaded && progress_loader.total_rom_files > 0) {
        if (strstr(buffer, "Opening ROM file:")) {
            progress_loader.current_rom_file++;
            float progress = (float)progress_loader.current_rom_file / (float)progress_loader.total_rom_files;
            gameMenu->drawLoadingProgressBar(gameMenu->overlay, (progress > 1.0f) ? 1.0f : progress);
        }
    }

	//Log the output of the core
	#ifdef DEBUG_LOG
		OutputDebugStringA(buffer);
	#else 
		if (level == RETRO_LOG_ERROR) {
			OutputDebugStringA(buffer);
		}
	#endif
}

/**
*
*/
void initializeMenus(ListMenu &menuData, GameMenu &gameMenu, CfgLoader &cfgLoader){
    struct ListStatus menuBeforeExit;
	dirutil dir;

    int retMenu = cfgLoader.recoverGameMenuPos(menuBeforeExit);
    if (retMenu == 0){
        if (menuBeforeExit.layout != menuData.layout){
            menuData.setLayout(menuBeforeExit.layout, gameMenu.overlay->w, gameMenu.overlay->h);
        }
        menuData.animateBkg = menuBeforeExit.animateBkg;
    }

	if (retMenu == 0 && menuBeforeExit.zipname[0] != '\0' && menuBeforeExit.zippedPath[0] != '\0'){
		LOG_DEBUG("Loading zip %s...", menuBeforeExit.zipname);
		LOG_DEBUG("...Internal path %s", menuBeforeExit.zippedPath);
		menuData.listZipped.setInternalDir(menuBeforeExit.zippedPath);
		menuData.listZipped.dir = dir.getFolder(menuBeforeExit.zipname);
		menuData.listZipped.file = dir.getFileName(menuBeforeExit.zipname);
		FILE_STATUS fs = gameMenu.listableZip(menuData, FS_ZIP_CD);
		//Load the background and the title
		gameMenu.loadBgImageAndTitleEmu();
	} else {
		if (menuBeforeExit.relativePath[0] != '\0'){
			menuData.listDir.setRelativePath(menuBeforeExit.relativePath);
		}
		gameMenu.loadEmuCfg(menuData);
	}

    if (retMenu == 0 && menuData.maxLines == menuBeforeExit.maxLines 
		&& menuBeforeExit.iniPos >= 0 && menuBeforeExit.iniPos < menuData.listSize
		&& menuBeforeExit.endPos > 0 && menuBeforeExit.endPos <= menuData.listSize
		&& menuBeforeExit.curPos > 0 && menuBeforeExit.curPos < menuData.listSize){
		//Setting the filter if it was set
		menuData.gameDataFields.onlyParents = menuBeforeExit.onlyParents;
		menuData.gameDataFields.posManufacturer = menuBeforeExit.posManufacturer;
		menuData.gameDataFields.posSystem = menuBeforeExit.posSystem;
		menuData.gameDataFields.posYear = menuBeforeExit.posYear;
		menuData.checkFilter();
		//Seting the menu to the proper position and the selected element
		menuData.iniPos = menuBeforeExit.iniPos;
        menuData.endPos = menuBeforeExit.endPos;
        menuData.curPos = menuBeforeExit.curPos;
    } else {
		//Algun dato no es correcto segun el tamanyo de la lista
		menuData.resetIndexPos();
	}
    gameMenu.createMenuImages(menuData);
}

/* Prepara el audio para el juego que se acaba de cargar.
 *
 * NO abre ni reabre el dispositivo: eso se hizo una sola vez al arrancar
 * (init_sdl_audio con AUDIO_DEVICE_RATE).  Aqui solo se le dice al resampler a
 * que tasa entrega este core, y se reanuda el callback que closeGame dejo
 * pausado.
 *
 * Antes esto abria el device con la tasa del PRIMER juego y se quedaba asi para
 * toda la sesion, de modo que un juego posterior con otra tasa sonaba a
 * velocidad y tono equivocados.  La valvula de escape que habia (RESET_AUDIO,
 * reabrir el device) queda eliminada porque reexponia el cuelgue de
 * SDL_OpenAudio/SDL_CloseAudio de libSDLx360 en la 360; ahora el desajuste se
 * resuelve remuestreando, sin tocar el dispositivo. */
void initGameAudio(double sampleRate){
	/* La musica NO se libera aqui.  Se libero mientras el criterio era "solo
	 * suena sin ROM cargada", pero ahora suena tambien en el menu de pausa
	 * (EMU_MENU con juego cargado), asi que tiene que sobrevivir a la carga: si
	 * se liberase, cada vez que abrieras el menu habria que releer el fichero
	 * entero de disco, y en la 360 eso es un tiron perceptible cada vez.
	 *
	 * Quien decide si suena o no es musicWantedFor(estado); durante la partida
	 * no se decodifica ni se lee nada, solo se queda el fichero en RAM. */
	if (!audio_opened){
		/* Red de seguridad: si por lo que sea el arranque no pudo abrirlo,
		 * intentarlo aqui -- pero SIEMPRE a la tasa del dispositivo, nunca a la
		 * del core. */
		init_sdl_audio(AUDIO_DEVICE_RATE);
	} else {
		SDL_PauseAudio(0);
	}

	gameMenu->g_audioRate.init(BUFF_SIZE);
	gameMenu->g_audioRate.setRates(sampleRate, (double)g_audio_device_rate);
	/* El sintetizador MIDI se mezcla ANTES del resampler, o sea a la tasa del
	 * core, no a la del dispositivo.  Si el juego nuevo declara otra, hay que
	 * reafinarlo o sonaria a destiempo y desafinado. */
	LOG_INFO("Audio: core a %.1f Hz -> dispositivo a %d Hz (ratio %.4f)\n",
		sampleRate, g_audio_device_rate, gameMenu->g_audioRate.getBaseRatio());
}

bool extractAndLoadGame(std::string rompath, bool tmpDelete = true){
	bool container = false;
	bool isM3U = false;
	struct retro_system_info info;
	memset(&info, 0, sizeof(info));
	bool gameLoaded;
	unzippedFileInfo unzipped;
	const std::string tempDir = Constant::getTmpDir();
	const bool bios_only = rompath.compare(BIOS_ONLY) == 0;
	dirutil dir;

	// Don't delete the tmp dir if the rom we pretend to load is inside it.
	// That is for the new functionality to be able to load a romfile that is inside the file structure
	// of a zip file, and has previously extracted to the tmp dir to be loaded next. 
	// See GameMenu::listableZip and ZipBrowser class
	tmpDelete = tmpDelete && !dir.isChild(tempDir, rompath);

	romPaths.rompath.clear();
	closeGame();

	//Loading the rompaths
	g_currentRompath = rompath;
	resetLoadDiagnostics();
	for (int i = 0; i < 16; ++i) g_liangjhInputDesc[i].clear();
	nesRunner = CoreIdentity::ResolveCoreKey(Constant::getAppExecutable()) == "core_nes";
	nesFirstPicture = nesFrames = nesVideoFrames = 0;
	videoFailure = nesCpuJam = coreShutdownRequested = false;

	//Obtain the valid extensions to be loaded from the core information received
	retro_get_system_info(&info);
	std::string allowedExtensions = Constant::replaceAll(info.valid_extensions, "|", " ");
	LOG_DEBUG("Extensiones: %s\n", info.valid_extensions);

	if (bios_only) {
		LOG_DEBUG("BIOS-only mode: skipping container detection / unzip\n");
		/* Dejar unzipped en estado "vacio coherente" — los siguientes
		 * pasos del flujo comun lo veran como "no hay fichero". */
		unzipped.errorCode = 0;
		unzipped.extractedPath = "";
		unzipped.originalPath  = "";
		unzipped.memoryBuffer  = NULL;
		unzipped.romsize       = 0;
	} else {
		detectContainer(rompath, isM3U, container);
		/* 遵循 libretro block_extract 标志：FBNeo 等街机核心需直接接收完整 ZIP 路径。 */
		const bool noUncompress = gameMenu->getCfgLoader()->getCfgEmu()->no_uncompress || info.block_extract || container;
		if (noUncompress){
			LOG_DEBUG("Loading rom directly %s", rompath.c_str());
			progress_loader.reset();
			progress_loader.total_rom_files = getZipFileCountFiltered(rompath);

			if (!container){
				// Dibujamos la barra inicial al 0%
				gameMenu->drawLoadingProgressBar(gameMenu->overlay, 0.0f);
			}
			unzipped.errorCode = 0;
			unzipped.extractedPath = rompath;
			unzipped.originalPath  = rompath;
		} else {
			if (tmpDelete && dir.dirExists(tempDir.c_str())){
				dir.borrarDir(tempDir);
			}
			/* LiangJH: Xenia 下 game:\ 为只读，createDir 会失败；普通 ROM 与内存
			   解压（!info.need_fullpath）无需写 tmp，先尝试创建再交由 unzipOrLoad 判定。 */
			dir.createDir(tempDir);
			LOG_DEBUG("Unzipping or loading rom %s", rompath.c_str());
			unzipped = unzipOrLoad(rompath, allowedExtensions, !info.need_fullpath, tempDir);
		}

		if (unzipped.errorCode != 0){
			LOG_ERROR("No se ha podido abrir el fichero o no se puede descomprimir: %s", rompath.c_str());
			gameMenu->showSystemMessage(LanguageManager::instance()->get("msg.openfileerror") + rompath, 3000);
			return false;
		}
	}

	// Llamada para iniciar el core
	retro_init();
	
	if (bios_only) {
		// Pasar NULL al core: el core debe haber anunciado SET_SUPPORT_NO_GAME.
		gameLoaded = retro_load_game(NULL);
	} else if (!unzipped.extractedPath.empty() || !info.need_fullpath){
		// Duplicamos el string para asegurar que la memoria no desaparezca durante la carga
		char* safePath = NULL;
		if (!unzipped.extractedPath.empty())
			safePath = strdup(unzipped.extractedPath.c_str());

		struct retro_game_info game = { safePath, unzipped.memoryBuffer, unzipped.romsize, NULL };
		// Multi-disc: si es un M3U, indicamos al core qué disco cargar de inicio
		// antes de retro_load_game (asi el savestate coincide con el disco correcto).
		findInitialImage(rompath, isM3U);
		// ******* Cargamos el juego en memoria **********
		gameLoaded = retro_load_game(&game);
		// ***********************************************
		if (safePath != NULL) 
			free(safePath);
	} else {
		LOG_ERROR("No se ha podido obtener el path del fichero extraido: %s", unzipped.originalPath.c_str());
		gameMenu->showSystemMessage(LanguageManager::instance()->get("msg.openfileerror") + rompath, 3000);
		return false;
	}

	g_currentRomCrc = 0;
	pendingDiskRom.clear();
	if (gameLoaded) {
		gameMenu->setRomPaths(rompath);
		const std::string sys = getRdbSystemName();
		if (!bios_only && !sys.empty()) {
			if (unzipped.memoryBuffer && unzipped.romsize > 0) {
				// This buffer is released below, including for single-ROM ZIPs.
				g_currentRomCrc = computeRomCrc((const uint8_t*)unzipped.memoryBuffer, unzipped.romsize);
			} else {
				pendingDiskRom = unzipped.extractedPath;
				if (hasLocalHashLookup(sys)) ensureDiskRomCrc();
			}
		}
	}
	if (unzipped.memoryBuffer){
		free(unzipped.memoryBuffer);
		unzipped.memoryBuffer = NULL;
	}


	return gameLoaded;
}

/**
* Obtains all the parameters sent by RETRO_ENVIRONMENT_SET_VARIABLES and sets the parameter map in memory
* with all the values
*/
void processParameters(const retro_variable* vars, std::map<std::string, std::unique_ptr<cfg::t_emu_props> > &paramsMap){
	//cleanPrefix(gameMenu->getCfgLoader()->startupLibretroParams);
	for (int i = 0; vars[i].key != nullptr; ++i) {
		// 1. Protección contra keys vacias (basura recurrente en algunos cores)
		if (vars[i].key[0] == '\0') continue;

		const std::string key      = vars[i].key;
		// 2. Protección contra valores nulos o vacíos
		if (!vars[i].value || vars[i].value[0] == '\0') {
			LOG_DEBUG("[Core Options] SKIP: Key %s has no value string", key.c_str());
			continue;
		}

		const std::string rawValue = vars[i].value;
		const std::size_t sep = rawValue.find("; ");

		// 3. Protección de Formato: Si no hay "; ", el core está enviando algo fuera de estándar
		if (sep != std::string::npos && sep > 0) {
			std::string desc = rawValue.substr(0, sep);
			std::string optionsPart = rawValue.substr(sep + 2);

			// 4. Validación extra: ¿Hay opciones después del separador?
			if (!optionsPart.empty()) {
				std::vector<std::string> values = splitOptions(optionsPart);
                
				if (!values.empty()) {
					LOG_DEBUG("[Core Options] PARSE OK: %s", key.c_str());
					applyEntry(paramsMap, key, desc, std::move(values), 0);
				} else {
					LOG_DEBUG("[Core Options] ERROR: No split tokens in %s", key.c_str());
				}
			}
		} else {
			// DOSBox Pure a veces envía notificaciones que no son definiciones de opciones
			LOG_DEBUG("[Core Options] INFO: Key %s format not recognized (Value: %s)", key.c_str(), rawValue.c_str());
		}
	}
}

/**
* Sets a parameter value if it exists on the parameter map
*/
bool setParameter(retro_variable* var, std::map<std::string, std::unique_ptr<cfg::t_emu_props> > &paramsMap){
	auto it = paramsMap.find(var->key);
	if (it == paramsMap.end()) {
		var->value = nullptr;
		return false;
	}

	const int nVals = static_cast<int>(it->second->values.size());
	const int sel   = it->second->selected;

	if (nVals > 0 && sel >= 0 && sel < nVals)
		it->second->cachedValue = it->second->values[sel];
	else if (nVals > 0)
		it->second->cachedValue = it->second->values[0];
	else {
		var->value = nullptr;
		return false;
	}
	var->value = it->second->cachedValue.c_str();
	LOG_DEBUG("[Core Options] GET %s = %s", var->key, var->value);
	return true;
}


/* Aplica el timing que declara el core: reconfigura el limitador de fps y el
 * ratio del resampler (sin reabrir el dispositivo) y refresca el aspect ratio.
 * Apunta lo aplicado en g_applied_core_* para que el recheck sepa si algo
 * cambio.  Lo usan el handler de SET_SYSTEM_AV_INFO y el recheck tras un cambio
 * de core-options en caliente. */
static void applyCoreAvInfo(const struct retro_system_av_info& av) {
	/* LOS TRES RELOJES, juntos y en una sola linea, porque el subsistema de
	 * sincronizacion deriva sus consignas de ellos y hasta ahora no se
	 * reconciliaban:
	 *
	 *   core      lo que declara el juego (N64: ~60,13 Hz)
	 *   panel     contra lo que de verdad se presenta (59,94 NTSC / 50,00 PAL)
	 *   audio     el dispositivo, fijo y abierto una sola vez
	 *
	 * Si `panel` y `core` difieren, la rejilla de deadlines y la de vblanks
	 * derivan una contra otra: a 60,00 frente a 59,94 son ~1 ms cada 60 frames,
	 * con un batido de ~17 s.  Eso es lo que se estaba midiendo como "la mitad
	 * de los frames llegan tarde" con el emulador a pleno rendimiento, y es la
	 * medida que decide si el rediseno del pacing va por ahi. */
	{
		const float panel = SDL_XBOX_GetRefreshRate();
		LOG_INFO("Sync: relojes -> core %.4f Hz | panel %.4f Hz%s | audio %d Hz | desvio core-panel %.3f%%\n",
			av.timing.fps,
			panel,
			(panel <= 0.0f) ? " (DESCONOCIDO)" : "",
			(int)g_audio_device_rate,
			(panel > 0.0f && av.timing.fps > 0.0)
				? (float)((av.timing.fps / (double)panel - 1.0) * 100.0) : 0.0f);
	}

	refresco50AvInfo(av.timing.fps);   //panel a 50 Hz si el core pasa a ir a 50 fps
	gameMenu->sync->setCoreFps(av.timing.fps);
	gameMenu->g_audioRate.reset();
	gameMenu->g_audioRate.init(BUFF_SIZE);
	/* Con el dispositivo fijo, un cambio de tasa no obliga a reabrir nada:
	 * basta recalcular el ratio del resampler. */
	if (av.timing.sample_rate > 0.0){
		gameMenu->g_audioRate.setRates(av.timing.sample_rate,
			(double)g_audio_device_rate);
		LOG_INFO("Audio: el core cambia a %.1f Hz (ratio %.4f)\n",
			av.timing.sample_rate, gameMenu->g_audioRate.getBaseRatio());
	}
	if (av.geometry.aspect_ratio > 0.0f){
		aspectRatioValues[RATIO_CORE] = av.geometry.aspect_ratio;
	}
	g_applied_core_fps         = av.timing.fps;
	g_applied_core_sample_rate = av.timing.sample_rate;
}

/* Funciones de acceso para que otros modulos puedan consultar los descriptores */
const struct retro_memory_descriptor* get_core_memory_descriptors(unsigned* out_count) {
    if (out_count) *out_count = g_num_mem_descriptors;
    return g_mem_descriptors;
}

/*obteniendo y enviando datos al core de libretro*/
static bool retro_environment(unsigned cmd, void *data) {
	static char dirSystem[MAX_PATH] = {0};
	static char savePath[MAX_PATH] = {0};

    switch (cmd) {
        case RETRO_ENVIRONMENT_GET_LOG_INTERFACE: {
			struct retro_log_callback *log = (struct retro_log_callback*)data;
			log->log = retro_log_printf;
            return true;
        }

		case RETRO_ENVIRONMENT_SET_MESSAGE: {
			const struct retro_message *msg = (const struct retro_message*)data;
			if (msg && msg->msg){
				//LOG_DEBUG("NOTIFICACION DEL CORE: %s (Duracion: %u frames)", msg->msg, msg->frames);
				gameMenu->showSystemMessage(msg->msg, (unsigned)((msg->frames * 1000) / 60));
			}
			return true;
        }

		// Rotacion solicitada por el core (juegos verticales tipo TATE).
		// Aceptamos el comando y aplicamos la rotacion al framebuffer en sw_refresh.
		case RETRO_ENVIRONMENT_SET_ROTATION: {
			const unsigned *rot = (const unsigned*)data;
			g_screen_rotation = rot ? (*rot & 3u) : 0u;
			LOG_DEBUG("SET_ROTATION solicitada por el core: %u (%u grados CCW)",
			          g_screen_rotation, g_screen_rotation * 90);
			return true;
		}

		case RETRO_ENVIRONMENT_GET_VFS_INTERFACE: {
			struct retro_vfs_interface_info* vfs_info = (struct retro_vfs_interface_info*)data;
			// Si el core pide version 1, 2 o 3, le damos nuestra v3
			if (vfs_info->required_interface_version <= 3) {
				vfs_info->iface = &vfs_interface;
				return true;
			}
			return false;
		}

		case RETRO_ENVIRONMENT_SET_DISK_CONTROL_INTERFACE: {
            const struct retro_disk_control_callback *cb =
                (const struct retro_disk_control_callback*)data;

			if (cb) {
                disk_control = *cb; // Copiamos las funciones que nos da el core
                // Caso simetrico: si el core SOLO registra la basic (cores antiguos
                // o builds sin EXT), replicamos los 7 callbacks comunes en
                // disk_control_ext para que el codigo que lo consuma los vea
                // poblados. Los 3 callbacks exclusivos de EXT (set_initial_image,
                // get_image_path, get_image_label) quedan a NULL y DEBEN
                // consultarse siempre con guard "if (disk_control_ext.xxx)".
                disk_control_ext.set_eject_state     = cb->set_eject_state;
                disk_control_ext.get_eject_state     = cb->get_eject_state;
                disk_control_ext.get_image_index     = cb->get_image_index;
                disk_control_ext.set_image_index     = cb->set_image_index;
                disk_control_ext.get_num_images      = cb->get_num_images;
                disk_control_ext.replace_image_index = cb->replace_image_index;
                disk_control_ext.add_image_index     = cb->add_image_index;
				g_hasDiskControl = true;
                LOG_DEBUG("Interfaz de control de disco registrada por el core.");
            }
            return true;
        }


        // Es muy probable que en 2026 tambien te pida la version extendida (V1)
        case RETRO_ENVIRONMENT_SET_DISK_CONTROL_EXT_INTERFACE: {
            const struct retro_disk_control_ext_callback *cb =
                (const struct retro_disk_control_ext_callback*)data;

            if (cb) {
                disk_control_ext = *cb;
                // Si el core registra SOLO la EXT (comportamiento estandar:
                // no llamara a SET_DISK_CONTROL_INTERFACE si esta retorna true),
                // replicamos los 7 callbacks comunes en la estructura basic
                // para que swapDisc/swapToNewDisc los vean poblados.
                disk_control.set_eject_state     = cb->set_eject_state;
                disk_control.get_eject_state     = cb->get_eject_state;
                disk_control.get_image_index     = cb->get_image_index;
                disk_control.set_image_index     = cb->set_image_index;
                disk_control.get_num_images      = cb->get_num_images;
                disk_control.replace_image_index = cb->replace_image_index;
                disk_control.add_image_index     = cb->add_image_index;
				g_hasDiskControl = true;
                LOG_DEBUG("Interfaz de control de disco extendida registrada.");
            }
            return true;
        }

        case RETRO_ENVIRONMENT_GET_GAME_INFO_EXT:
            // Al devolver false, el core entiende que este frontend es simple
            // y usara la estructura retro_game_info estandar.
            return false;

        case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT: {
            // El core envia un puntero al formato que desea usar
            enum retro_pixel_format requested = *(enum retro_pixel_format*)data;
			LOG_DEBUG("Solicitando pixelformat %d", (int)requested);
			fmt = requested; // Guarda esto en tu 
			// MAME suele requerir 0RGB1555 o XRGB8888. 
			// Aceptamos lo que pida
			if (requested == RETRO_PIXEL_FORMAT_0RGB1555 || 
				requested == RETRO_PIXEL_FORMAT_RGB565   || 
				requested == RETRO_PIXEL_FORMAT_XRGB8888) {
				LOG_INFO("Formato de pixel aceptado: %d", requested);
				return true; 
			}
			LOG_ERROR("Core solicita un formato totalmente incompatible");
			return false;
        }

		case RETRO_ENVIRONMENT_GET_CAN_DUPE: {
			// Aqui le decimos al nucleo que el frontend Si puede duplicar frames.
			*(bool*)data = true; 
			return true;
		}

		case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS: {
			const struct retro_input_descriptor* descs =
				(const struct retro_input_descriptor*)data;
			if (descs != NULL) {
				for (int i = 0; i < 16; ++i) g_liangjhInputDesc[i].clear();
				for (const struct retro_input_descriptor* d = descs; d->description != NULL; ++d) {
					if (d->port == 0 && (d->device & RETRO_DEVICE_MASK) == RETRO_DEVICE_JOYPAD && d->id < 16) {
						g_liangjhInputDesc[d->id] = d->description;
					}
				}
			}
			return true;
		}

		case RETRO_ENVIRONMENT_GET_INPUT_BITMASKS:
			// Al devolver true, le decimos al core: 
			// "Si, puedes pedirme todos los botones de golpe".
			return true;


		case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:{
			std::string currentPath = gameMenu->getCfgLoader()->configMain[cfg::libretrosystem].valueStr;

			// strncpy_s copia, asegura el \0 y devuelve 0 si todo ha ido bien.
			// Si currentPath es más grande que dirSystem, el programa fallara de forma segura en modo debug.
			if (strncpy_s(dirSystem, sizeof(dirSystem), currentPath.c_str(), _TRUNCATE) != 0) {
				// Manejo de error si la ruta era demasiado larga
				return false;
			}

			*(const char**)data = dirSystem;
			return true;
		}

		case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO:{
			/* Un core puede cambiar su tasa a mitad de partida (p.ej. FBNeo al
			 * pasar de cart a CD).  El helper reconfigura limitador + resampler
			 * sin reabrir el dispositivo y deja anotado lo aplicado. */
			const struct retro_system_av_info *av_info = (const struct retro_system_av_info *)data;
			applyCoreAvInfo(*av_info);
			return true;
		}

		case RETRO_ENVIRONMENT_SET_GEOMETRY:{
			const struct retro_game_geometry *geom = (const struct retro_game_geometry*)data;
			if (geom && geom->aspect_ratio > 0.0f){
				aspectRatioValues[RATIO_CORE] = geom->aspect_ratio;
			}
			return true;
		}
		case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY: {
			std::string currentPath = gameMenu->getSramPath();

            // Copiamos el nuevo path al buffer fijo de forma segura
            strncpy(savePath, currentPath.c_str(), sizeof(savePath) - 1);
            savePath[sizeof(savePath) - 1] = '\0'; // Aseguramos el cierre nulo

            // Entregamos SIEMPRE la misma direccion de memoria
            *(const char**)data = savePath;
            return true;
		}

		case RETRO_ENVIRONMENT_SET_SUBSYSTEM_INFO:
		{
			//const struct retro_subsystem_info *info = (const struct retro_subsystem_info*)data;
			//// 1. Limpiar lista de subsistemas previa
			////gameMenu->clearSubsystems();
			//// 2. Iterar y guardar
			//while (info->ident) {
			//	//gameMenu->registerSubsystem(info);
			//	LOG_DEBUG("variable - %s:, %s, %d, %d, %s, %s", info->desc, info->ident, info->id, info->num_roms, info->roms->valid_extensions, info->roms->desc);
			//	info++;
			//}
			return true;
		}
		// RETRO_ENVIRONMENT_SET_VARIABLES (formato clasico) ──────────────────
		case RETRO_ENVIRONMENT_SET_VARIABLES:
		{
			const auto* vars = static_cast<const retro_variable*>(data);
			if (!vars) return false;

			// V0 has no categories: drop any left over from a previous V2 core so the
			// menu stays flat (all these options carry an empty category anyway).
			gameMenu->getCfgLoader()->libretroCategories.clear();

			//Some cores don't publish their options until a rom is loaded, so we need to diferenciate them
			//from the game specific ones to be able to store them separately
			if (!gameMenu->romLoaded && g_currentRompath.empty()){
				processParameters(vars, gameMenu->getCfgLoader()->startupLibretroParams);
			} else {
				//We clear the previous game configuration if it existed
				gameMenu->getCfgLoader()->gameSpecificLibretroParams.clear();
				processParameters(vars, gameMenu->getCfgLoader()->gameSpecificLibretroParams);
			}
			gameMenu->configMenus->poblarCoreOptions(gameMenu->getCfgLoader());
			gameMenu->configMenus->resetIndexPos();

			return true;
		}


		// RETRO_ENVIRONMENT_GET_LANGUAGE ────────────────────────────────────
		case RETRO_ENVIRONMENT_GET_LANGUAGE:
		{
			unsigned* lang = static_cast<unsigned*>(data);
			if (!lang) return false;

			const std::string langStr = gameMenu->getCfgLoader()->configMain[cfg::mainLang].valueStr;

			if (langStr == "es")      *lang = RETRO_LANGUAGE_SPANISH;
			else if (langStr == "fr") *lang = RETRO_LANGUAGE_FRENCH;
			else if (langStr == "de") *lang = RETRO_LANGUAGE_GERMAN;
			else if (langStr == "it") *lang = RETRO_LANGUAGE_ITALIAN;
			else if (langStr == "pt") *lang = RETRO_LANGUAGE_PORTUGUESE_BRAZIL;
			else if (langStr == "ru") *lang = RETRO_LANGUAGE_RUSSIAN;
			else if (langStr == "ko") *lang = RETRO_LANGUAGE_KOREAN;
			else if (langStr == "ja") *lang = RETRO_LANGUAGE_JAPANESE;
			else if (langStr == "nl") *lang = RETRO_LANGUAGE_DUTCH;
			else if (langStr == "pl") *lang = RETRO_LANGUAGE_POLISH;
			else if (langStr == "ar") *lang = RETRO_LANGUAGE_ARABIC;
			else if (langStr == "tr") *lang = RETRO_LANGUAGE_TURKISH;
			else if (langStr == "zh") *lang = RETRO_LANGUAGE_CHINESE_SIMPLIFIED;
			else                      *lang = RETRO_LANGUAGE_ENGLISH;

			return true;
		}

		// RETRO_ENVIRONMENT_GET_VARIABLE ─────────────────────────────────────
		case RETRO_ENVIRONMENT_GET_VARIABLE:
		{
			retro_variable* var = static_cast<retro_variable*>(data);
			if (!var || !var->key) return false;

			//Search first in the core parameters list
			if (!setParameter(var, gameMenu->getCfgLoader()->startupLibretroParams)){
				//If not found, search the parameter in the game specific parameters list
				return setParameter(var, gameMenu->getCfgLoader()->gameSpecificLibretroParams);
			}
			return true;
		}



		// RETRO_ENVIRONMENT_SET_CORE_OPTIONS / _INTL (V1) ──────────────────
		case RETRO_ENVIRONMENT_SET_CORE_OPTIONS:
		case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_INTL:
		{
			const retro_core_option_definition* usDefs = nullptr;
			const retro_core_option_definition* localDefs = nullptr;

			// V1 has no categories: drop any left over from a previous V2 core so the
			// menu stays flat (applyEntry below sets an empty category on every option).
			gameMenu->getCfgLoader()->libretroCategories.clear();

			if (cmd == RETRO_ENVIRONMENT_SET_CORE_OPTIONS) {
				usDefs = static_cast<const retro_core_option_definition*>(data);
				if (!usDefs) return false;
			} else {
				const auto* intl = static_cast<const retro_core_options_intl*>(data);
				if (!intl || !intl->us) return false;
				usDefs = intl->us;
				const std::string lang = gameMenu->getCfgLoader()->configMain[cfg::mainLang].valueStr;
				if (intl->local && lang != "en")
					localDefs = intl->local;
			}

			// Construir un mapa de local key -> index para busqueda rapida
			std::map<std::string, int> localMap;
			if (localDefs) {
				for (int i = 0; localDefs[i].key != nullptr; ++i)
					localMap[localDefs[i].key] = i;
			}

			for (int i = 0; usDefs[i].key != nullptr; ++i) {
				const std::string key = usDefs[i].key;

				// Si existe entrada local, usar su desc y labels; si no, usar us
				const retro_core_option_definition* locEntry = nullptr;
				if (localDefs && localMap.count(key))
					locEntry = &localDefs[localMap[key]];

				const std::string desc = Constant::ansiToUtf8(
					(locEntry && locEntry->desc) ? locEntry->desc :
					(usDefs[i].desc ? usDefs[i].desc : ""));

				std::vector<std::string> values, labels;
				for (int j = 0;
					 j < RETRO_NUM_CORE_OPTION_VALUES_MAX && usDefs[i].values[j].value != nullptr;
					 ++j)
				{
					values.push_back(usDefs[i].values[j].value);
					// Label: de local si existe y no esta vacio, si no de us, si no el value key
					const char* lbl = nullptr;
					if (locEntry && locEntry->values[j].value)
						lbl = locEntry->values[j].label;
					if (!lbl || !*lbl)
						lbl = usDefs[i].values[j].label;
					labels.push_back(lbl && *lbl ? Constant::ansiToUtf8(lbl) : usDefs[i].values[j].value);
				}

				// default_value siempre de us
				int defaultIdx = 0;
				if (usDefs[i].default_value) {
					const std::string defVal = usDefs[i].default_value;
					for (int j = 0; j < static_cast<int>(values.size()); ++j) {
						if (values[j] == defVal) { defaultIdx = j; break; }
					}
				}

				applyEntry(gameMenu->getCfgLoader()->startupLibretroParams, key, desc, values, defaultIdx, labels);
			}
			gameMenu->configMenus->poblarCoreOptions(gameMenu->getCfgLoader());
			gameMenu->configMenus->resetIndexPos();
			return true;
		}

		// RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION ──────────────────────────────
		case RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION: {
			if (data) *(unsigned*)data = 2; //Soportamos V2
			return true;
		}

		// RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2 / _V2_INTL ──────────────────
		case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2:
		case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2_INTL:
		{
			const retro_core_options_v2* v2 = nullptr;
			const retro_core_options_v2* usV2 = nullptr;
			//Fbneo uses lots of parameters for cheats and dips, so it is mandatory
			//to clear them before
			gameMenu->getCfgLoader()->gameSpecificLibretroParams.clear();
			gameMenu->getCfgLoader()->libretroCategories.clear();

			if (cmd == RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2) {
				v2 = static_cast<const retro_core_options_v2*>(data);
			} else {
				const auto* intl = static_cast<const retro_core_options_v2_intl*>(data);
				if (!intl || !intl->us) return false;
				usV2 = intl->us;
				v2 = intl->us;
				const std::string lang = gameMenu->getCfgLoader()->configMain[cfg::mainLang].valueStr;
				if (intl->local && lang != "en")
					v2 = intl->local;
			}

			if (!v2 || !v2->definitions) return false;

			const auto defs = v2->definitions;
			std::vector<std::string> categoriesVec(std::begin(gameCategories), std::end(gameCategories));

			// Parse the category definitions (key -> display desc), preserving the
			// order the core declares them. Used to build the per-category submenus.
			// Localized desc comes from v2 (already the local table when _V2_INTL);
			// fall back to the US table by key when the local desc is missing.
			if (v2->categories) {
				auto& cfgCats = gameMenu->getCfgLoader()->libretroCategories;
				for (int c = 0; v2->categories[c].key != nullptr; ++c) {
					const std::string catKey = v2->categories[c].key;
					const char* catDesc = v2->categories[c].desc;
					if (!catDesc && usV2 && usV2->categories) {
						for (int k = 0; usV2->categories[k].key != nullptr; ++k) {
							if (catKey == usV2->categories[k].key) { catDesc = usV2->categories[k].desc; break; }
						}
					}
					cfgCats.push_back(std::make_pair(catKey,
						Constant::ansiToUtf8(catDesc && *catDesc ? catDesc : catKey.c_str())));
				}
			}

			for (int i = 0; defs[i].key != nullptr; ++i) {
				const std::string key  = defs[i].key;

				// Ocultar Debug Dip de FBNeo (neogeo) - no aportan nada al usuario
				if (key.compare(0, 16, "fbneo-debug-dip-") == 0)
					continue;

				// Fallback a us por key (no por indice, los arrays pueden diferir en orden/cantidad)
				const char* srcDesc = defs[i].desc;
				if (!srcDesc && usV2 && usV2->definitions) {
					for (int k = 0; usV2->definitions[k].key != nullptr; ++k) {
						if (key == usV2->definitions[k].key) {
							srcDesc = usV2->definitions[k].desc;
							break;
						}
					}
				}

				// Para las opciones con categoria el core envia ademas desc_categorized:
				// el mismo nombre pero SIN el prefijo redundante (p.ej. FBNeo manda
				// "[Dipswitch] Difficulty" en desc y "Difficulty" en desc_categorized).
				// Como las mostramos dentro de un submenu de categoria, preferimos la
				// version categorizada; fallback a us por key y, si no, al desc normal.
				if (defs[i].category_key) {
					const char* catDescOpt = defs[i].desc_categorized;
					if ((!catDescOpt || !*catDescOpt) && usV2 && usV2->definitions) {
						for (int k = 0; usV2->definitions[k].key != nullptr; ++k) {
							if (key == usV2->definitions[k].key) {
								catDescOpt = usV2->definitions[k].desc_categorized;
								break;
							}
						}
					}
					if (catDescOpt && *catDescOpt)
						srcDesc = catDescOpt;
				}

				const std::string desc = Constant::ansiToUtf8(srcDesc ? srcDesc : "");

				std::vector<std::string> values, labels;
				for (int j = 0;
					 j < RETRO_NUM_CORE_OPTION_VALUES_MAX && defs[i].values[j].value != nullptr;
					 ++j)
				{
					values.push_back(defs[i].values[j].value);
					const char* lbl = defs[i].values[j].label;
					labels.push_back(lbl && *lbl ? Constant::ansiToUtf8(lbl) : defs[i].values[j].value);
				}

				int defaultIdx = 0;
				if (defs[i].default_value) {
					const std::string defVal = defs[i].default_value;
					for (int j = 0; j < static_cast<int>(values.size()); ++j) {
						if (values[j] == defVal) { defaultIdx = j; break; }
					}
				}

				const std::string catKey = defs[i].category_key ? defs[i].category_key : "";

				if (defs[i].category_key != nullptr) {
					auto it = std::find(categoriesVec.begin(), categoriesVec.end(), defs[i].category_key);
					if (it == categoriesVec.end())
						applyEntry(gameMenu->getCfgLoader()->startupLibretroParams, key, desc, values, defaultIdx, labels, catKey);
					else
						applyEntry(gameMenu->getCfgLoader()->gameSpecificLibretroParams, key, desc, values, defaultIdx, labels, catKey);
				} else {
					applyEntry(gameMenu->getCfgLoader()->startupLibretroParams, key, desc, values, defaultIdx, labels, catKey);
				}
			}

			gameMenu->configMenus->poblarCoreOptions(gameMenu->getCfgLoader());
			gameMenu->configMenus->volverMenuInicial();
			return true;
		}

		case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE: {
			// Solo devolvemos true si el usuario ha tocado algo en el menu
			// de la Xbox 360 recientemente.
			bool *updated = (bool*)data;
			*updated = gameMenu->configMenus->options_changed_flag;
			if (*updated){
				LOG_DEBUG("Core options changed");
				/* Tras procesar el cambio, el core puede haber alterado su
				 * temporizado (fps/sample_rate) sin emitir SET_SYSTEM_AV_INFO.
				 * Reconsultamos av_info una vez despues de este retro_run. */
				g_recheck_avinfo_pending = true;
			}
			// IMPORTANTE: Una vez que el core sabe que hubo un cambio,
			// reseteamos el flag para que en el siguiente frame no vuelva a procesar todo.
			gameMenu->configMenus->options_changed_flag = false;
			return true;
		}

		case RETRO_ENVIRONMENT_SET_CONTROLLER_INFO: {
            const struct retro_controller_info *info = (const struct retro_controller_info *)data;
            // Aqui el Core te esta diciendo que dispositivos soporta.
            for (unsigned i = 0; info[i].types && i < MAX_PLAYERS; ++i) {
				t_controller_port *port = &gameMenu->joystick->g_ports[i];
				port->available_types.clear();
				for (unsigned j = 0; j < info[i].num_types; j++) {
					unsigned id = info[i].types[j].id;
					const char* desc = info[i].types[j].desc;
					if (desc == NULL) {
						LOG_DEBUG("Puerto %d: Se recibio un descriptor NULL para el ID %u. Saltando...", i, id);
						continue; 
					}
					LOG_DEBUG("Puerto %d soporta: %s (ID: %u)", i, desc, id);
					port->available_types.push_back(std::make_pair(id, desc));
				}
				gameMenu->joystick->getCkeckedJoyTypeIndex(i);
			}
			gameMenu->configMenus->poblarJoystickTypes(gameMenu->joystick);
            return true;
        }
		
		case RETRO_ENVIRONMENT_SET_AUDIO_BUFFER_STATUS_CALLBACK: {
			const struct retro_audio_buffer_status_callback *cb = 
				(const struct retro_audio_buffer_status_callback*)data;

			/* NULL = el core deja de usar el estado del buffer (frameskip por
			 * audio desactivado): hay que olvidar el callback, no conservarlo. */
			gameMenu->sync->setAudioStatusCallback(cb ? cb->callback : NULL);
			return true;
		}
		case RETRO_ENVIRONMENT_SET_MINIMUM_AUDIO_LATENCY: {
			const unsigned *latency_ms = (const unsigned*)data;
			if (latency_ms) {
				unsigned requested_latency = *latency_ms;
				LOG_DEBUG("El core solicita una latencia minima de audio de: %u ms", requested_latency);
				// Aqui deberias ajustar el tamaño de tu buffer de salida de audio (ej. SDL, XAudio2, etc.)
				// para que sea al menos de ese tamaño.
				//audio_system->set_minimum_latency(requested_latency);
			}
			return true;
		}
		case RETRO_ENVIRONMENT_SET_MEMORY_MAPS: {
			/* El core envia su mapa de memoria completo.  Copiamos los
			 * descriptores para poder acceder a regiones como HRAM en
			 * Game Boy que no estan disponibles via retro_get_memory_data. */
			const struct retro_memory_map *map = (const struct retro_memory_map*)data;
			if (map && map->descriptors) {
				g_num_mem_descriptors = map->num_descriptors;
				if (g_num_mem_descriptors > MAX_LIBRETRO_MEM_DESCRIPTORS)
					g_num_mem_descriptors = MAX_LIBRETRO_MEM_DESCRIPTORS;
				memcpy(g_mem_descriptors, map->descriptors,
				       g_num_mem_descriptors * sizeof(struct retro_memory_descriptor));
				LOG_DEBUG("SET_MEMORY_MAPS: captured %u descriptors from core", g_num_mem_descriptors);
				for (unsigned i = 0; i < g_num_mem_descriptors; i++) {
					LOG_DEBUG("  desc[%u]: ptr=%p start=0x%05X len=0x%X select=0x%X offset=0x%X flags=0x%X",
					          i, g_mem_descriptors[i].ptr,
					          (unsigned)g_mem_descriptors[i].start,
					          (unsigned)g_mem_descriptors[i].len,
					          (unsigned)g_mem_descriptors[i].select,
					          (unsigned)g_mem_descriptors[i].offset,
					          (unsigned)g_mem_descriptors[i].flags);
				}
			}
			return true;
		}
		case RETRO_ENVIRONMENT_SHUTDOWN : {
			if (g_liangjhHasLaunchContext)
				coreShutdownRequested = true;
			else
				gameMenu->setEmuStatus(EMU_MENU);
			return true;
		}
		
		case RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME : {
			if (data){
				bool supported = *(const bool *) data;
				g_currentCoreSupportsNoGame = supported;
				LOG_DEBUG("Core anuncia SET_SUPPORT_NO_GAME = %d\n", supported ? 1 : 0);
				gameMenu->configMenus->poblarMenuDiscos(g_currentCoreSupportsNoGame ? BOOT_NO_DISK : BOOT_WITH_DISK);
			}
			return true;
		}

		case RETRO_ENVIRONMENT_SET_KEYBOARD_CALLBACK: {
			// El Core te esta dando SU funcion callback. Tu solo la recibes.
			const struct retro_keyboard_callback *cb = (const struct retro_keyboard_callback *)data;
    
			if (cb) {
				core_key_callback = cb->callback;
				LOG_INFO("El Core ha registrado exitosamente su callback de teclado.");
				return true;
			}
			return false;
		}

		//Ignoramos este evento
		case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_DISPLAY: 
			return false;

		case RETRO_ENVIRONMENT_GET_INPUT_MAX_USERS:
		{
			 unsigned *core_max_users_ptr = (unsigned*)data;
			 if (core_max_users_ptr)
			 {
				*core_max_users_ptr = MAX_PLAYERS;
				return true; 
			 }
			 return false;
		}

		/* ===================================================================
		 * 30002 / 30003 - Cores que renderizan con Direct3D (Xenon64)
		 * ===================================================================
		 *
		 * Todos los demas cores entregan un buffer de CPU y hw_refresh lo
		 * copia a la textura del juego.  Un core que ya renderiza con D3D no
		 * puede hacer eso en Xbox 360: no existen StretchRect ni
		 * GetRenderTargetData, la unica copia es Resolve() -que escribe
		 * SIEMPRE tileado- y leer memoria de GPU por CPU va a 20 MB/s, o sea
		 * unos 61 ms por frame de 640x480x4.
		 *
		 * Asi que en vez de copiar pixeles se intercambian dos punteros:
		 *
		 *   30002  el core nos pide NUESTRO device.  En Xbox 360 solo puede
		 *          haber un IDirect3DDevice9 por proceso, asi que no es una
		 *          optimizacion: es la unica forma de que el core dibuje.
		 *   30003  el core nos da SU textura, y la ligamos en s0 en vez de la
		 *          nuestra.  Todo lo de aguas abajo -aspecto, shaders,
		 *          escalado entero, rotacion, overlay del menu- no se entera.
		 *
		 * El core avisa de cada frame llamando a video_refresh con el
		 * centinela RETRO_HW_FRAME_BUFFER_VALID.  Ver hw_refresh.
		 * ================================================================= */
		case 30002: { // RETRO_ENVIRONMENT_SALVIA_GET_D3D_DEVICE
			#if defined(SALVIA_GPU_VIDEO) && (defined(_XBOX) || defined(WIN))
			/* Por el accesor de la API publica de libSDLx360, y no por el
			 * `extern LPDIRECT3DDEVICE9 D3D_Device` de SDL_xboxvideo.h: esa
			 * cabecera es INTERNA del driver de video y el frontend no la
			 * incluye.
			 * [xbox64, 2026-10-26] En Windows, el mismo nombre en
			 * src/video/win_d3d9.cpp: el device de la capa D3D9 del frontend. */
			void *dev = SDL_XBOX_GetD3DDevice();
			if (!data || !dev) return false;
			*(void **)data = dev;
			LOG_DEBUG("Core D3D: entregado el device %p", dev);
			return true;
			#else
			return false;
			#endif
		}

		case 30003: { // RETRO_ENVIRONMENT_SALVIA_SET_D3D_TEXTURE
			#if defined(SALVIA_GPU_VIDEO) && (defined(_XBOX) || defined(WIN))
			/* Tiene que coincidir EXACTAMENTE con la del core
			 * (libretro/Xenon64/360/Xdk/xenon64/libretro_core.cpp). */
			struct salvia_d3d_texture {
				void     *texture;
				unsigned  width;
				unsigned  height;
			};
			const salvia_d3d_texture *t = (const salvia_d3d_texture *)data;

			if (!t) return false;

			/* texture = NULL significa "retirala": el core la va a liberar y
			 * volvemos al camino normal.  Lo manda retro_unload_game ANTES de
			 * soltar la superficie, porque si no el quad se quedaria
			 * muestreando memoria muerta en el menu. */
			if (!t->texture || !t->width || !t->height) {
				SDL_XBOX_SetExternalGameTexture(NULL, 0, 0);
				/* Se invalida el tamano cacheado para que el siguiente frame
				 * por el camino normal vuelva a crear la textura del juego
				 * (la rama de cambio de geometria de hw_refresh). */
				cfgLoader->current_video_settings.sw  = 0;
				cfgLoader->current_video_settings.sh  = 0;
				cfgLoader->current_video_settings.bpp = 0;
				LOG_DEBUG("Core D3D: textura externa retirada");
				return true;
			}

			if (!SDL_XBOX_SetExternalGameTexture(t->texture, (int)t->width, (int)t->height))
				return false;

			/* Para que el resto del frontend sepa el tamano del juego.  bpp a
			 * 32: la textura del core es A8R8G8B8. */
			cfgLoader->current_video_settings.sw  = t->width;
			cfgLoader->current_video_settings.sh  = t->height;
			cfgLoader->current_video_settings.bpp = 32;

			LOG_DEBUG("Core D3D: textura externa %ux%u (%p)",
				t->width, t->height, t->texture);
			return true;
			#else
			return false;
			#endif
		}

		default: {
			if (cmd < 65572){
				LOG_DEBUG("Comando no tratado: %s", Constant::TipoToStr(cmd).c_str());
			}
			// Para comandos desconocidos como 52 o 65587
			return false;
		}
		    
    }
    return false; // Por defecto devolver false para comandos desconocidos
}

static inline void take_screenshot(void* final_src, unsigned width, unsigned height, std::size_t pitch, int bpp = 16){
	if (gameMenu->statesSram.saveContext.action_postponed.screenshot) {
        delete[] gameMenu->statesSram.saveContext.action_postponed.screenshot;
        gameMenu->statesSram.saveContext.action_postponed.screenshot = NULL;
    }

	const std::size_t bytes_per_pixel = (bpp == 32) ? 4 : 2;
	const std::size_t total_bytes = (std::size_t)width * height * bytes_per_pixel;
    gameMenu->statesSram.saveContext.action_postponed.screenshot = new uint8_t[total_bytes];
    gameMenu->statesSram.saveContext.action_postponed.width = width;
    gameMenu->statesSram.saveContext.action_postponed.height = height;
	gameMenu->statesSram.saveContext.action_postponed.bpp = bpp;

    uint8_t* src_ptr = (uint8_t*)final_src;
    uint8_t* dst_ptr = gameMenu->statesSram.saveContext.action_postponed.screenshot;
    std::size_t row_size = width * bytes_per_pixel;
    for (unsigned y = 0; y < height; y++) {
        memcpy(dst_ptr, src_ptr, row_size);
        src_ptr += pitch;
        dst_ptr += row_size;
    }

    gameMenu->statesSram.saveContext.action_postponed.cycles = 0;
}

// Rota un framebuffer RGB565 (16 bpp) hacia un buffer denso.
// `rotation` sigue la convencion libretro: 1=90 CCW, 2=180, 3=270 CCW.
// Las dimensiones de salida son (sh x sw) para 90/270 y (sw x sh) para 180.
// `src_pitch_bytes` es el pitch del origen en BYTES; el destino siempre queda
// denso (pitch = dst_w * 2 bytes).
static inline void rotate_buffer_16bpp(const uint16_t* src, unsigned sw, unsigned sh,
                                       std::size_t src_pitch_bytes,
                                       uint16_t* dst, unsigned rotation) {
	const std::size_t spx = src_pitch_bytes >> 1; // pitch en pixeles

	switch (rotation) {
		case 1: { // 90 CCW: dst es sh (ancho) x sw (alto)
			const unsigned dst_w = sh;
			const unsigned dst_h = sw;
			for (unsigned dy = 0; dy < dst_h; ++dy) {
				uint16_t* drow = dst + dy * dst_w;
				const unsigned sx_col = sw - 1 - dy;
				for (unsigned dx = 0; dx < dst_w; ++dx) {
					drow[dx] = src[dx * spx + sx_col];
				}
			}
			break;
		}
		case 2: { // 180
			for (unsigned dy = 0; dy < sh; ++dy) {
				const uint16_t* srow = src + (sh - 1 - dy) * spx;
				uint16_t* drow = dst + dy * sw;
				for (unsigned dx = 0; dx < sw; ++dx) {
					drow[dx] = srow[sw - 1 - dx];
				}
			}
			break;
		}
		case 3: { // 270 CCW (90 CW): dst es sh (ancho) x sw (alto)
			const unsigned dst_w = sh;
			const unsigned dst_h = sw;
			for (unsigned dy = 0; dy < dst_h; ++dy) {
				uint16_t* drow = dst + dy * dst_w;
				for (unsigned dx = 0; dx < dst_w; ++dx) {
					drow[dx] = src[(sh - 1 - dx) * spx + dy];
				}
			}
			break;
		}
		default:
			break;
	}
}

#ifndef SALVIA_GPU_VIDEO
static inline void sw_refresh(const void *data, unsigned width, unsigned height, std::size_t pitch) {
    if (!data || width == 0 || height == 0 || *gameMenu->current_scaler_mode == NO_VIDEO) 
		return;	

    void* final_src = (void*)data;

	//Hacemos la comprobacion del pitch >= width * 4, por si hemos solicitado el RETRO_PIXEL_FORMAT_RGB565
	//pero el core no lo acepta
	if (video_bpp == 16 && fmt != RETRO_PIXEL_FORMAT_RGB565){
		// 2. Gestionar buffer de conversion de forma eficiente
		std::size_t needed = width * height * sizeof(uint16_t);
		if (!conversion_buffer || buffer_size < needed) {
			uint16_t* temp = (uint16_t*)realloc(conversion_buffer, needed);
			if (!temp) return;
			conversion_buffer = temp;
			buffer_size = needed;
		}

		switch (fmt){
			case RETRO_PIXEL_FORMAT_XRGB8888: { 
				convertARGB8888ToRGB565_Fast((uint32_t*)data, width, height, pitch, conversion_buffer, width * 2);
				break;
			}
			case RETRO_PIXEL_FORMAT_0RGB1555: {
				convert0RGB1555ToRGB565_Fast2((uint16_t*)data, width, height, pitch, conversion_buffer);
				break;
			}
		}
		pitch = width * 2;
		final_src = (void*)conversion_buffer;
	}

	// Rotacion solicitada por el core (juegos verticales tipo agallet, Cave, etc.).
	// Hecha aqui, tras la conversion a RGB565, para que el escalador reciba ya el
	// framebuffer en la orientacion final y trabaje con dimensiones swapped si toca.
	unsigned r_width = width;
	unsigned r_height = height;
	if (g_screen_rotation != 0) {
		const unsigned rw = (g_screen_rotation == 2) ? width : height;
		const unsigned rh = (g_screen_rotation == 2) ? height : width;
		const std::size_t needed = (std::size_t)rw * rh * sizeof(uint16_t);
		if (!rotation_buffer || rotation_buffer_size < needed) {
			uint16_t* tmp = (uint16_t*)realloc(rotation_buffer, needed);
			if (!tmp) return;
			rotation_buffer = tmp;
			rotation_buffer_size = needed;
		}
		rotate_buffer_16bpp((const uint16_t*)final_src, width, height, pitch,
		                    rotation_buffer, g_screen_rotation);
		final_src = (void*)rotation_buffer;
		r_width = rw;
		r_height = rh;
		pitch = rw * sizeof(uint16_t); // destino denso
	}

	if (action_postponed.cycles == 1 && action_postponed.action == SAVE_STATE){
		take_screenshot(final_src, r_width, r_height, pitch);
	}

    SDL_Surface* screen = gameMenu->gameScreen;

	t_scale_props scaleProps;
	scaleProps.src = (uint16_t*)final_src;
	scaleProps.dst = (uint16_t*)screen->pixels;
	scaleProps.sw = (int)r_width;
	scaleProps.sh = (int)r_height;
	scaleProps.spitch = pitch;
	scaleProps.dw = screen->w;
	scaleProps.dh = screen->h;
	scaleProps.dpitch = screen->pitch;
	scaleProps.scale = gameMenu->current_scaler_scale;
	scaleProps.ratio = aspectRatioValues[*gameMenu->current_ratio];
	scaleProps.integer_scale = *gameMenu->current_integer_scale;

	// 4. Pasar el buffer correcto (ya sea el original de 16 o el convertido)
#ifdef _XBOX
	if (video_bpp == 32){
		scale_software_32bit_xbox(scaleProps, (uint32_t*)final_src, (uint32_t*)screen->pixels);
		return;
	}
#endif

	//Escalamos la imagen con el escalador que hay almacenado en el puntero a funcion
	gameMenu->current_scaler(scaleProps);
}
#endif

/**
*
*/
static inline void hw_refresh(const void *data, unsigned width, 
                                unsigned height, std::size_t pitch) {
    if (!data) return;

    #if defined(SALVIA_GPU_VIDEO) && (defined(_XBOX) || defined(WIN))
    /* >>> CORE QUE RENDERIZA CON DIRECT3D (Xenon64, xbox64; en Windows,
     * xbox64).  Ver los environments 30002/30003 en retro_environment.
     *
     * OJO CON EL CENTINELA: RETRO_HW_FRAME_BUFFER_VALID es (void*)-1, NO
     * NULL, asi que el `if (!data)` de arriba NO lo filtra.  Sin esta rama el
     * memcpy de abajo leeria de 0xFFFFFFFF.
     *
     * Aqui no hay nada que copiar: la imagen ya esta en la textura que el core
     * nos dio por el 30003 y que el quad liga en s0.  Lo unico que queda es lo
     * que hay que hacer en CADA frame de todas formas: aplicar las opciones de
     * pantalla y la rotacion. */
    if (data == RETRO_HW_FRAME_BUFFER_VALID) {
        gameMenu->checkDisplayOptions();

        static unsigned last_hw_rotation_ext = (unsigned)-100;
        if (last_hw_rotation_ext != g_screen_rotation) {
            SDL_XBOX_SetRotation((int)g_screen_rotation);
            last_hw_rotation_ext = g_screen_rotation;
        }

        /* EL SAVESTATE TIENE QUE PASAR POR AQUI.
         *
         * `take_screenshot()` no es solo la captura: es tambien quien pone
         * `action_postponed.cycles = 0`, y ESE cero es lo que dispara
         * `saveState()` en el bucle principal.  Con el `return` de abajo no
         * se llamaba nunca, asi que `cycles` se quedaba clavado en 1 y el
         * guardado no ocurria JAMAS en los cores que renderizan con D3D.
         *
         * La imagen no la tenemos en CPU -- la pinta el core en su textura --
         * asi que hay que pedirsela al driver, que es quien tiene el device y
         * sabe destilarla.  Cuesta unos 60 ms, y eso seria inasumible por
         * frame pero es UNA VEZ, junto a un savestate de 8,7 MB que ademas se
         * comprime con zlib.
         *
         * Si la captura falla se sigue igualmente, sin miniatura: la cadena
         * lo tolera entera -- `saveState()` solo copia la imagen si el
         * puntero no es NULL, y el hilo de guardado comprueba lo mismo antes
         * de escribir el PNG. */
        if (gameMenu->statesSram.saveContext.action_postponed.cycles == 1 && gameMenu->statesSram.saveContext.action_postponed.action == SAVE_STATE) {
            if (gameMenu->statesSram.saveContext.action_postponed.screenshot) {
                delete[] gameMenu->statesSram.saveContext.action_postponed.screenshot;
                gameMenu->statesSram.saveContext.action_postponed.screenshot = NULL;
            }

            gameMenu->statesSram.saveContext.action_postponed.width  = 0;
            gameMenu->statesSram.saveContext.action_postponed.height = 0;
            gameMenu->statesSram.saveContext.action_postponed.bpp    = 32;   /* la textura del core es A8R8G8B8 */

            if (width > 0 && height > 0) {
                const std::size_t total = (std::size_t)width * height * 4;
                uint8_t *shot = new uint8_t[total];

                if (SDL_XBOX_CaptureGameTexture(shot, (int)width, (int)height)) {
                    gameMenu->statesSram.saveContext.action_postponed.screenshot = shot;
                    gameMenu->statesSram.saveContext.action_postponed.width = width;
                    gameMenu->statesSram.saveContext.action_postponed.height = height;
                } else {
                    delete[] shot;
                }
            }

            gameMenu->statesSram.saveContext.action_postponed.cycles = 0;
        }
        return;
    }
    #endif

    const int bpp = (fmt == RETRO_PIXEL_FORMAT_XRGB8888) ? 32 : 16;
    const unsigned row_bytes = width * (bpp / 8);
    SDL_Surface*& screen = gameMenu->gameScreen;
	t_scale_props &current_video_settings = cfgLoader->current_video_settings;

	#ifdef SALVIA_GPU_VIDEO
    if (width  != current_video_settings.sw || height != current_video_settings.sh || bpp != current_video_settings.bpp){
        #ifdef _XBOX
        // El driver SDL de Xbox crea la textura al tamano del core.
		screen = XBOX_ResizeGameTexture(width, height, bpp);
//		screen = SDL_SetVideoMode(width, height, bpp, SDL_DOUBLEBUF);
        #else
        // Windows: recrea la textura D3D9 y su surface al tamano del core
        // SIN tocar la ventana ni el backbuffer.
        screen = WinD3D9_SetGameMode(width, height, bpp);
        #endif
        if (!screen || !screen->pixels || screen->pitch < row_bytes) {
            LOG_ERROR("Game texture creation failed %ux%u bpp=%d", width, height, bpp);
            videoFailure = true;
            return;
        }
        current_video_settings.sw  = width;
        current_video_settings.sh  = height;
        current_video_settings.bpp = bpp;
		SDL_FillRect(screen, NULL, Constant::colors[clBackground].color);
    }
	#endif

	gameMenu->checkDisplayOptions();

	#ifdef SALVIA_GPU_VIDEO
	// Rotacion HW: gratis en GPU (solo remap de UVs del quad).  No usamos
	// rotation_buffer en la rama GPU; la textura va a VRAM tal cual y
	// los shaders (HQx/CRT/etc.) siguen trabajando con la orientacion nativa.
	{
		static unsigned last_hw_rotation = -100;
		if (last_hw_rotation != g_screen_rotation){
			SDL_XBOX_SetRotation((int)g_screen_rotation);
			last_hw_rotation = g_screen_rotation;
		}
	}
	#endif

    // ── Determinar el puntero fuente definitivo ──────────────────────────────
    const void* final_src = data;
    std::size_t final_pitch = pitch;

    if (fmt == RETRO_PIXEL_FORMAT_0RGB1555){
        // El surface SDL de 16 bpp espera RGB565: hay que convertir
        std::size_t needed = (std::size_t)width * height * sizeof(uint16_t);

        if (!conversion_buffer || buffer_size < needed){
            uint16_t* tmp = (uint16_t*)realloc(conversion_buffer, needed);
            if (!tmp) return;          // sin memoria, abortar
            conversion_buffer = tmp;
            buffer_size       = needed;
        }

        convert_0RGB1555_to_RGB565((const uint16_t*)data,conversion_buffer,width, height,pitch);

        final_src   = conversion_buffer;
        final_pitch = width * sizeof(uint16_t); // pitch denso, sin padding
    }

    // ── Screenshot (usa la fuente ya convertida) ─────────────────────────────
    if (gameMenu->statesSram.saveContext.action_postponed.cycles == 1 && gameMenu->statesSram.saveContext.action_postponed.action  == SAVE_STATE){
        take_screenshot((void *)final_src, width, height, final_pitch, bpp);
    }

    // ── Copiar al surface SDL ─────────────────────────────────────────────────
    #ifdef _XBOX
    /* La textura del juego se bloquea justo antes de escribir en ella: espera,
     * como mucho, a que la GPU haya dibujado el frame anterior.  Ver
     * SDL_XBOX_SetDeferredLock en runGameLoop. */
    SDL_XBOX_SyncGameTexture();
    #endif
    if (!screen || !screen->pixels || screen->pitch < row_bytes || final_pitch < row_bytes ||
        SDL_LockSurface(screen) != 0) {
        LOG_ERROR("Game texture lock failed %ux%u pitch=%u", width, height, (unsigned)final_pitch);
        videoFailure = true;
        return;
    }
    uint8_t*       dst     = (uint8_t*)screen->pixels;
    const uint8_t* src     = (const uint8_t*)final_src;

    if (final_pitch == (std::size_t)screen->pitch && final_pitch == row_bytes){
        memcpy(dst, src, row_bytes * height);       // copia directa
    } else {
        for (unsigned y = 0; y < height; ++y)       // fila por fila
        {
            memcpy(dst, src, row_bytes);
            dst += screen->pitch;
            src += final_pitch;
        }
    }
    SDL_UnlockSurface(screen);
}

static void retro_video_refresh(const void *data, unsigned width,
                                unsigned height, std::size_t pitch) {
	/* data == NULL: el core no ha dibujado nada nuevo (frameskip).  Sync no lo
	 * presenta (ver Sync::shouldPresent). */
	if (videoFailure) return;
	if (nesRunner && !nesFirstPicture) observeNesFrame(data, width, height, pitch);
	gameMenu->sync->onVideoRefresh(data == NULL);
	#ifdef SALVIA_GPU_VIDEO
		// Xbox y Windows: la GPU escala la textura nativa y aplica el shader.
		hw_refresh(data, width, height, pitch);
	#else
		// Solo plataformas sin ruta GPU: escalado por software.
		sw_refresh(data, width, height, pitch);
	#endif
}

// Despacha un evento SDL_KEYDOWN/KEYUP al core libretro que haya
// registrado un callback de teclado. Se llama desde joystick.cpp en el
// loop de eventos SDL. core_key_callback puede ser NULL si el core no
// usa esta API (p.ej. cores que solo leen retro_input_state).
extern "C" void salvia_dispatch_keyboard_event(bool down, unsigned retro_keycode,
                                               uint32_t character, uint16_t modifiers) {
    if (core_key_callback) {
        core_key_callback(down, retro_keycode, character, modifiers);
    }
}

static bool keyboardPadBtn(t_joy_state* inputs, unsigned joypadId);

/* 前端通用连发状态机：边沿同步 + 50% 占空比，首帧必触发且避免 30fps 游戏漏采。 */
static bool g_rfHeld[MAX_PLAYERS][16];
static unsigned char g_rfPhase[MAX_PLAYERS][16];

// Se llama antes de pedir el estado de los inputs
void retro_input_poll(void) {
    update_input();
    t_joy_state *in = &gameMenu->joystick->inputs;
    static const unsigned char RF_HALF_FRAMES[3] = { 4, 3, 2 }; /* 慢/中/快: ~7.5 / 10 / 15 Hz */
    int r = ((unsigned)in->rapidFireRateIdx < 3) ? in->rapidFireRateIdx : 1;
    const unsigned char half = RF_HALF_FRAMES[r];
    const unsigned char period = (unsigned char)(half * 2);
    in->turboPhaseOn = ((SDL_GetTicks() / 44u) & 1u) == 0;
    for (int p = 0; p < MAX_PLAYERS; ++p) {
        for (int b = 0; b < 16; ++b) {
            if (!in->rapidFire[p][b]) {
                g_rfHeld[p][b] = false;
                g_rfPhase[p][b] = 0;
                continue;
            }
            const bool pressed = in->getCoreAny(p, b) || (p == 0 && keyboardPadBtn(in, b));
            if (pressed) {
                if (!g_rfHeld[p][b]) {
                    g_rfHeld[p][b] = true;
                    g_rfPhase[p][b] = 0;
                } else {
                    g_rfPhase[p][b] = (unsigned char)((g_rfPhase[p][b] + 1) % period);
                }
            } else {
                g_rfHeld[p][b] = false;
                g_rfPhase[p][b] = 0;
            }
        }
    }

    /* 街机核心快捷投币：未按住 Select(Back) 修饰键时短按右摇杆 R3，或键盘按 5 键。 */
    if (liangjhIsArcadeCore()) {
        static bool s_coinR3Held = false;
        static bool s_coinKey5Held = false;
        const int modBtn = in->mapperHotkeys.getSdlBtn(0, HK_MODIFIER);
        const bool modDown = (modBtn >= 0) && in->getSdlBtn(0, modBtn);
        const int r3Btn = sdlBtnOf(JOY_BUTTON_R3);
        const bool r3Down = !modDown && (r3Btn >= 0) && in->getSdlBtn(0, r3Btn);
        const bool key5Down = in->keyboard_state[RETROK_5].keyjoydown;
        if ((r3Down && !s_coinR3Held) || (key5Down && !s_coinKey5Held)) {
            liangjhTriggerCoinPulse(gameMenu, 12);
        }
        s_coinR3Held = r3Down;
        s_coinKey5Held = key5Down;
    }
}

/*
 * 键盘 → 玩家 1 手柄默认绑定（RetroArch 惯例键位）。
 * Salvia 基线的游戏输入只读 SDL_Joystick，PC 端没有手柄的用户无法操作游戏；
 * 此表让键盘与物理手柄状态 OR 合并（retro_input_state 的 JOYPAD 分支）。
 * 仅 port 0 生效；Xbox 端无键盘事件，恒为 false，无副作用。
 * 屏幕键盘启用时跳过（isOnscreenKeybEnabled 分支已隔离整段 JOYPAD 逻辑）。
 */
static bool keyboardPadBtn(t_joy_state* inputs, unsigned joypadId)
{
    /* 方向键与 WASD 并行支持（前端海报墙同款键位习惯，长辈上手零迁移）；
     * 原 Y/X 按钮的 A/S 键位让位给 WASD 方向，改绑 C/V。 */
    switch (joypadId)
    {
    case RETRO_DEVICE_ID_JOYPAD_B:      return inputs->keyboard_state[RETROK_z].keyjoydown;
    case RETRO_DEVICE_ID_JOYPAD_A:      return inputs->keyboard_state[RETROK_x].keyjoydown;
    case RETRO_DEVICE_ID_JOYPAD_Y:      return inputs->keyboard_state[RETROK_c].keyjoydown;
    case RETRO_DEVICE_ID_JOYPAD_X:      return inputs->keyboard_state[RETROK_v].keyjoydown;
    case RETRO_DEVICE_ID_JOYPAD_SELECT: return inputs->keyboard_state[RETROK_LSHIFT].keyjoydown ||
                                               inputs->keyboard_state[RETROK_RSHIFT].keyjoydown;
    case RETRO_DEVICE_ID_JOYPAD_START:  return inputs->keyboard_state[RETROK_RETURN].keyjoydown;
    case RETRO_DEVICE_ID_JOYPAD_UP:     return inputs->keyboard_state[RETROK_UP].keyjoydown ||
                                               inputs->keyboard_state[RETROK_w].keyjoydown;
    case RETRO_DEVICE_ID_JOYPAD_DOWN:   return inputs->keyboard_state[RETROK_DOWN].keyjoydown ||
                                               inputs->keyboard_state[RETROK_s].keyjoydown;
    case RETRO_DEVICE_ID_JOYPAD_LEFT:   return inputs->keyboard_state[RETROK_LEFT].keyjoydown ||
                                               inputs->keyboard_state[RETROK_a].keyjoydown;
    case RETRO_DEVICE_ID_JOYPAD_RIGHT:  return inputs->keyboard_state[RETROK_RIGHT].keyjoydown ||
                                               inputs->keyboard_state[RETROK_d].keyjoydown;
    case RETRO_DEVICE_ID_JOYPAD_L:      return inputs->keyboard_state[RETROK_q].keyjoydown;
    case RETRO_DEVICE_ID_JOYPAD_R:      return inputs->keyboard_state[RETROK_e].keyjoydown;
    case RETRO_DEVICE_ID_JOYPAD_L2:     return inputs->keyboard_state[RETROK_1].keyjoydown;
    case RETRO_DEVICE_ID_JOYPAD_R2:     return inputs->keyboard_state[RETROK_2].keyjoydown;
    case RETRO_DEVICE_ID_JOYPAD_L3:     return inputs->keyboard_state[RETROK_3].keyjoydown;
    case RETRO_DEVICE_ID_JOYPAD_R3:     return inputs->keyboard_state[RETROK_4].keyjoydown;
    default:                            return false;
    }
}

int16_t retro_input_state(unsigned port, unsigned device, unsigned index, unsigned id) {
	if (port >= MAX_PLAYERS) 
        return 0;
	
	t_joy_state *inputs = &gameMenu->joystick->inputs;

	if (device == RETRO_DEVICE_JOYPAD && !gameMenu->isOnscreenKeybEnabled()) {
		/* Habilitador de hotkeys. Solo cuenta en el puerto 0, que es el unico que
		 * dispara hotkeys (Hotkeys::procesarHotkeys); el resto de puertos van tal
		 * cual. Mientras esta pulsado, el resto del mando no llega al core. El
		 * propio habilitador llega como lo calcula Joystick::pollKeys
		 * (hotkeyEnablerToCore). */
		const int sdlModifier = (port == 0) ? inputs->mapperHotkeys.getSdlBtn(port, HK_MODIFIER) : -1;
		const bool modHeld = sdlModifier >= 0 && inputs->getSdlBtn(port, sdlModifier);
		const bool modAlCore = gameMenu->joystick->hotkeyEnablerToCore[port];

		// 1. Gestion del Latch de Start
		#ifdef _XBOX
		// 1. Cachear el valor para evitar multiples accesos al array
		const int holdFrames = gameMenu->joystick->startHoldFrames[port];
		if (holdFrames > 0) {
			// 2. Obtener el indice del boton una sola vez
			int sdlBtn = inputs->mapperCore.getSdlBtn(port, RETRO_DEVICE_ID_JOYPAD_START);
			// 3. Validacion de rango rapida
			if ((unsigned int)sdlBtn < MAX_SDL_BUTTONS) {
				// Forzamos el estado true mientras haya frames de retencion
				inputs->btn_state[port][sdlBtn] = true;
			}
		}
		#endif

		// 2. Respuesta al Core
		if (id == RETRO_DEVICE_ID_JOYPAD_MASK) {
			int16_t mask = 0;
			for (int i = 0; i < maxJoyTargets; i++) {
				if (sdlModifier >= 0 && inputs->mapperCore.getSdlBtn(port, i) == sdlModifier) {
					if (modAlCore) mask |= (int16_t)(1 << i);
				} else if (!modHeld && (inputs->getCoreAny(port, i) ||
			          (port == 0 && keyboardPadBtn(inputs, i)))) {
					// Disparo rapido: suprime el bit durante medio ciclo (edge-synced)
					static const unsigned char RF_HALF_F[3] = { 4, 3, 2 };
					const unsigned char rfHalf = RF_HALF_F[((unsigned)inputs->rapidFireRateIdx < 3) ? inputs->rapidFireRateIdx : 1];
					if (inputs->rapidFire[port][i] && i < 16 && g_rfPhase[port][i] >= rfHalf) continue;
					mask |= (int16_t)(1 << i);
				}
			}
			if (port == 0 && g_liangjhCoinPulseFrames > 0)
				mask |= (int16_t)(1 << RETRO_DEVICE_ID_JOYPAD_SELECT);
			if (liangjhIsArcadeCore())
				mask &= (int16_t)~(1 << RETRO_DEVICE_ID_JOYPAD_R3);
			return mask;
		} else {
			if (id < maxJoyTargets) {
				if (port == 0 && id == RETRO_DEVICE_ID_JOYPAD_SELECT && g_liangjhCoinPulseFrames > 0)
					return 1;
				if (liangjhIsArcadeCore() && id == RETRO_DEVICE_ID_JOYPAD_R3)
					return 0;
				if (sdlModifier >= 0 && inputs->mapperCore.getSdlBtn(port, id) == sdlModifier)
					return modAlCore ? 1 : 0;
				/* 手柄或键盘（玩家 1）任一按下即视为按下；手柄 hotkey 修饰键
				 * （SELECT）按下时整体屏蔽，键盘不参与该机制。 */
				const bool padPressed = inputs->getCoreAny(port, id) ||
				                        (port == 0 && keyboardPadBtn(inputs, id));
				if (modHeld || !padPressed) return 0;
				// Disparo rapido: suprime la pulsacion durante medio ciclo (edge-synced)
				static const unsigned char RF_HALF_F[3] = { 4, 3, 2 };
				const unsigned char rfHalf = RF_HALF_F[((unsigned)inputs->rapidFireRateIdx < 3) ? inputs->rapidFireRateIdx : 1];
				if (inputs->rapidFire[port][id] && id < 16 && g_rfPhase[port][id] >= rfHalf) return 0;
				return 1;
			}
			return 0;
		}
	} 
	else if (device == RETRO_DEVICE_ANALOG && !gameMenu->isOnscreenKeybEnabled()) {
		/* Ya no hay numeros de eje cableados aqui. Cada direccion analogica del core
		 * es un slot de mapperCore.analogDst, reasignable desde el menu y guardado
		 * en el .joy; la diferencia entre plataformas vive en los defaults
		 * (analogSlotAxis, beans/structures.h).
		 *
		 * El valor del eje se compone restando sus dos direcciones, lo que da gratis
		 * el eje invertido, el cruzado entre sticks y el asignado a un boton.
		 * Convencion libretro: X+ es derecha e Y+ es ABAJO. */
		int slotNeg = -1, slotPos = -1;

		if (index == RETRO_DEVICE_INDEX_ANALOG_LEFT) {
			if (id == RETRO_DEVICE_ID_ANALOG_X) {
				slotNeg = t_joy_mapper::analogSlot(JOY_AXIS1_LEFT);
				slotPos = t_joy_mapper::analogSlot(JOY_AXIS1_RIGHT);
			} else {
				slotNeg = t_joy_mapper::analogSlot(JOY_AXIS1_UP);
				slotPos = t_joy_mapper::analogSlot(JOY_AXIS1_DOWN);
			}
		} else if (index == RETRO_DEVICE_INDEX_ANALOG_RIGHT) {
			if (id == RETRO_DEVICE_ID_ANALOG_X) {
				slotNeg = t_joy_mapper::analogSlot(JOY_AXIS2_LEFT);
				slotPos = t_joy_mapper::analogSlot(JOY_AXIS2_RIGHT);
			} else {
				slotNeg = t_joy_mapper::analogSlot(JOY_AXIS2_UP);
				slotPos = t_joy_mapper::analogSlot(JOY_AXIS2_DOWN);
			}
		}
		/* RETRO_DEVICE_INDEX_ANALOG_BUTTON (gatillos analogicos) no se atiende: cae al
		 * return 0 del final.
		 *
		 * Aqui habia una rama para la 360 que leia g_analog_state[port][AXIS_LT/AXIS_RT],
		 * dos slots reservados que NO escribe nadie, asi que devolvia siempre 0 -- pero
		 * PARECIA que hacia algo. En la 360 los gatillos son botones digitales y llegan
		 * por la via JOYPAD; en Windows comparten el eje 2 y se digitalizan en pollKeys.
		 * Si algun dia se quiere el valor analogico del gatillo, hay que EMPEZAR por
		 * producirlo en pollKeys. */

		if (slotNeg != -1 && slotPos != -1) {
			/* El mapeo va de direccion fisica a destino, asi que aqui se pregunta
			 * "quien apunta a esta direccion del core": analogSlotAxis convierte el
			 * slot con nombre en el indice virtual que el core espera recibir. */
			return gameMenu->joystick->inputs.getCoreAnalog(port,
				analogSlotAxis[slotNeg], analogSlotAxis[slotPos]);
		}
	} else if (device == RETRO_DEVICE_MOUSE && !gameMenu->isOnscreenKeybEnabled()) {
		/* Cada puerto de raton usa el SUYO (ver Joystick::updateMice). Con un solo
		 * raton todos apuntan al slot 0, que es el raton de SDL de siempre. */
		const int mi = inputs->mouseOfPort[port];
		if ((unsigned)mi >= (unsigned)t_joy_state::MAX_MICE) return 0;
		switch (id) {
			case RETRO_DEVICE_ID_MOUSE_X:      return inputs->mice_rel_x[mi];
			case RETRO_DEVICE_ID_MOUSE_Y:      return inputs->mice_rel_y[mi];
			case RETRO_DEVICE_ID_MOUSE_LEFT:   return inputs->mice_buttons[mi][0];
			case RETRO_DEVICE_ID_MOUSE_RIGHT:  return inputs->mice_buttons[mi][2];
			//case RETRO_DEVICE_ID_MOUSE_WHEELUP:   return (inputs->mouse_wheel > 0);
			//case RETRO_DEVICE_ID_MOUSE_WHEELDOWN: return (inputs->mouse_wheel < 0);
			case RETRO_DEVICE_ID_MOUSE_MIDDLE: return inputs->mice_buttons[mi][1];
		}
	} else if (device == RETRO_DEVICE_LIGHTGUN && !gameMenu->isOnscreenKeybEnabled()) {
		/* Pistola de luz apuntada con el raton.
		 *
		 * SCREEN_X/Y son ABSOLUTAS y normalizadas a [-0x7fff, 0x7fff], no
		 * deltas: es lo que define libretro y lo que el core convierte despues
		 * a posicion de barrido.
		 *
		 * La base de normalizacion sale de getMouseSurface() y NO de
		 * SDL_GetVideoSurface(): hay que dividir por el espacio EXACTO al que
		 * SDL acota mouse_x/mouse_y, que en Xbox no es el que devuelve
		 * SDL_GetVideoSurface (ver el comentario largo de getMouseSurface --
		 * con la superficie equivocada el apuntado solo alcanzaba 1/5 del ancho).
		 *
		 * La reticula usa esa MISMA superficie, asi que reticula y punto de
		 * disparo coinciden por construccion y no por ajuste.
		 *
		 * El raton del que sale todo esto es el que updateMice le haya asignado a
		 * ESTE puerto: con dos ratones conectados, dos pistolas independientes. Con
		 * uno solo, todos los puertos comparten el slot 0 (lo de siempre). */
		const int  mi = inputs->mouseOfPort[port];
		/* Sin raton asignado (dos pistolas y un solo raton) se anula lo que sale
		 * del raton, pero NO lo que sale del mando: AUX_B y START siguen yendo, que
		 * es lo que deja moverse por los menus del juego. */
		const bool hasMouse = ((unsigned)mi < (unsigned)t_joy_state::MAX_MICE);
		switch (id) {
			case RETRO_DEVICE_ID_LIGHTGUN_SCREEN_X:
			case RETRO_DEVICE_ID_LIGHTGUN_SCREEN_Y: {
				SDL_Surface* vs = gameMenu->getMouseSurface();
				int span, pos;
				if (!vs || !hasMouse) return 0;
				if (id == RETRO_DEVICE_ID_LIGHTGUN_SCREEN_X) {
					span = vs->w - 1;
					pos  = (int)inputs->mice_x[mi];
				} else {
					span = vs->h - 1;
					pos  = (int)inputs->mice_y[mi];
				}
				if (span <= 0) return 0;
				if (pos < 0)    pos = 0;
				if (pos > span) pos = span;
				/* pos*65534 son ~84M como maximo, dentro de int de sobra. */
				return (int16_t)(((pos * 65534) / span) - 32767);
			}
			/* El raton esta ACOTADO a la pantalla, asi que por posicion nunca
			 * apunta fuera: la respuesta honesta es 0. El disparo fuera de
			 * pantalla se hace con RELOAD, que es el gesto de recargar de las
			 * pistolas de verdad y lo que el core traduce al centinela. */
			case RETRO_DEVICE_ID_LIGHTGUN_IS_OFFSCREEN: return 0;

			case RETRO_DEVICE_ID_LIGHTGUN_TRIGGER: return hasMouse ? inputs->mice_buttons[mi][0] : 0;

			/* Recargar va al boton MEDIO y no al derecho, aunque el derecho sea
			 * el sitio natural: en Time Crisis el boton A del arma es el PEDAL
			 * (cubrirse / salir), que se usa constantemente, y RELOAD solo hace
			 * falta en los juegos que recargan disparando fuera de pantalla.
			 * El derecho se reserva para el pedal. */
			case RETRO_DEVICE_ID_LIGHTGUN_RELOAD:  return hasMouse ? inputs->mice_buttons[mi][1] : 0;

			/* AUX_A y AUX_B son los botones A y B del GunCon, que el arma
			 * presenta al juego como Start y Cruz. Se aceptan tanto del raton
			 * como del mando: el core DESCARTA los botones del pad en un puerto
			 * de pistola (igual que upstream), asi que si no se recogen aqui se
			 * quedan sin usar -- y hacen falta para los menus. */
			case RETRO_DEVICE_ID_LIGHTGUN_AUX_A:
				return (hasMouse && inputs->mice_buttons[mi][2]) ||
				       inputs->getCoreAny(port, RETRO_DEVICE_ID_JOYPAD_START);
			case RETRO_DEVICE_ID_LIGHTGUN_AUX_B:
				return inputs->getCoreAny(port, RETRO_DEVICE_ID_JOYPAD_B);
			case RETRO_DEVICE_ID_LIGHTGUN_START:
				return inputs->getCoreAny(port, RETRO_DEVICE_ID_JOYPAD_START);
		}
	} else if (device == RETRO_DEVICE_KEYBOARD){
		// Poll-based keyboard query (algunos cores lo usan; otros como
		// DOSBox-Pure usan el callback event-based, ver
		// salvia_dispatch_keyboard_event y RETRO_ENVIRONMENT_SET_KEYBOARD_CALLBACK).
		if (id < t_joy_state::MAX_RETRO_KEYS) {
			return inputs->keyboard_state[id].keyjoydown ? 1 : 0;
		}
		return 0;
	}
	return 0;
}

/* Unico sitio donde se decide si toca musica de menu.  Lo consultan el hilo de
 * audio (sdl_audio_callback, para elegir fuente) y el principal (runGameLoop,
 * para rellenar el anillo); teniendolo aqui no pueden discrepar.
 *
 * Suena en todo estado MENOS con la partida en marcha y el overlay dibujado
 * sobre ella.  En particular SI suena en EMU_MENU aunque haya ROM cargada: ese
 * es el menu de pausa. */
static inline bool musicWantedFor(int emuStatus) {
	return emuStatus != EMU_STARTED && emuStatus != EMU_MENU_OVERLAY;
}

/* Ruta absoluta de la musica que le toca al core activo, o cadena vacia si no
 * hay ninguna.  Prioridad: la del core (clave 'music_file' de su .cfg) y, si no
 * la define, la general (configMain[cfg::musicFile]). */
static std::string resolveMenuMusicPath() {
	if (!cfgLoader) return std::string();
	if (!cfgLoader->configMain[cfg::musicEnabled].valueBool) return std::string();

	ConfigEmu*  emu = cfgLoader->getCfgEmu();
	std::string rel = (emu && !emu->music_file.empty())
		? emu->music_file
		: cfgLoader->configMain[cfg::musicFile].valueStr;

	if (rel.empty()) return std::string();
	return Constant::getAppDir() + Constant::getFileSep() + rel;
}

void applyMenuMusic() {
	if (!g_music || !audio_opened) return;

	const std::string path = resolveMenuMusicPath();
	if (path.empty()) {
		g_music->stop();
		return;
	}
	if (g_music->ensureLoaded(path, g_audio_device_rate)) {
		SDL_PauseAudio(0);
	}
}

static void audioSubmit(const int16_t* data, std::size_t frames, bool blocking) {
		gameMenu->g_audioRate.processAndWrite(gameMenu->g_audioBuffer, data, frames, blocking);
}

static inline bool audioDescartadoPorAvance() {
	return gameMenu->sync->audioDiscard();
}

void retro_audio_sample(int16_t left, int16_t right) {
	/* Ruta de muestra suelta: la usan pocos cores y entregan un frame por
	 * llamada.  Se acumula un bloque antes de remuestrear por dos motivos:
	 * llamar al resampler frame a frame haria que el coste fijo de la llamada
	 * dominase (a 48 kHz son 48.000 llamadas por segundo), y ademas cada lote de
	 * un solo frame apenas deja avanzar la posicion fraccionaria.
	 *
	 * El resto por debajo de un bloque se queda para la siguiente tanda: son
	 * menos de 6 ms y evita tener que enganchar un flush al final del frame. */
	if (audioDescartadoPorAvance()) return;

	g_singleSampleBlock[g_singleSampleFrames * 2]     = left;
	g_singleSampleBlock[g_singleSampleFrames * 2 + 1] = right;
	g_singleSampleFrames++;

	if (g_singleSampleFrames >= RETRO_SAMPLE_BLOCK) {
		audioSubmit(g_singleSampleBlock, g_singleSampleFrames, gameMenu->sync->audioBlocking());
		g_singleSampleFrames = 0;
	}
}

// Callback para rafagas de muestras (el que usan casi todos los cores)
std::size_t retro_audio_sample_batch(const int16_t * __restrict data, std::size_t frames) {
	if (audioDescartadoPorAvance())
		return frames;

	/* Audio: escritura bloqueante, que es el reloj de ese modo (el bloqueo lo
	 * propaga processAndWrite al buffer; el remuestreo hace falta igual porque
	 * el dispositivo esta abierto a tasa fija).  Resto de modos: no bloquea y
	 * el DRC ajusta la tasa. */
	audioSubmit(data, frames, gameMenu->sync->audioBlocking());
	return frames;
}

void sdl_audio_callback(void* userdata, Uint8* stream, int len) {
    if (audio_closing) {
        memset(stream, 0, len);
        return;
    }
	
    int16_t* samples = (int16_t*)stream;
    std::size_t count = len / sizeof(int16_t);

    /* TASA REAL DE CONSUMO DEL DISPOSITIVO.
     *
     * POR QUE.  Es el ultimo reloj del sistema que nunca se ha medido:
     * `g_audio_device_rate` se toma del `obtained` de SDL (init_sdl_audio) y se
     * cree a ciegas.  Y hay una medida que apunta justo aqui: el DRC del
     * remuestreador, que es un controlador proporcional con consigna en el 50%
     * de ocupacion, se estabiliza en el 32-40% (medido, log 23). Un P puro deja
     * error de regimen, y ese desvio de 15 puntos es exactamente lo que hace
     * falta para sostener `adj = -0,006`: el frontend cree que tiene que
     * producir un 0,6% menos de salida de la nominal. Si el dispositivo consume
     * un 0,6% mas rapido que los 48000 declarados, cuadra en magnitud y signo.
     *
     * Descartado ya el resto: panel y core estan los dos en 60,0000 exactos
     * (traza `Sync: relojes`), y el core declara 32000 cuando su AI corre a
     * 32006, que son 0,019%: treinta veces poco.
     *
     * Cuenta los frames que el dispositivo se lleva de verdad y los divide por
     * tiempo de reloj. Ventana larga (10 s) porque lo que se busca es una
     * diferencia de decimas de por ciento, y una ventana corta no la resuelve.
     *
     * Corre en el HILO DE AUDIO, asi que aqui NO se registra nada: solo se
     * publica el resultado en un entero de 32 bits y lo saca al log el hilo
     * principal.  `Logger::write` es seguro entre hilos (seccion critica), pero
     * escribe a fichero, y bloquear el callback de audio en un `fflush` -aunque
     * sea cada 10 s- seria meter un corte de audio justo en la herramienta que
     * vigila el audio.  Una escritura alineada de 32 bits es atomica en PPC, y
     * hay un solo escritor y un solo lector. */
    {
        static DWORD  rateT0     = 0;
        static double rateFrames = 0.0;

        const DWORD ahora = GetTickCount();

        rateFrames += (double)(count / 2);

        if (rateT0 == 0) {
            rateT0     = ahora;
            rateFrames = 0.0;
        } else if (ahora - rateT0 >= 10000) {
            const double seg = (double)(ahora - rateT0) / 1000.0;
            /* En miliherzios para no necesitar un double compartido: 48000 Hz
             * son 48.000.000, de sobra dentro de 32 bits sin signo. */
            g_audio_dev_rate_mhz = (unsigned int)(rateFrames / seg * 1000.0 + 0.5);
            rateT0     = ahora;
            rateFrames = 0.0;
        }
    }

#ifdef AUDIO_LOG
    // Trace periodico cada 2s: callback info
    {
        static DWORD lastCbTrace = 0;
        static DWORD cbCount = 0;
        cbCount++;
        DWORD now = GetTickCount();
        if (now - lastCbTrace >= 2000) {
            DWORD elapsed = now - lastCbTrace;
            lastCbTrace = now;
            float callsPerSec = (float)cbCount * 1000.0f / (float)elapsed;
            cbCount = 0;
            char buf[128];
            _snprintf(buf, sizeof(buf),
                "[SDL_CB] freq=%.1f Hz request=%lu samples (%lu frames)",
                callsPerSec, (unsigned long)count, (unsigned long)(count / 2));
            OutputDebugStringA(buf);
        }
    }
#endif

    /* Eleccion de fuente.  Musica y core nunca suenan a la vez, asi que no hace
     * falta mezclar: basta con elegir de donde se lee.
     *
     * Se decide por ESTADO y no por romLoaded: el menu de pausa se abre como
     * EMU_MENU con el juego cargado (gamemenu.cpp, HK_VIEW_MENU) y ahi SI
     * queremos musica.  Los unicos dos estados sin musica son la partida en
     * marcha y el overlay que se dibuja encima de ella.
     *
     * Leer getEmuStatus() desde el hilo de audio es leer un int: es benigno, y a
     * cambio la conmutacion es inmediata en vez de llevar el frame de retraso
     * que tendria si conmutase el hilo principal.
     *
     * readInto solo lee del anillo; el decodificado ocurre en el hilo principal
     * (MusicPlayer::update). */
    /* La condicion NO es solo "toca musica": tambien se sigue leyendo mientras
     * la rampa no haya llegado abajo.  Si se conmutase en cuanto el estado deja
     * de pedirla, el fade-out no se oiria nunca -- la fuente cambiaria de golpe
     * antes de que el volumen bajase, que es justo el corte que el fundido
     * viene a evitar.  El core, al arrancar, todavia no tiene nada que sonar en
     * esos 250 ms, asi que no se pierde audio suyo. */
    if (g_music && g_music->isActive() &&
        (musicWantedFor(gameMenu->getEmuStatus()) || !g_music->isSilent())) {
        g_music->readInto(samples, count);
        return;
    }

    gameMenu->g_audioBuffer.Read(samples, count);
}

/**
*
*/
/* Abre el dispositivo de audio.  Se llama UNA vez por sesion, desde el arranque,
 * con AUDIO_DEVICE_RATE: no se reabre al cargar juegos ni cuando un core pide
 * otra tasa.  De adaptar la tasa del core a la del dispositivo se encarga
 * AudioRateControl (audio/audiorate.h). */
void init_sdl_audio(double sample_rate) {
	LOG_DEBUG("init_sdl_audio %.1f\n", sample_rate);
    SDL_AudioSpec wanted, obtained;
    wanted.freq = (int)sample_rate;
    wanted.format = AUDIO_S16SYS;
    wanted.channels = 2;
	#ifdef WIN
	wanted.samples = 1024;
	#elif defined(_XBOX)
	wanted.samples = 1024; 
	#endif
    wanted.callback = sdl_audio_callback;

#ifdef AUDIO_LOG
    {
        char buf[128];
        _snprintf(buf, sizeof(buf),
            "[AUDIO_INIT] rate=%d samples=%d buffer=%d callback_ms=%.1f",
            wanted.freq, wanted.samples, BUFF_SIZE,
            (float)wanted.samples / (float)wanted.freq * 1000.0f);
        OutputDebugStringA(buf);
    }
#endif

    /* Con `obtained` en vez de NULL: SDL nos dice a que tasa quedo abierto de
     * verdad.  Es el fallback de todo el diseno -- si el driver no da la tasa
     * pedida, el resampler se ajusta a la real y el tono sigue siendo correcto,
     * en vez de sonar desafinado por un desajuste invisible. */
    memset(&obtained, 0, sizeof(obtained));
    if (SDL_OpenAudio(&wanted, &obtained) < 0) {
		string error = "Error SDL Audio: " + string(SDL_GetError());
        LOG_ERROR("%s\n", error.c_str());
        return;
    }
	audio_opened = 1;
	g_audio_device_rate = (obtained.freq > 0) ? obtained.freq : wanted.freq;
	if (g_audio_device_rate != wanted.freq) {
		LOG_INFO("Audio: se pidio %d Hz y el driver abrio %d Hz; el resampler usa la tasa real\n",
			wanted.freq, g_audio_device_rate);
	}
	LOG_INFO("Audio: dispositivo abierto a %d Hz (una sola vez por sesion)\n", g_audio_device_rate);
    SDL_PauseAudio(0); // Inicia el audio
}

/**
*
*/
std::string initPathAndLog(char** argv){
	dirutil dir;
	logger = new Logger(LOG_PATH);

	#if defined(WIN) || defined(DOS) || defined(_XBOX)
		Constant::tempFileSep[0] = '\\';
	#else if defined(UNIX)
		Constant::tempFileSep[0] = '/';
	#endif

	#ifdef _XBOX
		Constant::setAppDir(dir.getDirActual() + string(EMU_LIB_NAME) + ".xex");
	#else
		Constant::setAppDir(argv[0]);
	#endif	

	std::size_t pos = Constant::getAppDir().rfind(Constant::getFileSep());
	if (pos != string::npos && pos < Constant::getAppDir().length()){
		Constant::setAppExecutable(Constant::getAppDir().substr(pos + 1));
	}

    Constant::setAppDir(Constant::getAppDir().substr(0, pos));
    if (!dir.dirExists(Constant::getAppDir().c_str()) || pos == string::npos){
        Constant::setAppDir(dir.getDirActual());
    }

	Constant::setExecMethod(launch_spawn);

	LOG_DEBUG("Directorio de app: %s\n", Constant::getAppDir().c_str());
	LOG_DEBUG("Ejecutable: %s\n", Constant::getAppExecutable().c_str());
	g_excp_emulator_path = Constant::getAppExecutable();
	return Constant::getAppDir();
}

void closeGame(){
	if (gameMenu->romLoaded){
		/* IMPORTANTE: NO cerrar el dispositivo de audio entre cargas.
		 *
		 * SDL 1.2 en Xbox 360 (libSDLx360) tiene un bug en el ciclo
		 * SDL_OpenAudio / SDL_CloseAudio: tras varias iteraciones, el
		 * proximo SDL_OpenAudio se cuelga silenciosamente y arrastra
		 * todo el frontend.  Dado que PSX siempre es 44100 Hz estereo
		 * S16 y el formato no cambia entre juegos, no hace falta
		 * reabrir.  Estrategia:
		 *   1. Pausar el callback de audio (SDL_PauseAudio(1)).
		 *   2. Delay para dar tiempo a que el callback termine la
		 *      ultima iteracion (no haya races con el AudioBuffer).
		 *   3. Limpiar el AudioBuffer para que el siguiente juego no
		 *      oiga residuos del anterior.
		 *   4. Mantener audio_opened=1 — el device sigue vivo.
		 * En launchGame se reanuda con SDL_PauseAudio(0). */
		if (audio_opened) {
			audio_closing = true;
			SDL_PauseAudio(1);
			SDL_Delay(50);
			gameMenu->g_audioBuffer.Clear();
			audio_closing = false;
			/* audio_opened se mantiene a 1: el device sigue abierto,
			 * solo pausado.  En la siguiente carga se reanuda. */
		}
		/* Bloque a medias de la ruta de muestra suelta: si no se vacia, el
		 * proximo juego empieza oyendo la cola del anterior. */
		g_singleSampleFrames = 0;
		gameMenu->g_audioRate.reset();
#ifndef NO_SRAM
		//Save the sram if needed
		if (g_currentRompath != BIOS_ONLY && gameMenu->statesSram.saveSram(romPaths.sram.c_str(), false))
			gameMenu->statesSram.saveSramImmediatly();
#endif

		// Multi-disc: persistir indice del disco actual para la proxima carga
		if (!g_currentRompath.empty() && disk_control.get_num_images &&
		    disk_control.get_num_images() > 1 && disk_control.get_image_index) {
			saveLastDiscIndex(g_currentRompath, disk_control.get_image_index());
		}
		g_currentRompath.clear();

		//Liberar recursos de libretro
		 // 1. Limpieza total del juego anterior
		// Cheats: limpiar (retro_cheat_reset) ANTES de descargar el core, con este aun
		// cargado, para que no queden cheats activos al cargar el siguiente juego.
		CheatManager::instance()->clear();

		retro_unload_game();
		retro_deinit();
		/* El callback de estado de audio, el frameskip y el avance rapido son
		 * del core que se acaba de cerrar. */
		gameMenu->sync->resetGame();
		gameMenu->romLoaded = false;


		/* De vuelta al menu: reanudar el dispositivo, que el bloque de audio de
		 * arriba dejo pausado.  No hay que recargar nada -- la musica sigue en
		 * memoria y continua donde se quedo; de elegir fuente ya se encarga
		 * musicWantedFor(estado) en el callback. */
		if (audio_opened && g_music && g_music->isActive()) {
			SDL_PauseAudio(0);
		}

		/* Descartar los descriptores capturados via SET_MEMORY_MAPS:
		 * sus punteros apuntan a RAM interna del core que acaba de
		 * liberarse en retro_deinit().  Si el proximo juego/core no
		 * vuelve a emitir SET_MEMORY_MAPS (caso NeoGeo tras NeoGeo CD
		 * en FBNeo) heredariamos punteros colgantes y Achievements::
		 * read_memory haria memcpy sobre memoria invalida. */
		g_num_mem_descriptors = 0;
		memset(g_mem_descriptors, 0, sizeof(g_mem_descriptors));
	}
}

/**
*
*/
int launchGame(std::string rompath, bool tmpDelete){
	dirutil dir;
	// Reset de la rotacion antes de arrancar el core: si el nuevo core no llama
	// a RETRO_ENVIRONMENT_SET_ROTATION, asumimos orientacion estandar (0 grados).
	g_screen_rotation = 0;

	/* Modo "BIOS only": el frontend nos pasa el centinela "@bios-only"
	 * para arrancar la consola sin disco.  El core debe haber anunciado
	 * RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME en retro_set_environment.
	 * En este modo saltamos toda la cadena de decompresion / lectura
	 * de fichero y llamamos retro_load_game(NULL) directamente. */
	const bool bios_only = rompath.find(BIOS_ONLY) != std::string::npos;
	const std::string displayName = bios_only ? std::string("BIOS") : dir.getFileName(rompath);

	std::string initMsg = LanguageManager::instance()->get("msg.loading") + displayName + "...";
	const int face_h_big = Fonts::getLineSkip(Fonts::FONTBIG);
	gameMenu->fillOverlay(clBackground);
	Fonts::drawTextCentTransparent(gameMenu->overlay, Fonts::getFont(Fonts::FONTBIG), initMsg.c_str(), 0, -face_h_big / 2, true, true, Constant::colors[clWhite].sdlColor, 0);
	salviaFlip(gameMenu->gameScreen);

	// [XBOX360] Opciones de core POR JUEGO: si existe <juego>.opt junto al juego,
	// aplicarlas ANTES de extractAndLoadGame -> retro_load_game, para que el core
	// las lea en su primera pasada (incluye init-only). Si no hay, se (re)aplican
	// las generales del core.
	if (!bios_only)
		gameMenu->getCfgLoader()->loadCoreParamsForGame(rompath);
	else {
		rompath = dir.getFileNameNoExt(rompath);
	}

	// Sincronizacion al iniciar el core: el override del core si no esta en
	// Auto, si no la general. Solo aqui; despues manda lo que el usuario elija
	// en el menu de emulacion (GestorMenus::selectSync).
	gameMenu->getCfgLoader()->current_video_settings.sync_type = gameMenu->getCfgLoader()->effectiveSyncType();

	//Cargamos el juego en memoria o lo extraemos al disco
	bool gameLoaded = extractAndLoadGame(rompath, tmpDelete);
	if(!gameLoaded) {
		refresco50AlFallarCarga();
		LOG_ERROR("Error cargando la ROM\n");
		gameMenu->showLangSystemMessage("msg.romopenerror", 3000);
		g_currentRompath.clear();
		return 0;
	}



	// Cargar la lista de cheats del .cht (formato RetroArch). Arrancan TODOS
	// desactivados y NO se aplica nada en la carga (como RetroArch con "Apply Cheats
	// After Load" desactivado): el usuario los activa a mano desde el menu, ya con el
	// juego arrancado, y se aplican al instante (sApplyCheats). Asi no se parchea la
	// ROM antes de su checksum de arranque, que colgaba a juegos como Sonic 1.
	CheatManager::instance()->setSuggestedPath(buildSuggestedCheatPath(romPaths.cht));
	CheatManager::instance()->loadFromFile(resolveCheatPath(romPaths.cht));
	gameMenu->configMenus->poblarCheats(gameMenu->getCfgLoader());

	gameMenu->joystick->updateTypes();

	//Giving a name to the window
	const std::string captionName = bios_only ? std::string("BIOS") : dir.getFileNameNoExt(rompath);
	std::string romname = (gameMenu->getCfgLoader()->getCfgEmu() != NULL ? gameMenu->getCfgLoader()->getCfgEmu()->name + " - " : "") + captionName;
	SDL_WM_SetCaption(romname.c_str(), NULL);

	// Antes de cargar el juego, el core dice su frecuencia en retro_get_system_av_info
	struct retro_system_av_info av_info = gameMenu->getAvInfo();

	//Poblamos la lista de cdroms si aplica
	if (g_hasDiskControl){
		if (!bios_only) {
			gameMenu->configMenus->poblarCdList(rompath);
		} else {
			std::string execActual = Constant::getAppExecutable();
			ConfigEmu* cfgEmu = gameMenu->getCfgLoader()->findCfgEmu(execActual);
			if (cfgEmu != NULL){
				LOG_DEBUG("Roms dir %s\n", cfgEmu->rom_directory.c_str());
				std::string cdromsPath = dirutil::getPathPrefix(cfgEmu->rom_directory + Constant::getFileSep() + BIOS_ONLY, CfgLoader::configMain[cfg::roms_path].valueStr);
				gameMenu->configMenus->poblarCdList(cdromsPath);
			}
		}
	}

	//Obtener el aspect ratio
	aspectRatioValues[RATIO_CORE] = av_info.geometry.aspect_ratio;
	//Iniciando el contador de fps
	gameMenu->sync->setCoreFps(av_info.timing.fps);
	//Panel a 50 Hz si el juego es PAL (ver io/refresco50.h)
	refresco50AlCargar(av_info.timing.fps);
	//Iniciando el sistema de audio
	initGameAudio(av_info.timing.sample_rate);
	/* Semilla de la guarda de delta del recheck: lo que el core declara al
	 * cargar es la referencia contra la que se compara si luego cambia. */
	g_applied_core_fps         = av_info.timing.fps;
	g_applied_core_sample_rate = av_info.timing.sample_rate;
	g_recheck_avinfo_pending   = false;
	gameMenu->romLoaded = true;
	//Cada juego empieza sin avance rapido
	gameMenu->sync->setFastForward(false, 1.0f);

	// Lista de partidas guardadas y SRAM solo si hay juego real cargado.
	// En BIOS-only no aplica: el shell de la BIOS solo gestiona memory
	// cards, que el core ya ha cargado via Config.Mcd1/2 en emu_setup.
	if (!bios_only) {
		gameMenu->configMenus->poblarPartidasGuardadas(gameMenu->getCfgLoader(), rompath);
		gameMenu->statesSram.loadSram(romPaths.sram.c_str());
	}

	SDL_FillRect(gameMenu->gameScreen, NULL, Constant::colors[clBackground].color);
	gameMenu->clearOverlay();
	gameMenu->setEmuStatus(EMU_STARTED);
	//We can reload the emulator if an exception is found from this point over
	g_start_from_exception = false;
	return 1;
}

/* LiangJH CoreRunner：读取前端传入的 512 字节 LaunchContext。 */
static bool readLiangJHLaunchContext(int argc, char* argv[], LaunchContext* ctx)
{
	if (ctx == NULL)
		return false;
	if (g_liangjhLaunchContextRead) {
		if (g_liangjhHasLaunchContext)
			*ctx = g_liangjhLaunchContext;
		return g_liangjhHasLaunchContext;
	}
	g_liangjhLaunchContextRead = true;
#ifdef _XBOX
	DWORD size = 0;
	if (XGetLaunchDataSize(&size) != ERROR_SUCCESS) {
		LOG_WARN("LaunchContext: XGetLaunchDataSize failed\n");
		return false;
	}
	LOG_INFO("LaunchContext: Xbox launch data size=%lu expected=%u\n",
			(unsigned long)size, (unsigned)sizeof(LaunchContext));
	if (size != sizeof(LaunchContext))
		return false;
	if (XGetLaunchData(ctx, sizeof(LaunchContext)) != ERROR_SUCCESS)
		return false;
	if (ctx->magic != LJ_LAUNCH_MAGIC)
		return false;
	g_liangjhLaunchContext = *ctx;
	g_liangjhHasLaunchContext = true;
	LOG_INFO("LaunchContext: mode=%lu rom=%s\n",
			(unsigned long)ctx->mode, ctx->rom_path);
	return true;
#else
	std::string context_path;
	for (int i = 1; i < argc; ++i)
	{
		if (strcmp(argv[i], "--launch-context") == 0 && i + 1 < argc)
		{
			context_path = argv[i + 1];
			break;
		}
	}
	if (context_path.empty())
		return false;

	FILE* file = fopen(context_path.c_str(), "rb");
	if (file == NULL)
		return false;
	std::size_t read_bytes = fread(ctx, 1, sizeof(LaunchContext), file);
	fclose(file);
	if (read_bytes != sizeof(LaunchContext))
		return false;
	if (ctx->magic != LJ_LAUNCH_MAGIC)
		return false;
	g_liangjhLaunchContext = *ctx;
	g_liangjhHasLaunchContext = true;
	return true;
#endif
}

bool loadGameAtStart(int argc, char *argv[]){
	LOG_DEBUG("argc: %d\n", argc);

	LaunchContext ljctx;
	if (readLiangJHLaunchContext(argc, argv, &ljctx)) {
		ljctx = g_liangjhLaunchContext;
		LOG_DEBUG("LiangJH LaunchContext: mode=%u rom=%s lang=%s slot=%u\n",
				  (unsigned)ljctx.mode, ljctx.rom_path, ljctx.lang_code, (unsigned)ljctx.auto_load_slot);
		if (ljctx.mode == MODE_LAUNCH_GAME && ljctx.rom_path[0] != '\0') {
			const bool needsBios = BIOS_ONLY == ljctx.rom_path && !liangjhHasPsxBios();
			bool ok = !needsBios && launchGame(std::string(ljctx.rom_path)) == 1;
			if (ok) {
				liangjhLoadAdvanced(gameMenu);
				gameMenu->setEmuStatus(EMU_STARTED);
				gameMenu->configMenus->setGameLoaded(ljctx.rom_path);

				/* LiangJH: 同步前端传入的画面比例与怀旧扫描线设置。 */
				ConfigEmu* cfgEmu = gameMenu->getCfgLoader()->getCfgEmu();
				if (cfgEmu != NULL) {
					cfgEmu->aspectRatio = 0;
					cfgEmu->shaderMode = 0;
				}
				int targetRatio = liangjhAspectModeToSalviaRatio((int)ljctx.aspect_ratio);
				if (gameMenu->current_ratio != NULL)
					*gameMenu->current_ratio = targetRatio;
				#ifdef SALVIA_GPU_VIDEO
				SDL_XBOX_SetDisplaySize(aspectRatioValues[targetRatio]);
				gameMenu->getCfgLoader()->current_video_settings.ratio = aspectRatioValues[targetRatio];

				ShaderRegistry* shaders = ShaderRegistry::instance();
				int targetShader = -1;
				if (ljctx.shader_id[0] != '\0') {
					char sid[sizeof(ljctx.shader_id) + 1];
					memcpy(sid, ljctx.shader_id, sizeof(ljctx.shader_id));
					sid[sizeof(ljctx.shader_id)] = '\0';
					targetShader = shaders->indexOfStored(sid);
				}
				if (targetShader < 0) {
					if (ljctx.scanlines_enabled == 1) {
						targetShader = shaders->indexOf("04-scanlines");
					} else {
						targetShader = shaders->indexOf(ShaderRegistry::defaultId());
						if (targetShader < 0) targetShader = 0;
					}
				}
				if (targetShader >= 0 && gameMenu->current_shader != NULL) {
					*gameMenu->current_shader = targetShader;
					XBOX_SelectEffect(targetShader);
					gameMenu->getCfgLoader()->current_video_settings.filter = targetShader;
				}
				#endif

				/* LiangJH: 若前端选定了特定存档槽（0~9），且该槽位文件存在，则自动直达读档。 */
				if (ljctx.auto_load_slot < MAX_SAVESTATES) {
					std::string slotFile = Constant::checkPath(
						gameMenu->statesSram.getSlotPath(romPaths.savestate, ljctx.auto_load_slot));
					FILE* fp = fopen(slotFile.c_str(), "rb");
					if (fp != NULL) {
						fclose(fp);
						gameMenu->statesSram.saveContext.g_currentSlot = ljctx.auto_load_slot;
						std::string loadErr = gameMenu->statesSram.loadState();
						if (!loadErr.empty())
							gameMenu->showSystemMessage(loadErr, 3000);
					}
				}

				/* PS1 若缺少 scph*.bin BIOS，弹出非阻断轻提示告知将使用内置 HLE 兼容启动。 */
				if (CoreIdentity::ResolveCoreKey(Constant::getAppExecutable()) == "core_psx" &&
					!liangjhHasPsxBios()) {
					std::string biosWarn = LanguageManager::instance()->get("overlay.psx.nobios");
					if (biosWarn.empty() || biosWarn[0] == '[')
						biosWarn = "No PS1 BIOS (system\\scph*.bin) found; using built-in HLE mode";
					gameMenu->showSystemMessage(biosWarn, 3500);
				}
#ifndef _XBOX
				for (int i = 1; i < argc; ++i) {
					if ((strcmp(argv[i], "--arcade-test") == 0 && liangjhIsArcadeCore()) ||
                        strcmp(argv[i], "--core-test") == 0) {
                        coreTestFrame = 0;
                        break;
                    }
                    if (strcmp(argv[i], "--overlay-test") == 0 ||
                        strcmp(argv[i], "--slot-test") == 0 ||
                        strcmp(argv[i], "--guide-test") == 0 ||
                        strcmp(argv[i], "--cheat-test") == 0) {
						g_liangjhCaptureOverlay = true;
						g_liangjhSlotTest = (strcmp(argv[i], "--slot-test") == 0);
						g_liangjhGuideTest = (strcmp(argv[i], "--guide-test") == 0);
						g_liangjhCheatTest = (strcmp(argv[i], "--cheat-test") == 0);
						gameMenu->processHotkeys(HK_VIEW_MENU);
						break;
					}
				}
#endif
			} else {
				/* LaunchContext 模式下加载失败：展示明确错误提示并安全返回前端，避免掉入旧调试菜单。 */
				std::string failTitle = LanguageManager::instance()->get("overlay.load_fail.title");
				if (failTitle.empty() || failTitle[0] == '[')
					failTitle = "Failed to Launch Game";
				const char* detailKey = liangjhIsArcadeCore() ? "overlay.load_fail.arcade" : nesRunner ? "overlay.load_fail.nes" : "overlay.load_fail.generic";
				std::string failDetail = LanguageManager::instance()->get(detailKey);
				if (failDetail.empty() || failDetail[0] == '[')
					failDetail = "Check ROM file or BIOS in system\\ folder.";

				std::string failExtra;
				if (needsBios) {
					failDetail = LanguageManager::instance()->get("overlay.psx.bios_required");
				} else if (g_loadDiagOom) {
					failExtra = LanguageManager::instance()->get("overlay.load_fail.oom");
					if (failExtra.empty() || failExtra[0] == '[')
						failExtra = "Out of memory: ROM exceeds available console RAM.";
				} else if (!g_loadDiagMissing.empty()) {
					std::string prefix = LanguageManager::instance()->get("overlay.load_fail.missing");
					if (prefix.empty() || prefix[0] == '[')
						prefix = "Missing ROM / BIOS: ";
					failExtra = prefix;
					for (std::size_t mi = 0; mi < g_loadDiagMissing.size(); ++mi) {
						if (mi > 0) failExtra += ", ";
						failExtra += g_loadDiagMissing[mi];
					}
				} else if (g_loadDiagDriverError) {
					failExtra = LanguageManager::instance()->get("overlay.load_fail.driver");
					if (failExtra.empty() || failExtra[0] == '[')
						failExtra = "Driver not supported or ZIP set name mismatches this arcade core.";
				} else if (!g_loadDiagLastError.empty()) {
					failExtra = g_loadDiagLastError;
					if (failExtra.size() > 88) failExtra = failExtra.substr(0, 85) + "...";
				}
				if (!failExtra.empty())
					LOG_ERROR("Load failed diag: %s", failExtra.c_str());

				gameMenu->fillOverlay(clBackground);
				const int lineH = Fonts::getLineSkip(Fonts::FONTBIG);
				const int smallH = Fonts::getLineSkip(Fonts::FONTSMALL);
				Fonts::drawTextCentTransparent(gameMenu->overlay, Fonts::getFont(Fonts::FONTBIG),
					failTitle.c_str(), 0, -lineH, true, true, Constant::colors[clWhite].sdlColor, 0);
				Fonts::drawTextCentTransparent(gameMenu->overlay, Fonts::getFont(Fonts::FONTSMALL),
					failDetail.c_str(), 0, failExtra.empty() ? (lineH / 2) : 0, true, true, Constant::colors[clWhite].sdlColor, 0);
				if (!failExtra.empty()) {
					Fonts::drawTextCentTransparent(gameMenu->overlay, Fonts::getFont(Fonts::FONTSMALL),
						failExtra.c_str(), 0, smallH + 14, true, true, Constant::colors[clYellow].sdlColor, 0);
				}
				salviaFlip(gameMenu->gameScreen);

				Uint32 waitStart = SDL_GetTicks();
				const Uint32 waitMs = failExtra.empty() ? 2200u : 4200u;
				while (SDL_GetTicks() - waitStart < waitMs) {
					gameMenu->joystick->pollKeys(EMU_MENU);
					if (gameMenu->joystick->evento.quit)
						break;
					t_joy_state& in = gameMenu->joystick->inputs;
					if (in.getAnyTap(0, JOY_BUTTON_A) || in.getAnyTap(0, JOY_BUTTON_B) ||
						in.keyboard_state[RETROK_RETURN].keyjoydown ||
						in.keyboard_state[RETROK_ESCAPE].keyjoydown) {
						break;
					}
					SDL_Delay(40);
				}
				liangjhReturnToFrontend();
			}
			return ok;
		}
		return false;
	}

	bool ret = false;
	std::string romToLaunch;

	#ifdef _XBOX
		/* Xbox 端启动数据已在 readLiangJHLaunchContext 中读取并缓存。
		 * 不再回退到旧的字符串 XGetLaunchData 读取路径。 */
		LOG_INFO("No structured LaunchContext; starting without ROM\n");
	#else 
		if (argc > 1){
			romToLaunch = argv[1];
			LOG_DEBUG("argv[1]: %s\n", argv[1]);
			if (START_FROM_EXCEPTION.compare(romToLaunch) == 0){
				LOG_DEBUG("Starting emulator from a previous exception");
				g_start_from_exception = true;
			} else {
				ret = launchGame(argv[1]) == 1;
			}
		}
	#endif	

	if (ret){
		gameMenu->setEmuStatus(EMU_STARTED);
		//Setting the romname to the Faqs downloader menu
		gameMenu->configMenus->setGameLoaded(romToLaunch);
	}
	
	return ret;
}

const char* liangjhLanguageCode()
{
	if (g_liangjhHasLaunchContext)
		return g_liangjhLaunchContext.lang_code;
	return "zh_CN";
}

static std::string liangjhCurrentCoreKey()
{
	std::string key = CoreIdentity::ResolveCoreKey(Constant::getAppExecutable());
	if (key.empty() && gameMenu != NULL && gameMenu->getCfgLoader() != NULL) {
		key = CoreIdentity::ResolveCoreKey(
			gameMenu->getCfgLoader()->configMain[cfg::libretro_core].valueStr);
	}
	return key;
}

static bool liangjhHasPsxBios()
{
	if (gameMenu == NULL || gameMenu->getCfgLoader() == NULL)
		return false;
	std::string sysDir = gameMenu->getCfgLoader()->configMain[cfg::libretrosystem].valueStr;
	if (sysDir.empty())
		return false;
	std::string pattern = sysDir;
	if (pattern[pattern.size() - 1] != '\\' && pattern[pattern.size() - 1] != '/')
		pattern += '\\';
	pattern += '*';

	WIN32_FIND_DATAA fd;
	HANDLE hFind = FindFirstFileA(pattern.c_str(), &fd);
	if (hFind == INVALID_HANDLE_VALUE)
		return false;

	bool found = false;
	do {
		if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
			continue;
		std::string name(fd.cFileName);
		for (size_t i = 0; i < name.size(); ++i)
			name[i] = (char)tolower((unsigned char)name[i]);
		if (name.size() >= 8 &&
			name.compare(0, 4, "scph") == 0 &&
			name.compare(name.size() - 4, 4, ".bin") == 0) {
			found = true;
			break;
		}
	} while (FindNextFileA(hFind, &fd));
	FindClose(hFind);
	return found;
}

int liangjhReloadCheats()
{
	CheatManager* cm = CheatManager::instance();
	cm->clear();
	cm->setSuggestedPath(buildSuggestedCheatPath(romPaths.cht));
	int loaded = cm->loadFromFile(resolveCheatPath(romPaths.cht));
	if (gameMenu != NULL && gameMenu->configMenus != NULL && gameMenu->getCfgLoader() != NULL)
		gameMenu->configMenus->poblarCheats(gameMenu->getCfgLoader());
	return loaded;
}

bool liangjhIsArcadeCore()
{
	const std::string key = liangjhCurrentCoreKey();
    return key == "core_arcade" || key == "core_fba" || key == "core_mame";
}

bool liangjhIsPsxCore()
{
	return liangjhCurrentCoreKey() == "core_psx";
}

const char* liangjhCurrentRomPath()
{
	return g_currentRompath.c_str();
}

const char* liangjhInputDescriptor(unsigned joypad_id)
{
	if (joypad_id >= 16 || g_liangjhInputDesc[joypad_id].empty())
		return NULL;
	return g_liangjhInputDesc[joypad_id].c_str();
}

void liangjhNotifyCoreOptionsChanged(GameMenu* menu)
{
	if (menu != NULL && menu->configMenus != NULL)
		menu->configMenus->options_changed_flag = true;
}

bool liangjhHasMultiDisc()
{
	return g_hasDiskControl && disk_control.get_num_images != NULL &&
		   disk_control.get_num_images() > 1;
}

unsigned liangjhGetDiscCount()
{
	if (!g_hasDiskControl || disk_control.get_num_images == NULL)
		return 0;
	return disk_control.get_num_images();
}

unsigned liangjhGetCurrentDisc()
{
	if (!g_hasDiskControl || disk_control.get_image_index == NULL)
		return 0;
	return disk_control.get_image_index();
}

bool liangjhSwapToDisc(unsigned disc_idx)
{
	if (!liangjhHasMultiDisc())
		return false;
	bool ok = swapDisc(disc_idx);
	if (ok && !g_currentRompath.empty())
		saveLastDiscIndex(g_currentRompath, disc_idx);
	return ok;
}

void liangjhTriggerCoinPulse(GameMenu* menu, int frames)
{
	if (frames <= 0)
		frames = 12;
	g_liangjhCoinPulseFrames = frames;
	if (menu != NULL) {
		std::string msg = LanguageManager::instance()->get("overlay.coin.toast");
		if (msg.empty() || msg[0] == '[')
			msg = "Coin Inserted +1";
		menu->showSystemMessage(msg, 1800);
	}
}

static void finishSession()
{
	if (finishedSession || !g_liangjhHasLaunchContext || !gameMenu ||
		!gameMenu->romLoaded || !playedFrame || g_liangjhCaptureOverlay) return;
	finishedSession = true;
	const bool flushed = gameMenu->statesSram.waitForWrites(5000);
	if (playSession.Active()) {
		bool ok = playSession.Finish(flushed && gameMenu->statesSram.saveContext.wroteState);
		g_liangjhLaunchContext.stats_status = ok ? 1 : 2;
		g_liangjhLaunchContext.played_seconds = playSession.Seconds();
		g_liangjhLaunchContext.unlocked_mask = (uint16_t)playSession.NewAwards();
	}
	if (!flushed) {
		LOG_ERROR("Save queue timeout before exit");
		return;
	}
#ifndef NO_SRAM
	if (g_currentRompath != BIOS_ONLY && gameMenu->statesSram.saveSram(romPaths.sram.c_str(), false))
		gameMenu->statesSram.saveSramImmediatly();
#endif
	unsigned disc = liangjhGetCurrentDisc();
	if (liangjhHasMultiDisc() && !g_currentRompath.empty())
		saveLastDiscIndex(g_currentRompath, disc);
}

void liangjhReturnToFrontend()
{
	finishSession();

	LaunchContext ctx = g_liangjhLaunchContext;
	if (!g_liangjhHasLaunchContext)
		LaunchContext_Init(&ctx);
	ctx.mode = MODE_RETURN_MENU;

	if (gameMenu != NULL) {
		if (gameMenu->current_ratio != NULL)
			ctx.aspect_ratio = (uint8_t)liangjhSalviaRatioToAspectMode(*gameMenu->current_ratio);
		#ifdef SALVIA_GPU_VIDEO
		if (gameMenu->current_shader != NULL) {
			std::string curId = ShaderRegistry::instance()->idAt(*gameMenu->current_shader);
			memset(ctx.shader_id, 0, sizeof(ctx.shader_id));
			if (!curId.empty()) {
				strncpy(ctx.shader_id, curId.c_str(), sizeof(ctx.shader_id) - 1);
				ctx.shader_id[sizeof(ctx.shader_id) - 1] = '\0';
			}
			ctx.scanlines_enabled = (curId == "04-scanlines") ? 1 : 0;
		}
		#endif
	}

	Logger::flush();
	if (!PlatformLauncher::ReturnToMenu(ctx)) {
#ifndef _XBOX
		STARTUPINFOA si;
		PROCESS_INFORMATION pi;
		ZeroMemory(&si, sizeof(si));
		si.cb = sizeof(si);
		ZeroMemory(&pi, sizeof(pi));
		char cmd_line[] = "LiangJH360.exe";
		CreateProcessA(NULL, cmd_line, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi);
#endif
	}

#ifndef _XBOX
	if (gameMenu != NULL)
		gameMenu->running = false;
	else
		exit(0);
#endif
}



inline void updateGame() {
    #ifndef NO_SRAM
	const Uint32 currentTime = SDL_GetTicks();
    // Verificamos si ha pasado el intervalo desde el ultimo guardado
	if (currentTime - gameMenu->statesSram.saveContext.lastSramSaved >= INTERVAL_SRAM_SAVE) {
        gameMenu->statesSram.saveSram(romPaths.sram.c_str());
        gameMenu->statesSram.saveContext.lastSramSaved = currentTime;
    }
	#endif
	// retro_run hace todo: 
	// 1. Llama a input_poll() -> update_input()
	// 2. Calcula la logica del juego
	// 3. Llama a audio_batch() -> (Aqui el audio bloquea si va muy rapido)
	// 4. Llama a video_refresh() -> (Aqui se dibuja el frame y los FPS)
	/* Estado del anillo de audio para el frameskip del core (si lo usa): Sync
	 * se lo pasa por SET_AUDIO_BUFFER_STATUS_CALLBACK y decide si este frame se
	 * recupera sin esperar.  Ver io/sync.h. */
	{
		gameMenu->sync->beginGameFrame(gameMenu->g_audioBuffer.getUsed(),
		                               gameMenu->g_audioBuffer.getCapacity());

		/* La tasa real del dispositivo, que publica el hilo de audio cada 10 s.
		 * Se saca aqui y no alli para no bloquear el callback en el fichero de
		 * log.  Solo cuando cambia, asi que en regimen son cuatro lineas por
		 * minuto como mucho. */
		{
			static unsigned int ultima = 0;
			const unsigned int mhz = g_audio_dev_rate_mhz;

			if (mhz != 0 && mhz != ultima) {
				const double real = (double)mhz / 1000.0;
				const double nom  = (double)g_audio_device_rate;
				ultima = mhz;

				/* FASE 3: la alimentacion directa del resampler usa la tasa
				 * MEDIDA, no la declarada.  Es correccion gratis, y es la unica
				 * que el DRC no puede hacer sin gastar su autoridad. */
				gameMenu->g_audioRate.setDeviceRateMeasured(real);

				//LOG_INFO("Sync: dispositivo de audio -> declarado %.0f Hz | medido %.3f Hz | desvio %+.3f%% | anillo %u%% | ratio %.5f\n",
				//	nom, real,
				//	(nom > 0.0) ? ((real / nom - 1.0) * 100.0) : 0.0,
				//	occupancy, gameMenu->g_audioRate.getBaseRatio());
			}
		}
	}
	CheatManager::instance()->applyMemoryCheats();
	retro_run();
	if ((videoFailure || coreShutdownRequested) && g_liangjhHasLaunchContext) {
		liangjhReturnToFrontend();
		return;
	}
	if (nesRunner && ++nesFrames == 900 && !nesFirstPicture) {
		LOG_WARN("FC: no picture after 900 frames, video=%u jam=%d", nesVideoFrames, nesCpuJam);
		gameMenu->showLangSystemMessage("overlay.nes.no_picture", 5000);
	}
	if (!playedFrame && g_liangjhHasLaunchContext && !g_liangjhCaptureOverlay &&
		g_currentRompath != BIOS_ONLY && g_liangjhLaunchContext.stats_platform[0] &&
		!g_liangjhLaunchContext.stats_platform[11]
#ifndef _XBOX
		&& coreTestFrame < 0
#endif
	) {
		const std::string dir = CoreIdentity::ResolveWritableDataDir(Constant::getAppDir());
		playSession.Begin(dir, PlayStats::Key(g_liangjhLaunchContext.stats_platform,
			g_liangjhLaunchContext.rom_path), SDL_GetTicks());
		if (!playSession.Active()) g_liangjhLaunchContext.stats_status = 2;
	}
	if (playSession.Active())
		playSession.Frame(SDL_GetTicks(), CheatManager::instance()->usedThisSession(),
			gameMenu->statesSram.saveContext.wroteState);
	playedFrame = true;
#ifndef _XBOX
    // Exercise the linked core in memory without overwriting any player slot.
    if (coreTestFrame >= 0) {
        ++coreTestFrame;
        if (coreTestFrame == 60 && liangjhHasMultiDisc() && liangjhSwapToDisc(1) &&
            liangjhGetCurrentDisc() == 1 && disk_control.get_eject_state && !disk_control.get_eject_state()) {
            FILE* probe = fopen("disc-test.txt", "w");
            if (probe) { fprintf(probe, "%u", liangjhGetDiscCount()); fclose(probe); }
        }
        if (coreTestFrame == 30 && liangjhIsArcadeCore())
            liangjhTriggerCoinPulse(gameMenu, 3);
#ifdef LJH_BYTE_CHEATS
        if (coreTestFrame >= 118 && getenv("LIANGJH_CHEAT_TEST"))
            probeByteCheats(coreTestFrame);
#endif
        if (coreTestFrame >= (nesRunner ? (nesFirstPicture ? 360 : 900) : 120)) {
            struct retro_system_info info = {};
            retro_get_system_info(&info);
            const size_t bytes = retro_serialize_size();
            void* state = bytes ? malloc(bytes) : NULL;
            bool saved = state && retro_serialize(state, bytes);
            bool loaded = saved && retro_unserialize(state, bytes);
            free(state);
            if (nesRunner) {
                FILE* video = fopen("nes-video.txt", "w");
                if (video) {
                    fprintf(video, "%u|%u|%d\n", nesFrames, nesFirstPicture, nesCpuJam);
                    fclose(video);
                }
            }
            FILE* report = fopen(liangjhIsArcadeCore() ? "arcade-test.txt" : "core-test.txt", "w");
            if (report) {
                fprintf(report, "%s|%s|%d|%u|%d|%d\n", liangjhCurrentCoreKey().c_str(),
                        info.library_name, coreTestFrame, (unsigned)bytes, saved, loaded);
                fclose(report);
            }
            liangjhReturnToFrontend();
            return;
        }
    }
#endif
	if (g_liangjhCoinPulseFrames > 0)
		g_liangjhCoinPulseFrames--;
#ifdef _XBOX
	/* Lo que viene (mira, FPS, mensajes) pinta en el overlay.  Aqui la GPU ha
	 * tenido toda la emulacion de este frame para terminar el anterior, asi
	 * que el bloqueo no espera.  Ver runGameLoop. */
	SDL_XBOX_SyncOverlay();
#endif
	gameMenu->drawLightgunCrosshair();

	/* Ancla la FASE del muestreo del DRC.  A partir de aqui, el primer
	 * lote de audio del frame siguiente recomputa el ratio, y los demas reusan
	 * el ya calculado.  Sin esto el controlador se muestreaba una vez por LOTE
	 * -varias veces por frame, con fase distinta cada vez- y eso mete ruido en
	 * un lazo cuya constante de tiempo es de un frame.  Ver `processAndWrite`. */
	gameMenu->g_audioRate.frameEnd();

	/* Red de seguridad: si el usuario cambio una core-option en este frame, el
	 * core ya la proceso dentro del retro_run de arriba y puede haber cambiado
	 * su temporizado sin emitir SET_SYSTEM_AV_INFO (caso nestopia al forzar la
	 * region: cambia fps 50<->60 pero no lo notifica, y el limitador se
	 * quedaria capado a la tasa anterior).  Reconsultamos av_info y solo
	 * reaplicamos si de verdad cambio, para no reiniciar el warmup del
	 * resampler en cada cambio de cualquier otra opcion. */
	if (g_recheck_avinfo_pending){
		g_recheck_avinfo_pending = false;
		struct retro_system_av_info av = gameMenu->getAvInfo();
		/* Diferencia absoluta a mano para no depender de <cmath> (VS2010). */
		double dfps  = av.timing.fps - g_applied_core_fps;
		double drate = av.timing.sample_rate - g_applied_core_sample_rate;
		if (dfps  < 0.0) dfps  = -dfps;
		if (drate < 0.0) drate = -drate;
		bool fps_chg  = dfps > 0.01;
		bool rate_chg = av.timing.sample_rate > 0.0 && drate > 0.5;
		if (fps_chg || rate_chg){
			LOG_INFO("av_info refrescado tras cambio de opciones: fps %.4f -> %.4f, rate %.1f -> %.1f\n",
				g_applied_core_fps, av.timing.fps,
				g_applied_core_sample_rate, av.timing.sample_rate);
			applyCoreAvInfo(av);
		}
	}
}

void processFrontendEvents(){
	// Procesamos el teclado virtual de Xbox (si hay uno pendiente)
	SOUtils::updateKeyboard();
	//Procesamos las hotkeys
	HOTKEYS_LIST hotkey = (gameMenu->getEmuStatus() == EMU_STARTED)
		? gameMenu->joystick->findHotkey()
		: HK_MAX;
#ifdef _XBOX
	/* En el juego el overlay se bloquea despues de retro_run (ver runGameLoop).
	 * Una hotkey o un guardado pendiente pintan en el antes, asi que en ese
	 * frame se bloquea ya. */
	if (hotkey != HK_MAX || gameMenu->statesSram.saveContext.action_postponed.cycles == 0)
		SDL_XBOX_SyncOverlay();
#endif
	if (hotkey == HK_EXIT_GAME && g_liangjhHasLaunchContext) {
		liangjhReturnToFrontend();
		return;
	}
	gameMenu->processFrontendEvents(hotkey);
}

void closeResources() {
	closeGame();
	refresco50AlSalir();

	/* Musica: parar el dispositivo ANTES de destruir el reproductor, o el
	 * callback podria entrar a leer un anillo que ya no existe.  El destructor
	 * de MusicPlayer espera a su hilo de IO_THREAD antes de soltar nada. */
	if (audio_opened) SDL_PauseAudio(1);
	if (g_music) {
		delete g_music;
		g_music = NULL;
	}
	/* El sintetizador es miembro de Engine, no hace falta borrarlo; pero el
	 * banco son varios MB y se suelta aqui, con el audio ya parado. */

	Scrapper::ShutdownScrapper();
    if (conversion_buffer != NULL) {
        free(conversion_buffer);
        conversion_buffer = NULL; // Importante ponerlo a NULL tras liberar
        buffer_size = 0;
    }
    if (rotation_buffer != NULL) {
        free(rotation_buffer);
        rotation_buffer = NULL;
        rotation_buffer_size = 0;
    }

	gameMenu->statesSram.deinitSaveSystem();
	Launcher::unmountAll();
	if (!g_liangjhHasLaunchContext) {
		CurlClient curlClient;
		curlClient.close();
	}

	delete logger;
	delete listMenu;
	delete gameMenu;
	delete cfgLoader;
	delete tileMap;
}

/**
*  LogCrash — filter expression for __except.
*
*  GetExceptionInformation() is only valid in the filter expression,
*  NOT in the __except handler body.  This function captures the
*  exception record + context and writes them to "crash.log" before
*  returning EXCEPTION_EXECUTE_HANDLER so the handler runs.
*/
static int LogCrash(DWORD code, EXCEPTION_POINTERS *ep) {
#ifdef  _XBOX  
	FILE *f = fopen("game:\\crash.log", "w");
#else 
	FILE *f = fopen("crash.log", "w");
#endif
	if (f) {
		fprintf(f, "═══════════════════════════════════════\n");
		fprintf(f, "  FATAL: Unhandled exception\n");
		fprintf(f, "═══════════════════════════════════════\n");
		fprintf(f, "  Emulator: %s\n", g_excp_emulator_path.c_str());
		fprintf(f, "  rom:      %s\n", g_currentRompath.c_str());
		fprintf(f, "  Code:     0x%08X\n", code);
		if (ep && ep->ExceptionRecord) {
			fprintf(f, "  Address:  %p\n", ep->ExceptionRecord->ExceptionAddress);
			fprintf(f, "  Flags:    0x%X\n", ep->ExceptionRecord->ExceptionFlags);
			if (code == EXCEPTION_ACCESS_VIOLATION && ep->ExceptionRecord->NumberParameters >= 2) {
				DWORD op = (DWORD)ep->ExceptionRecord->ExceptionInformation[0];
				void *fa = (void*)ep->ExceptionRecord->ExceptionInformation[1];
				fprintf(f, "  Op:       %s\n", op == 0 ? "READ" : op == 1 ? "WRITE" : "DEP");
				fprintf(f, "  Target:   %p\n", fa);
			}
		}
		if (ep && ep->ContextRecord) {
#ifdef _XBOX
			fprintf(f, "  PC:       0x%08X\n", ep->ContextRecord->Iar);
			fprintf(f, "  LR:       0x%08X\n", ep->ContextRecord->Lr);
			fprintf(f, "  SP (Gpr1):0x%08X\n", ep->ContextRecord->Gpr1);
#else
			fprintf(f, "  EIP:      0x%08X\n", ep->ContextRecord->Eip);
			fprintf(f, "  ESP:      0x%08X\n", ep->ContextRecord->Esp);
			fprintf(f, "  EBP:      0x%08X\n", ep->ContextRecord->Ebp);
#endif
			fprintf(f, "  Call stack:\n");
			int frame = 0;
#ifdef _XBOX
			DWORD base = (DWORD)GetModuleHandle(NULL);
			DWORD *sp = (DWORD*)ep->ContextRecord->Gpr1;
			while (sp && frame < 32) {
				DWORD lr = 0;
				__try {
					lr = (DWORD)sp[2];
					sp = (DWORD*)sp[0];
				} __except (EXCEPTION_EXECUTE_HANDLER) { break; }
				if (!lr) continue;
				fprintf(f, "    [%02d] 0x%08X (+0x%X)\n", frame, lr, lr - base);
				frame++;
			}
#else
			DWORD base = (DWORD)GetModuleHandle(NULL);
			DWORD *ebp = (DWORD*)ep->ContextRecord->Ebp;
			while (ebp && frame < 32) {
				DWORD ret = 0;
				__try {
					ret = ebp[1];
					ebp = (DWORD*)ebp[0];
				} __except (EXCEPTION_EXECUTE_HANDLER) { break; }
				fprintf(f, "    [%02d] 0x%08X (+0x%X)\n", frame, ret, ret - base);
				frame++;
			}
#endif
		}
		fprintf(f, "═══════════════════════════════════════\n");
		fclose(f);
	}
	return EXCEPTION_EXECUTE_HANDLER;
}

static void __declspec(noinline) printAndDelay(){
	if (g_liangjhHasLaunchContext) {
		// Avoid relaunching the failed core or saving the faulted session.
		PlatformLauncher::ReturnToMenu(g_liangjhLaunchContext);
		return;
	}
	const int face_h_big = Fonts::getLineSkip(Fonts::FONTBIG);
	gameMenu->fillOverlay(clBackground);
	Fonts::drawTextCentTransparent(gameMenu->overlay, Fonts::getFont(Fonts::FONTBIG), LanguageManager::instance()->get("msg.error.fatal").c_str(), 0, -face_h_big / 2, true, true, Constant::colors[clWhite].sdlColor, 0);
	salviaFlip(gameMenu->gameScreen);
	SDL_Delay(3000);

	//We don't want the emulator restarting over and over if an exception is thrown previously, 
	//without starting a new game. The g_start_from_exception flag is cleared when the game is loaded
	if (!g_start_from_exception){
		Launcher launch;
		std::string pams = START_FROM_EXCEPTION;
		launch.launchXboxWin(Constant::getAppDir() + Constant::getFileSep() + Constant::getAppExecutable(), pams);
	}
}

/*  runGameLoop — extracted into its own function so __try does not
 *  share a stack frame with C++ objects that have destructors.
 *  MSVC error C2712 forbids SEH __try in any function that requires
 *  C++ object unwinding. */
static int __declspec(noinline) runGameLoop() {
	__try {
		while (gameMenu->running) {
#ifdef _XBOX
			/* Overlay: se bloquea justo antes de que la CPU pinte en el (ver
			 * SDL_XBOX_SetDeferredLock).  En los menus, aqui.  En el juego, lo
			 * mas tarde posible -despues de retro_run, en updateGame-, porque
			 * esperar a que la GPU acabe el frame anterior ANTES de emular el
			 * siguiente pone a la CPU y a la GPU por turnos, y un core que
			 * dibuja por Direct3D (mGBA a 3x) no cabe entonces en el frame. */
			if (gameMenu->getEmuStatus() != EMU_STARTED)
				SDL_XBOX_SyncOverlay();
#endif
			processFrontendEvents();
			if (!gameMenu->running) break;
			refresco50Tick();   //cambios del panel a 50 Hz, entre frames

			/* Musica de menu: aqui SOLO se abre o cierra el grifo.  El
			 * decodificado corre en su propio hilo (IO_THREAD), porque cuando
			 * vivia aqui la musica se cortaba en cuanto el menu tardaba en
			 * listar ficheros -- el escaneo bloquea este hilo y el anillo se
			 * vaciaba.  Mismo predicado que usa el callback para elegir fuente,
			 * asi no pueden discrepar. */
			if (g_music) {
				g_music->setWanted(musicWantedFor(gameMenu->getEmuStatus()));

				/* Cambio de listado (L/R) o cualquier otra via que cambie el
				 * core activo: se detecta por el indice y no enganchando el
				 * manejador de L/R, porque loadEmuCfg se llama desde cuatro
				 * sitios y asi no se queda ninguno fuera.  Comparar un int por
				 * frame es gratis; resolver la ruta solo se hace al cambiar. */
				static int lastEmuCfgPos = -1;
				if (cfgLoader->emuCfgPos != lastEmuCfgPos) {
					lastEmuCfgPos = cfgLoader->emuCfgPos;
					applyMenuMusic();
				}
			}

			if (gameMenu->getEmuStatus() != EMU_STARTED) playSession.Pause();
			switch (gameMenu->getEmuStatus()){
				case EMU_STARTED:
					updateGame();
					break;
				case EMU_MENU:
				case EMU_MENU_FILTER:
				case EMU_MENU_IMAGE_VIEWER:
					updateMenuScreen(tileMap, gameMenu, *listMenu);
					break;
				case EMU_MENU_OVERLAY:
					updateMenuOverlay(gameMenu, *listMenu);
					break;
			}

			gameMenu->processFrontendEventsAfter();

			/* Se presenta en cuanto el frame esta listo y la espera va DESPUES,
			 * en Sync::endFrame: asi la latencia de entrada es la minima.  Esa
			 * es la UNICA espera del frame (ver io/sync.h).  Sync decide ademas
			 * si este frame se presenta: no los que el core no ha dibujado
			 * (frameskip) ni los intermedios del avance rapido. */
			const bool enJuego = gameMenu->getEmuStatus() == EMU_STARTED;
			if (gameMenu->sync->shouldPresent(enJuego)) {
#ifdef _XBOX
				/* El Present no vuelve a bloquear la textura del juego ni el
				 * overlay: se bloquean justo antes de pintar en ellos
				 * (SDL_XBOX_SyncOverlay en los menus o tras retro_run y
				 * SDL_XBOX_SyncGameTexture en hw_refresh).  Asi la espera a la
				 * GPU, si la hay, cae lo mas tarde posible. */
				SDL_XBOX_SetDeferredLock(1);
#endif
				salviaFlip(gameMenu->gameScreen);
#ifdef _XBOX
				SDL_XBOX_SetDeferredLock(0);
#endif
			}
			gameMenu->sync->endFrame(enJuego, gameMenu->gameTicks);
		}

		finishSession();
	} __except (LogCrash(GetExceptionCode(), GetExceptionInformation())) {
		printAndDelay();
		LOG_ERROR("runGameLoop: Unhandled exception");
		return 1;
	}
	return 0;
}

void initObjects(int argc, char *argv[]){
	/* Los shaders se descubren en assets\shaders ANTES de construir CfgLoader:
		* la configuracion guarda el shader por NOMBRE de preset y necesita
		* resolverlo a indice al cargar. Aqui solo se enumera y se parsea (no toca
		* D3D); la publicacion al backend de video ocurre en engine.cpp. */
	ShaderRegistry::instance()->load();

	cfgLoader = new CfgLoader();

	/* LiangJH: 独立核心执行器自愈。产物已改名为 core_nes/core_sega/core_gba/
	   core_arcade，若旧 config 中 executable 仍为原始核心名，则回填为实际
	   可执行文件名，并把旧核心名存档目录幂等迁移到规范核心键目录。 */
	{
		std::string execActual = Constant::getAppExecutable();
		std::string execBase = CoreIdentity::StripExtension(execActual);
		if (CoreIdentity::IsCoreKey(execBase)){
			ConfigEmu* emu = cfgLoader->getCfgEmu();
			if (emu != NULL){
				emu->executable = execActual;
				CoreIdentity::MigrateLegacySaves(Constant::getAppDir(), execBase);
			}
		}
	}

	/* Apply the launch language before loading fonts. */
	/* 独立核心以 LaunchContext 启动时直接进入游戏，跳过旧版菜单 BGM 与 XMB 砖墙贴图加载。 */
	LaunchContext early_ctx;
	const bool hasEarlyLaunchCtx = readLiangJHLaunchContext(argc, argv, &early_ctx);
	if (hasEarlyLaunchCtx) {
		std::string ctxLang;
		if (strncmp(early_ctx.lang_code, "zh", 2) == 0)
			ctxLang = "zh";
		else if (strncmp(early_ctx.lang_code, "en", 2) == 0)
			ctxLang = "en";
		if (!ctxLang.empty()) {
			cfgLoader->configMain[cfg::mainLang].valueStr = ctxLang;
			LanguageManager::instance()->loadLanguage(
				Constant::getAppDir() + "\\assets\\i18n\\" + ctxLang + ".ini");
		}
	}

	if (cfgLoader->isDebug()){
		#ifndef DEBUG_LOG
		#define DEBUG_LOG
		#endif
		logger->errorLevel = L_DEBUG;
	}

	LOG_DEBUG("appdir: %s\n", Constant::getAppDir().c_str());
	LOG_DEBUG("appexe: %s\n", Constant::getAppExecutable().c_str());
	gameMenu = new GameMenu(cfgLoader);

	/* Dispositivo de audio: se abre AQUI, una sola vez, a tasa fija, y ya no se
		* vuelve a abrir en toda la sesion (el ciclo SDL_OpenAudio/SDL_CloseAudio
		* cuelga libSDLx360 en la 360).  Cada core entrega a su tasa y AudioRateControl
		* la adapta.
		*
		* Tiene que ir despues de crear gameMenu: sdl_audio_callback lee
		* gameMenu->g_audioBuffer.  Se deja PAUSADO hasta que haya juego, que es el
		* mismo ciclo de siempre (closeGame pausa, initGameAudio reanuda). */
	init_sdl_audio(AUDIO_DEVICE_RATE);

	/* Musica de menu.  Si carga, el dispositivo se queda SONANDO (antes se
		* pausaba hasta que hubiera juego); si no hay fichero o no decodifica, se
		* pausa como siempre y el frontend arranca igual: quedarse sin musica no
		* puede impedir usar el programa. */
	if (audio_opened) {
		/* Pausado de partida: applyMenuMusic() lo reanuda si de verdad hay
			* cancion que poner. */
		SDL_PauseAudio(1);

		if (!hasEarlyLaunchCtx || early_ctx.mode != MODE_LAUNCH_GAME) {
			g_music = new MusicPlayer();
			/* Volumen ANTES de cargar: load() calcula el destino de la rampa a
				* partir de el, asi que ponerlo despues dejaria la primera reproduccion
				* al 100% hasta el primer cambio de estado. */
			g_music->setVolume(cfgLoader->configMain[cfg::musicVolume].valueInt * 10);

			/* La cancion la elige applyMenuMusic segun el core activo, con la
				* general como respaldo; ya no hay ruta fija en el codigo. */
			applyMenuMusic();
		}
	}

	listMenu = new ListMenu(gameMenu->overlay->w, gameMenu->overlay->h);
	listMenu->setLayout(LAYBOXES, gameMenu->overlay->w, gameMenu->overlay->h);
	tileMap = new TileMap(9, 0, 16, 16);
	if (!hasEarlyLaunchCtx || early_ctx.mode != MODE_LAUNCH_GAME) {
		tileMap->load(Constant::getAppDir() + Constant::getFileSep() + "assets" + Constant::getFileSep() + "art" + Constant::getFileSep() + "bricks2.png");
	}
	initializeMenus(*listMenu, *gameMenu, *cfgLoader);
	
	//Callback de environment
	retro_set_environment(retro_environment);
	//Registrar callback de video
	retro_set_video_refresh(retro_video_refresh);
	//Registrar los callbacks de inputs
	retro_set_input_poll(retro_input_poll);
	retro_set_input_state(retro_input_state);
	// Registrar los callbacks de audio
	retro_set_audio_sample(retro_audio_sample);
	retro_set_audio_sample_batch(retro_audio_sample_batch);

	if (loadGameAtStart(argc, argv)){
		gameMenu->clearOverlay();
	}

	ConfigEmu *emu = cfgLoader->getCfgEmu();
	gameMenu->keyb->setKeyboardLayout(emu->keyboard_type, gameMenu->overlay->w, gameMenu->overlay->h);
	gameMenu->statesSram.initSaveSystem();
	if (!g_liangjhHasLaunchContext) {
		CurlClient curlClient;
		curlClient.init();

		if (curlClient.getNetInitStat() == NET_NONE){
			gameMenu->showLangSystemMessage("msg.network.none", 3000);
		} else if (curlClient.getNetInitStat() == NET_ERROR_IP){
			gameMenu->showLangSystemMessage("msg.network.noip", 3000);
		} else if (curlClient.getNetInitStat() == NET_ERROR_WSA){
			gameMenu->showLangSystemMessage("msg.network.wsa", 3000);
		} else if (curlClient.getNetInitStat() == NET_ERROR_WINSOCK){
			gameMenu->showLangSystemMessage("msg.network.winsock", 3000);
		}
	}

	//Estado inicial del fondo HLSL: el constructor fija EMU_MENU directo,
	//saltandose setEmuStatus, asi que lo sincronizamos aqui una vez.
	gameMenu->applyMenuBackground();
}

// 1. Creamos una funcion intermedia que ejecute toda la logica de inicializacion de variables.
// Esta funcion SI puede manejar objetos de C++, std::string, news, etc.
void initFrontend(int argc, char *argv[]) {
	initPathAndLog(argv);
	initObjects(argc, argv);
}

/**
*
*/
int main(int argc, char *argv[]) {
	__try{
		initFrontend(argc, argv);
	} __except (LogCrash(GetExceptionCode(), GetExceptionInformation())) {
		printAndDelay();
		LOG_ERROR("init: Unhandled exception");
		closeResources();
		return 1;
	}

	int ret = runGameLoop();
	closeResources();
    return ret;
}

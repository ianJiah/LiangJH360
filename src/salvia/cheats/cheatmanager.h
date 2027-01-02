#ifndef CHEATS_CHEATMANAGER_H
#define CHEATS_CHEATMANAGER_H

#include <string>
#include <vector>

// Un cheat leido de un .cht (formato RetroArch). Solo se usan los que tienen
// "code": el core los decodifica via retro_cheat_set (Game Genie / GameShark /
// Action Replay / PAR ...).
//
// Los cheats arrancan SIEMPRE desactivados y no se aplica nada en la carga (igual
// que RetroArch con "Apply Cheats After Load" desactivado). El usuario los activa a
// mano desde el menu, con el juego ya arrancado, y se aplican al instante. Asi se
// evita parchear la ROM antes de su checksum de arranque, que colgaba a juegos como
// Sonic 1 (pantalla roja).
struct Cheat {
	std::string   desc;
	std::string   desc_zh;
	std::string   desc_en;
	std::string   code;
	bool          enabled;
	bool          isMemory;
	unsigned long address;
	unsigned long value;
	unsigned char byteWidth;  // 1, 2 or 4 bytes for RETRO_MEMORY_SYSTEM_RAM poke
	bool          bigEndian;

	Cheat()
		: enabled(false), isMemory(false), address(0), value(0),
		  byteWidth(1), bigEndian(false) {}

	// Return description for active UI language; falls back to cheatN_desc for single-language .cht.
	const std::string& displayDesc(bool prefer_zh) const {
		if (prefer_zh)
			return !desc_zh.empty() ? desc_zh : desc;
		return !desc_en.empty() ? desc_en : desc;
	}
};

// Gestor de cheats por juego (singleton, estilo Achievements::instance()).
class CheatManager {
public:
	static CheatManager* instance() {
		static CheatManager _instance;
		return &_instance;
	}

	// Carga el .cht de la ruta dada (todos los cheats quedan desactivados).
	// Devuelve el numero de cheats validos cargados. Si no existe, lista vacia y 0.
	int loadFromFile(const std::string& path);
	int reload() { return loadFromFile(currentPath); }

	// retro_cheat_reset() + retro_cheat_set() de los cheats habilitados,
	// y aplica una pasada inmediata de los cheats de memoria (handler=2).
	void applyToCore();

	// Escribe en RETRO_MEMORY_SYSTEM_RAM los cheats de memoria habilitados.
	// Si no hay ninguno activo, retorna de inmediato sin tocar el core.
	void applyMemoryCheats();

	// Desactiva todos los cheats y limpia su efecto en el core.
	void disableAll();

	// retro_cheat_reset() + vaciar la lista. Llamar al cerrar el juego, con el
	// core todavia cargado (antes de retro_unload_game).
	void clear();

	std::vector<Cheat>& list()        { return cheats; }
	bool                empty() const { return cheats.empty(); }
	std::size_t         enabledCount() const;
	bool usedThisSession() const { return usedCheat; }
	std::size_t         skippedEmptyCount() const   { return skippedEmpty; }
	std::size_t         skippedInvalidCount() const { return skippedInvalid; }
	std::size_t         skippedCount() const        { return skippedEmpty + skippedInvalid; }
	bool                hasMemoryCheatsEnabled() const { return hasEnabledMemory; }

	// Nombre (basename) del .cht cargado actualmente; "" si no hay ninguno.
	std::string currentFilename() const {
		std::size_t p = currentPath.find_last_of("\\/");
		return (p == std::string::npos) ? currentPath : currentPath.substr(p + 1);
	}

	const std::string& getCurrentPath() const { return currentPath; }

	// Ruta sugerida (ej. data\cheats\core_nes\contra.cht) para mostrar cuando no hay cheats.
	void setSuggestedPath(const std::string& p) { suggestedPath = p; }
	const std::string& getSuggestedPath() const { return suggestedPath; }

	// Nombre REAL del .cht en el repo de GitHub que se descargo (lo fija descargarCheats tras
	// una descarga con exito). Se conserva entre recargas; se limpia en clear() (cierre de juego).
	void setSourceName(const std::string& n) { sourceName = n; }

	// Nombre a mostrar en el menu: el real de GitHub si se conoce (descarga), si no el basename
	// local (nombre de ROM, con el que se guarda romPaths.cht).
	std::string displayFilename() const {
		return sourceName.empty() ? currentFilename() : sourceName;
	}

private:
	bool usedCheat;
	CheatManager() : usedCheat(false), skippedEmpty(0), skippedInvalid(0), hasEnabledMemory(false) {}
	CheatManager(const CheatManager&);
	CheatManager& operator=(const CheatManager&);

	std::vector<Cheat> cheats;
	std::string        currentPath;
	std::string        sourceName;   // nombre real del .cht en GitHub (solo tras descarga)
	std::string        suggestedPath;
	std::size_t        skippedEmpty;
	std::size_t        skippedInvalid;
	bool               hasEnabledMemory;
};

#endif // CHEATS_CHEATMANAGER_H

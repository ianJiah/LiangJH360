#pragma once
#include <string>
#include <vector>

// Shared with Salvia. Match normalized DAT columns exactly.
struct GameDataFields{
private:
	int lastYear;
	int lastManufacturer;
	int lastSystem;
	bool lastOnlyParents;

public:
    std::vector<std::string> years;
    std::vector<std::string> manufacturers;
    std::vector<std::string> systems;

	int posYear;
	int posManufacturer;
	int posSystem;
	bool onlyParents;


	GameDataFields() : onlyParents(true) {
		clear();

	}

	void clear(){
		resetFilters();
		years.clear();
		manufacturers.clear();
		systems.clear();
	}

	void resetFilters(){
		posYear = -1;
		posManufacturer = -1;
		posSystem = -1;
		lastYear = -1;
		lastManufacturer = -1;
		lastSystem = -1;
		lastOnlyParents = onlyParents;
	}

	//We call here usually when we don't have data. So if there is nothing selected,
	//we include it by default
	bool shouldInclude(){
		return posYear == -1 && posManufacturer == -1 && posSystem == -1;
	}

	bool filterChanged(){
		if (posYear != lastYear || posManufacturer != lastManufacturer || posSystem != lastSystem || onlyParents != lastOnlyParents){
			lastYear = posYear;
			lastManufacturer = posManufacturer;
			lastSystem = posSystem;
			lastOnlyParents = onlyParents;
			return true;
		}
		return false;
	}

	bool filterManufacturer(const std::string &manufacturer){
		return posManufacturer == -1 || (posManufacturer >= -1 && posManufacturer < (int)manufacturers.size() && manufacturer == manufacturers[posManufacturer]);
	}

	bool filterYear(const std::string &year){
		return posYear == -1 || (posYear >= -1 && posYear < (int)years.size() && year == years[posYear]);
	}

	bool filterSystem(const std::string &system){
		return posSystem == -1 || (posSystem >= -1 && posSystem < (int)systems.size() && system == systems[posSystem]);
	}

	bool filterParent(const bool &parent) {
		return !onlyParents || parent;
	}
};

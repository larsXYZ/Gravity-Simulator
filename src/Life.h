#pragma once
#include "CONSTANTS.h"
#include <cmath>
#include <vector>
#include <string>
#include <SFML/Graphics/Color.hpp>
#include <random>

// What the people of a planet live on, worked out by CelestialBody from the life on land.
struct Homeland {
	int level = 0;			// of the natural life in all places: 0 to 3, the most advanced one
	double land = 0;		// life on land, 0 to 3 (PlanetState::life)
	double biomass = 0;		// of the life on land
	double supported = 0;	// biomass that the land can feed
	double wait = 1;		// how many times longer than usual it takes until people appear
};

// One ladder: natural life (its places and numbers are in PlanetState), then on land the stages of a civilization.
// This class remembers the civilization; without one it only repeats the level of the natural life.
class Life {
private:
	int id = -1;			// of the people, -1 for none; Space gives it out
	double biomass;
	int naturalLevel;		// NONE to MULTICELL_COMPLEX
	bool dormant = false;	// on an asteroid: the natural life does not count as alive
	int stage;				// NONE, or INTELLIGENT_TRIBAL to COLONY
	bool expand;
	std::string description;
	std::string civName;
	double timer;			// time since the last colony ship
	double settled;			// how long the land has been large multicellular
	sf::Color lifeColor;
	double gravity = 1;		// on the surface, 1 on an ordinary Earth-like world

public:
	// Constructors
	Life();
	explicit Life(int i);	// a colony of these people

	// Life functions
	void giveId(int i);
	void giveCol(sf::Color c);
	void giveDesc(std::string d);
	void giveCivName(std::string cn);
	// rate: how fast life develops; dying keeps its speed
	void update(const Homeland& home, double t, double rad, double rate);
	void endCivilization();
	[[nodiscard]] bool willExp() const noexcept;
	void genDesc();
	void genCivName();

	// Setters
	void setLifeLevel(lType level);
	void setDormant(bool d) noexcept { dormant = d; }
	void setGravity(double mass, double radius) noexcept;	// makes some descriptions of new people likelier
	void setBiomass(double b) { biomass = b < 0 ? 0 : b; }
	void setTimers(double settledFor, int sinceShip) { settled = settledFor; timer = sinceShip; }

	// Getters
	[[nodiscard]] lType getTypeEnum() const;	// the highest stage of all, NONE for dormant life
	// These two also of dormant life: for the rules, save files and the Object Editor
	[[nodiscard]] int getStoredLevel() const noexcept { return hasCivilization() ? stage : naturalLevel; }
	[[nodiscard]] int getNaturalLevel() const noexcept { return naturalLevel; }
	[[nodiscard]] bool hasCivilization() const noexcept { return stage != NONE; }
	[[nodiscard]] double getSettled() const noexcept { return settled; }
	[[nodiscard]] int getTimer() const noexcept { return static_cast<int>(timer); }
	[[nodiscard]] double getBmass() const;
	[[nodiscard]] int getId() const;
	[[nodiscard]] sf::Color getCol() const;
	[[nodiscard]] const std::string& getDesc() const;
	[[nodiscard]] const std::string& getCivName() const;

private:
	static int modernRandomWithLimits(int min, int max);
	static sf::Color randomColor();
	static bool happens(double chance);
};

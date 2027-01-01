#pragma once
#include <array>
#include "composition.h"

// How ONE planet lives and changes: core, air, seas, magnetic field, volcanoes and life in five places.
// Designed and tuned in the project Planet-Lab (rules.js) and kept close to it: tests/planet_check_values.json
// holds its results. Pure rules: no Space, no graphics, no random numbers. All constants are in planet_state.cpp.
//
// Units are the game's: mass, time (600 units = 1 second at timestep 10), kelvin, kilopascal.

enum Sea { SEA_METHANE, SEA_WATER, SEA_SULPHUR, SEA_ROCK, SEA_GOLD, SEA_IRON, SEAS };
enum Place { GROUND, OCEAN, UNDER_ICE, LAND, SKY, PLACES };
// Forms of life. What a world is made of decides which one can live there; the table is FORM_RULES in planet_state.cpp.
enum Form { CARBON_LIFE, METHANE_LIFE, SULPHUR_LIFE, EXOTIC_LIFE, FORMS };

// Everything that is remembered. CelestialBody keeps one; its mass and surface temperature are those of the
// body and are filled in before the rules run (CelestialBody::getPlanet()).
struct PlanetState
{
	double mass = 0.0;
	double surface = 0.0;				// K
	Composition made;					// ingredients (shares) and air (kPa of each gas)
	double core = 0.0;					// K, the slow memory
	std::array<double, PLACES> life{};	// 0 to 3 in each place, see SINGLE, MULTI and LARGE
	Form form = CARBON_LIFE;			// of all its life; without life the one that could start here
	double light = 0.0;					// temperature of the star's light in which the life on land grew up, K; 0 for the dark
	double luck = 0.0;					// 0 to 1, given when the planet is made: decides whether life starts by itself
};

namespace PlanetRules
{
	inline constexpr double SECOND = 600.0;		// time units in one second at timestep 10
	inline constexpr double SINGLE = 0.05, MULTI = 1.0, LARGE = 2.0;	// from here: single celled, multicellular, large multicellular
	inline constexpr double SLEEPING = 0.3;		// what is left of life in the ground where it cannot live now
	inline constexpr double FIELD_WEAK = 0.15, FIELD_STRONG = 0.55;		// limits for the words
	inline constexpr std::array<const char*, PLACES> PLACE_NAMES{ "ground", "ocean", "under_ice", "land", "atmosphere" };
	inline constexpr std::array<const char*, FORMS> FORM_NAMES{ "carbon", "methane", "sulphur", "exotic" };
	inline constexpr std::array<const char*, SEAS> SEA_NAMES{ "methane", "water", "sulphur", "rock", "gold", "iron" };

	// cover: how much of the disc this sea could fill. frozen, open and vapour are parts of it, together 1.
	struct SeaState { double cover = 0.0, frozen = 0.0, vapour = 0.0, open = 0.0; };
	enum class SeaForm { None, Open, Vapour, Frozen };
	// Of the sky, 0 to 1. The last three: how much of these clouds is not of water, together at most 1.
	struct CloudState { double cover = 0.0, methane = 0.0, sulphur = 0.0, co2 = 0.0; };
	// What is seen of sky, seas and land. Only a look: CelestialBody lets it follow the state softly.
	struct Scenery
	{
		CloudState clouds;
		SeaState water, methane, sulphur;
		std::array<double, Composition::AIRS> air{};	// kPa
		double surface = 0.0, floor = 0.0, land = 0.0;	// K; up to where low ground is bare or under a sea; part of the land under life
	};
	struct ShownSea { int sea = -1; SeaForm form = SeaForm::None; double amount = 0.0; };

	// warmth: how warm the stars keep this place, K; 0 without a star. light: surface temperature of the star that
	// warms it most, K. lifeRate: how fast life starts, spreads and develops, 0 to 10, 1 is normal.

	// One update, with the surface temperature following warmth (the lab), or with a surface that something else has
	// already moved (the game). Every step is the exact solution of its own part, so the size of dt hardly matters.
	void update(PlanetState& p, double warmth, double dt, double light, double lifeRate = 1.0);
	void updateInside(PlanetState& p, double warmth, double dt, double light, double lifeRate = 1.0);
	// Only life: starts, spreads, develops and dies.
	void updateLife(PlanetState& p, double warmth, double dt, double light, double lifeRate);

	// What a smaller body does that makes up this part of the mass afterwards and heats the surface by this many K.
	// Mass and surface temperature are left to the caller. True when it brought life to a world without any.
	bool strike(PlanetState& p, const PlanetState& hitter, double part, double heating);
	// The whole hit as in the lab, at a speed in the game's units.
	void hit(PlanetState& p, const PlanetState& hitter, double speed);
	// Life after the surface has been heated by this many K at once: the land suffers first, the ground last.
	void burnLife(PlanetState& p, double heating);
	// What is left of the life in the ground, asleep, after this heating: SLEEPING or nothing.
	[[nodiscard]] double groundLifeAfter(const PlanetState& p, double heating);
	// The planet has lost this part of its mass, and with it air.
	void loseAir(PlanetState& p, double part);

	// --- Worked out from the state ---
	[[nodiscard]] double radiusOf(const PlanetState& p);
	[[nodiscard]] double sizeOf(const PlanetState& p);			// 0.4 for a moon, 1 for Earth, up to 2; for how well it holds air and heat, whatever it is made of
	[[nodiscard]] bool isGasWorld(const PlanetState& p);
	[[nodiscard]] double boilingPoint(int sea, double pressure);
	[[nodiscard]] SeaState seaState(const PlanetState& p, int sea);
	[[nodiscard]] double shownCover(const SeaState& sea);		// how much of the disc it fills now, open or frozen
	[[nodiscard]] double seaLevel(const PlanetState& p);		// the most that one sea fills now; not of molten rock and metal
	[[nodiscard]] ShownSea shownSea(const PlanetState& p);		// the open one that covers most, else one that boils, else a frozen one
	[[nodiscard]] CloudState cloudsOf(const PlanetState& p);	// none on gas worlds and asteroids
	[[nodiscard]] Scenery sceneryOf(const PlanetState& p, const CloudState& clouds, double seaFloor);
	[[nodiscard]] Scenery towards(const Scenery& from, Scenery to, double part);	// part: 0 to 1
	[[nodiscard]] double throughClouds(const CloudState& clouds);	// part of the warmth from outside that reaches the ground
	[[nodiscard]] double coreMolten(const PlanetState& p);		// 0 to 1
	[[nodiscard]] double fieldOf(const PlanetState& p);			// 0 to 1
	[[nodiscard]] double bareOf(double field);					// part of the star's wind that gets through
	[[nodiscard]] double cracksOf(const PlanetState& p);		// glowing cracks, 0 to 1
	[[nodiscard]] double volcanoes(const PlanetState& p);		// 0 to 1
	[[nodiscard]] double greenhouseOf(const PlanetState& p);	// extra warmth: 0.2 makes it 20% warmer (in K)
	[[nodiscard]] double coreWarmth(const PlanetState& p);		// K that the core adds at the surface
	[[nodiscard]] double targetCore(const PlanetState& p);		// K that its isotopes can keep up
	[[nodiscard]] std::array<double, PLACES> lifeLimits(const PlanetState& p, double warmth);	// how far life can develop now
	[[nodiscard]] double lifeMost(Form form, int place);		// the same in the best conditions; lucky planets can hold more
	[[nodiscard]] bool isAlive(const PlanetState& p);			// also when it is dormant
	[[nodiscard]] Form formOf(const PlanetState& p);			// the form that what it is made of suits best
	[[nodiscard]] double lifeChance(const PlanetState& p);		// that life of its form starts by itself where it can live; giants have their own rule
	[[nodiscard]] double peopleWait(Form form);					// how many times longer it takes until people appear
	[[nodiscard]] int seaOf(Form form);							// the sea it lives in, -1 for none
	[[nodiscard]] bool canSleep(const PlanetState& p);			// its life in the ground, where it cannot live now: not on a world for another form, nor in strong heat
	[[nodiscard]] double landCover(const PlanetState& p);		// part of the land in the colour of its life
	[[nodiscard]] double landComfort(double temperature);		// 0 to 1 for life on land
	// Air in which a mild world with a sea stays at about 288 K: nitrogen, CO2, and oxygen if there is large life.
	[[nodiscard]] std::array<double, Composition::AIRS> mildAir(double warmth, double coreWarmth, bool oxygen);

	// Makes the planet of the typical ingredients and air of a kind. Which kind it then is also depends on its
	// temperature and mass.
	void makeOf(PlanetState& p, WorldClass kind);

	// The kind of world. before: the kind until now; a temperature limit must be passed by 10 K to change it.
	// giant: of the game's type gas giant, whatever its mass.
	[[nodiscard]] WorldClass kindOf(const PlanetState& p, WorldClass before, double warmth, bool giant);

	// Three short lines about ground, sea and core, for tests and tools.
	struct Description { std::string surface, ocean, core; };
	[[nodiscard]] Description describe(const PlanetState& p);
}

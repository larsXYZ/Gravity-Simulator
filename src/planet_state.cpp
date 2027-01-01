#include "planet_state.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <initializer_list>

// Kept close to Planet-Lab's rules.js, also in order and names: a rule changed there can be found here.
// "Seconds" in comments always means seconds at timestep 10.
namespace PlanetRules
{
namespace
{
using C = Composition;

// ---------- Constants: everything there is to tune ----------

constexpr double RULES_MAX_TEMP = 20000;		// no core gets hotter, K

// Seas: one rule for all six. Melting and boiling point (K, at 100 kPa); spread: the share that covers
// 63% of the planet; hidden: the share that stays inside the planet and never shows.
struct SeaRule { int part; double melt, boil, spread, hidden; };
constexpr SeaRule SEA_RULES[SEAS] = {
	{ C::METHANE, 91, 112, 0.045, 0 },
	{ C::WATER, 273, 373, 0.045, 0 },
	{ C::SULPHUR, 388, 718, 0.10, 0.01 },
	{ C::ROCK, 1300, 6000, 0.02, 0 },
	{ C::GOLD, 1337, 6000, 0.35, 0.01 },
	{ C::IRON, 1811, 6000, 0.25, 0.35 } };
constexpr double FREEZE_FULL = 0.93;			// x melting point: all frozen below this (the poles freeze first)
constexpr double FREEZE_NONE = 1.12;			// x melting point: no ice left above this
constexpr double BOIL_WIDTH = 0.05;				// boiling happens within +-5% of the boiling point
constexpr double BOIL_PER_LN = 0.06;			// boiling point falls by 6% each time the air gets e times thinner
constexpr double MIN_PRESSURE = 0.01;			// kPa, only to keep the logarithm finite

// Greenhouse: extra warmth per kPa of N2, CO2, O2, CH4, H2
constexpr double GREENHOUSE[C::AIRS] = { 0.0004, 0.0016, 0.0004, 0.0030, 0.0008 };
constexpr double STEAM_GREENHOUSE = 0.15;		// extra warmth when a whole sea is in the sky

// Clouds (not in the lab): some over open seas, many when they boil, and very thick CO2 closes the sky.
// They shade the ground a little: a closed sky keeps out this part of the warmth from outside.
constexpr double CLOUD_SHADE = 0.03;
constexpr double CLOUDS_OPEN = 0.6, CLOUDS_VAPOUR = 1.0;	// where this sea is
constexpr double CLOUDS_CO2 = 0.8, CLOUDS_CO2_FROM = 150, CLOUDS_CO2_FULL = 450;	// kPa of it
constexpr double CLOUDS_AIR_NONE = 2, CLOUDS_AIR_GOOD = 40;	// kPa: what holds them
constexpr double CLOUDS_STEAM = 100;			// kPa that a whole boiled sea counts as for that
constexpr double CLOUDS_COOL = 700, CLOUDS_HOT = 1100;	// K at the surface: all of them, none over glowing ground

// Core
constexpr double EARTH_RADIUS = 2.6;			// of a planet with mass 2.2
constexpr double CORE_TIME = 17 * SECOND;		// e-folding time of core heat at radius 1; grows with radius^2
constexpr double ISOTOPE_HEAT = 2.0e6;			// K of core heat per share of isotopes, for small amounts
constexpr double CORE_LIMIT = 20000;			// K, the most that isotopes can add
constexpr double CORE_WARMTH = 60;				// K that a core of 10,000 K adds at the surface (4th power)
constexpr double CORE_SOLID = 2000;				// K: solid below
constexpr double CORE_MOLTEN = 3200;			// K: all molten above
constexpr double ISOTOPE_LIFE = 43 * 3600 * SECOND; // e-folding time: half of them are gone after 30 hours

// Magnetic field
constexpr double FIELD_IRON = 0.15;				// share of iron that is plenty for a field
constexpr double FIELD_MASS = 0.10;				// at this mass the field has half its full strength
// The part of the star's wind that a field stops: nothing below the first, everything above the second.
constexpr double SHIELD_FROM = 0.05, SHIELD_FULL = 0.25;

// The star against the air
constexpr double STRIP_TIME = 45 * SECOND;		// e-folding time of the air of an Earth without a field
constexpr double EARTH_WARMTH = 280;			// K, the warmth of Earth's place
constexpr double WIND_START = 0.4;				// in Earth warmths: further out the star does nothing to the air
constexpr double STRIP_WEIGHT[C::AIRS] = { 1, 1, 1, 1.5, 4 }; // light gases go faster

// Volcanoes and the circle of CO2
constexpr double VOLCANO_COLD = 2500, VOLCANO_HOT = 4500; // K core heat: none, full activity
constexpr double VOLCANO_CO2 = 0.06 / SECOND;	// kPa per time at full activity
constexpr double VOLCANO_N2 = 0.02 / SECOND;	// the same for nitrogen, stops at N2_FULL
constexpr double N2_FULL = 80;					// kPa
constexpr double MAX_AIR = 600;					// kPa: volcanoes stop there
constexpr double RAIN_CO2 = 0.03 / SECOND;		// part of the CO2 that warm rain washes into the rock per time
constexpr double RAIN_COLD = 280, RAIN_WARM = 310; // K: no washing below, full above. This is the thermostat.

// Things lost for good
constexpr double WATER_LOSS = 1 / (40 * SECOND); // part of the steam lost per time, at Earth's distance
constexpr double WATER_BARE = 2;				// x WATER_LOSS: open sea without a field, and ice when the air is thin too
constexpr double THIN_AIR = 40;					// kPa: ice is safe from the star above this
constexpr double METHANE_LOSS = 1 / (60 * SECOND); // sunlight breaks methane gas
constexpr double METHANE_AIR = 12;				// kPa of methane above a full methane sea
constexpr double METHANE_TIME = 15 * SECOND;	// how fast the air fills with it, or falls back

// Life in each place. grow, wither: e-folding times towards what the place can hold. burnTime: how fast heat kills it.
// hit: K of heating from a hit that leaves 1/e.
struct LifeRule { double grow, wither, burnTime, hit; };
constexpr LifeRule LIFE[PLACES] = {
	{ 40 * SECOND, 60 * SECOND, 8 * SECOND, 1500 },
	{ 60 * SECOND, 20 * SECOND, 3 * SECOND, 150 },
	{ 60 * SECOND, 30 * SECOND, 3 * SECOND, 300 },
	{ 80 * SECOND, 15 * SECOND, 2 * SECOND, 60 },
	{ 60 * SECOND, 15 * SECOND, 3 * SECOND, 100 } };
// Forms of life: everything in which they differ. Temperatures in K.
struct FormRule
{
	int sea, part;								// the sea it lives in, and the ingredient that its ground needs; NOTHING: it needs none
	bool breathes;								// on land it turns CO2 into oxygen, and only becomes large with oxygen
	std::array<double, PLACES> most;			// what the best conditions lead to; 0: never lives there
	std::array<double, PLACES> burn;			// surface temperature where life starts to be burnt, all of it 300 K higher
	double landCold, landCool, landWarm, landHot;			// none, best, best, none
	double groundCold, groundCool, groundWarm, groundHot;	// the same; a warm core also keeps out the cold
	double seaWarm, seaHot;						// best, none
	double airNone, airGood;					// kPa on land: none, best
	double chance;								// that it starts by itself where it can live
	double poorChance, poorMost;				// the same and the most in any place, on worlds of iron or carbon
	double pace;								// how fast it starts, grows and spreads
	double wait;								// how many times longer it takes until people appear
};
constexpr int NOTHING = -1;
constexpr FormRule FORM_RULES[FORMS] = {
	{ SEA_WATER, C::WATER, true, { 0.9, 3.0, 1.8, 3.0, 0.9 }, { 700, 380, 380, 345, 700 },
		252, 278, 313, 345, 235, 265, 380, 500, 340, 375, 3, 25, 0.5, 0.2, 1.8, 1, 1 },
	{ SEA_METHANE, C::METHANE, false, { 0.9, 3.0, 1.8, 3.0, 0 }, { 700, 130, 130, 125, 0 },
		82, 90, 113, 125, 55, 75, 125, 160, 118, 128, 3, 25, 0.3, 0.3, 3, 0.5, 3 },
	{ SEA_SULPHUR, C::SULPHUR, false, { 0.9, 3.0, 0, 3.0, 0 }, { 900, 640, 640, 560, 0 },
		350, 385, 490, 560, 320, 360, 620, 760, 560, 640, 0.02, 0.3, 0.3, 0.3, 3, 1, 3 },
	{ NOTHING, NOTHING, false, { 0.9, 0, 0, 3.0, 0 }, { 1100, 0, 0, 800, 0 },
		120, 180, 600, 800, 60, 120, 900, 1100, 0, 1, -2, -1, 0.1, 0.1, 3, 0.5, 10 } };
// Which form suits a world: nothing at the first share, all of it at the second, where its kind begins (kindOf).
constexpr double RARE_FROM = 0.20, RARE_FULL = 0.25;			// gold or gems
constexpr double DIAMOND_FROM = 0.55, DIAMOND_FULL = 0.6;		// carbon
constexpr double SULPHUR_FROM = 0.06, SULPHUR_FULL = 0.08;
constexpr double METHANE_FROM = 0.02, METHANE_FULL = 0.03;
constexpr double METHANE_COLD = 120, METHANE_WARM = 130;		// K: warmer worlds have lost their methane sea
constexpr double POOR_IRON_FROM = 0.45, POOR_IRON_FULL = 0.5, POOR_CARBON_FROM = 0.25, POOR_CARBON_FULL = 0.3;
// Asteroids: rare life, only in the ground, in the light of a star also where worlds are frozen
constexpr double ASTEROID_FULL = 4.5;				// mass; from here to ASTEROID_LIMIT they become worlds
constexpr double ASTEROID_CHANCE = 0.1;
constexpr double ASTEROID_COLD = 45, ASTEROID_COOL = 60;		// K
constexpr double LIFE_START = 30 * SECOND;		// good conditions needed until the first life is there (the lab: 12)
constexpr double LIFE_SPREAD = 0.5;				// a place gives life to its neighbours from here on
// Lucky planets hold more than usual
constexpr double LUCKY = 0.85;					// above: large life under the ice, multicellular life in the atmosphere
constexpr double LUCKY_ICE = 3.0, LUCKY_SKY = 1.6; // the "most" of these
constexpr double LUCKY_GIANT = 0.6;				// above: a giant can have life in its atmosphere
constexpr double LAND_DARK = 1.5;				// most on land without a star
constexpr double LAND_NO_O2 = 1.8;				// most on land without oxygen: large life needs it
constexpr double O2_NONE = 1, O2_GOOD = 6;		// kPa
// What each place needs. Pairs: nothing at the first, best at the second.
constexpr double LAND_FULL = 0.93, LAND_DROWNED = 0.99; // part of the planet under the sea: land enough, no land
constexpr double SEA_GOOD = 0.12;				// part of the planet under open water that is enough
constexpr double ICE_THIN = 0.1, ICE_COVER = 0.3; // part of the planet under a frozen sea: too little water for a hidden sea, enough
constexpr double ICE_SOME = 0.6, ICE_CLOSED = 0.9; // frozen part of that sea
constexpr double GROUND_DRY = 0.0005, GROUND_WET = 0.003; // share of water, or of what else the form lives with
constexpr double CORE_COOL = 1500, CORE_WARM = 2500; // K of core heat that warms the ground and the sea under the ice
constexpr double SKY_AIR_NONE = 110, SKY_AIR_GOOD = 250; // kPa
constexpr double SKY_COLD = 230, SKY_COOL = 260, SKY_WARM = 350, SKY_HOT = 420; // K high up, above the warm air
constexpr double GIANT_DRY = 0.003, GIANT_WET = 0.02; // share of water in a giant
constexpr double GIANT_WARM = 350, GIANT_HOT = 500; // K
// What life on land does
constexpr double BREATHE_IN = 1 / (50 * SECOND);  // CO2 to O2 by a planet whose land is covered
constexpr double BREATHE_OUT = 1 / (120 * SECOND); // O2 back to CO2: breathing, rust, rot and fire
constexpr double LIGHT_DRIFT = 1 / (600 * SECOND); // how fast the colour of the land follows a changed star
constexpr double USUAL_LIGHT = 5700;			// K, when a star warms the planet but its light is not known

// The kind "Radioactive world": the isotopes give more warmth than any star, and at least this
constexpr double RADIOACTIVE_WARMTH = 30;		// K

// Hits
constexpr double HIT_CORE = 1.0;				// part of the surface heating that the core gets too
constexpr double IRON_SINKS = 60000;			// K of core heat per share of new iron: it falls to the middle
constexpr double HIT_AIR_LOSS = 2.5;			// part of the air blown away per (hitting mass / planet mass)
constexpr double HIT_AIR_BROUGHT = 300;			// kPa per share of new ice (water, methane, carbon) that turns to air

// The air of a mild world, for planets that start with life or are to become habitable
constexpr double MILD_TEMP = 288;				// K
constexpr double MILD_N2 = 78;					// kPa
constexpr double MILD_LEAST = 1, MILD_O2 = 25, MILD_MOST = 450; // CO2 and oxygen together: least, least with oxygen, most

// ---------- Small helpers ----------

constexpr double ramp(double v, double from, double to) { return std::clamp((v - from) / (to - from), 0.0, 1.0); }
constexpr double smooth(double v, double from, double to) { const double t = ramp(v, from, to); return t * t * (3 - 2 * t); }
// Exact solution of dx/dt = source - rate * x
double settle(double x, double source, double rate, double dt)
{
	if (x == 0.0 && source == 0.0) return 0.0;
	if (rate * dt < 1e-9) return x + source * dt;
	const double end = source / rate;
	return end + (x - end) * std::exp(-rate * dt);
}

SeaState seaAt(const PlanetState& p, int sea, double pressure)
{
	const SeaRule& s = SEA_RULES[sea];
	SeaState state;
	state.cover = isGasWorld(p) ? 0 : 1 - std::exp(-std::max(0.0, p.made.body[s.part] - s.hidden) / s.spread);
	const double boil = boilingPoint(sea, pressure);
	state.vapour = smooth(p.surface, boil * (1 - BOIL_WIDTH), boil * (1 + BOIL_WIDTH));
	state.frozen = (1 - state.vapour) * (1 - ramp(p.surface, s.melt * FREEZE_FULL, s.melt * FREEZE_NONE));
	state.open = 1 - state.vapour - state.frozen;
	return state;
}

// For an update: what does not exist needs no work
SeaState seaIfAny(const PlanetState& p, int sea, double pressure)
{
	return p.made.body[SEA_RULES[sea].part] > 0.0 ? seaAt(p, sea, pressure) : SeaState{};
}

double greenhouse(const PlanetState& p, const SeaState& water)
{
	double sum = STEAM_GREENHOUSE * water.cover * water.vapour;
	for (int i = 0; i < C::AIRS; ++i) sum += GREENHOUSE[i] * p.made.air[i];
	return sum;
}

double warmthOfCore(double core) { const double c = core / 10000; return CORE_WARMTH * c * c * c * c; }

// Strength of the star's wind on the air: 1 at Earth's distance, more when close
double windOf(double warmth) { const double w = warmth / EARTH_WARMTH; return w * w * smooth(w, WIND_START, 1); }

// What the planet is like at the start of an update
struct Look
{
	double pressure, surface, field, fires, wind;
	SeaState water, methane;
	bool gasWorld;
};
Look lookAt(const PlanetState& p, double warmth)
{
	const double pressure = p.made.pressure();
	return { pressure, p.surface, fieldOf(p), volcanoes(p), windOf(warmth),
		seaIfAny(p, SEA_WATER, pressure), seaIfAny(p, SEA_METHANE, pressure), isGasWorld(p) };
}

// How much of an asteroid it is, 0 to 1
double asteroidPart(const PlanetState& p) { return p.mass >= ASTEROID_LIMIT ? 0 : 1 - smooth(p.mass, ASTEROID_FULL, ASTEROID_LIMIT); }
// How much of a world of iron or carbon it is, 0 to 1
double poorPart(const PlanetState& p)
{
	if (p.made.body[C::IRON] <= POOR_IRON_FROM && p.made.body[C::CARBON] <= POOR_CARBON_FROM) return 0;
	return std::max(smooth(p.made.body[C::IRON], POOR_IRON_FROM, POOR_IRON_FULL), smooth(p.made.body[C::CARBON], POOR_CARBON_FROM, POOR_CARBON_FULL));
}
double between(double a, double b, double part) { return a + (b - a) * part; }

// How well what it is made of suits each form, together 1
std::array<double, FORMS> suitsOf(const PlanetState& p)
{
	const auto& s = p.made.body;
	if (s[C::GOLD] <= RARE_FROM && s[C::GEMS] <= RARE_FROM && s[C::CARBON] <= DIAMOND_FROM && s[C::SULPHUR] <= SULPHUR_FROM && s[C::METHANE] <= METHANE_FROM)
		return { 1 };	// most worlds
	std::array<double, FORMS> suits{};
	double left = 1;
	const auto take = [&](Form form, double part) { suits[form] = left * part; left -= suits[form]; };
	take(EXOTIC_LIFE, std::max({ smooth(s[C::GOLD], RARE_FROM, RARE_FULL), smooth(s[C::GEMS], RARE_FROM, RARE_FULL), smooth(s[C::CARBON], DIAMOND_FROM, DIAMOND_FULL) }));
	take(SULPHUR_LIFE, smooth(s[C::SULPHUR], SULPHUR_FROM, SULPHUR_FULL));
	take(METHANE_LIFE, smooth(s[C::METHANE], METHANE_FROM, METHANE_FULL) * (1 - smooth(p.surface, METHANE_COLD, METHANE_WARM)));
	suits[CARBON_LIFE] = left;
	return suits;
}

double comfort(const FormRule& form, double t)
{
	return t < form.landCool ? smooth(t, form.landCold, form.landCool) : 1 - smooth(t, form.landWarm, form.landHot);
}

std::array<double, PLACES> limitsWith(const PlanetState& p, double warmth, double pressure, const SeaState& water)
{
	std::array<double, PLACES> limits{};
	const FormRule& form = FORM_RULES[p.form];
	const double t = p.surface;
	const double core = smooth(p.core, CORE_COOL, CORE_WARM);
	const bool lucky = p.luck > LUCKY;
	const double skyMost = lucky && form.most[SKY] > 0 ? LUCKY_SKY : form.most[SKY];
	if (isGasWorld(p))					// no ground and no sea, only the atmosphere, warmed from below
	{
		if (p.luck > LUCKY_GIANT) limits[SKY] = skyMost * smooth(p.made.body[C::WATER], GIANT_DRY, GIANT_WET) * core * (1 - smooth(t, GIANT_WARM, GIANT_HOT));
		return limits;
	}
	const double wet = form.part == NOTHING ? 1 : p.made.body[form.part], suits = suitsOf(p)[p.form];
	if (wet <= 0.0 || suits <= 0.0)
		return limits;
	const SeaState its = form.sea == SEA_WATER ? water : form.sea == NOTHING ? SeaState{} : seaIfAny(p, form.sea, pressure);
	const double sea = form.sea == NOTHING ? 1 : smooth(its.cover * its.open, 0, SEA_GOOD);
	limits[GROUND] = form.most[GROUND] * smooth(wet, GROUND_DRY, GROUND_WET)
		* std::max({ smooth(t, form.groundCold, form.groundCool), core, asteroidPart(p) * smooth(t, ASTEROID_COLD, ASTEROID_COOL) }) * (1 - smooth(t, form.groundWarm, form.groundHot));
	limits[OCEAN] = form.most[OCEAN] * sea * (1 - smooth(t, form.seaWarm, form.seaHot));
	limits[UNDER_ICE] = (lucky && form.most[UNDER_ICE] > 0 ? LUCKY_ICE : form.most[UNDER_ICE]) * smooth(its.cover, ICE_THIN, ICE_COVER) * smooth(its.frozen, ICE_SOME, ICE_CLOSED) * core;
	double most = form.breathes ? LAND_NO_O2 + (form.most[LAND] - LAND_NO_O2) * smooth(p.made.air[C::O2], O2_NONE, O2_GOOD) : form.most[LAND];
	if (!(warmth > 0)) most = std::min(most, LAND_DARK);
	const double drowned = std::max(its.cover, water.cover * (1 - water.frozen));	// ice is ground for a form that does not live in water
	limits[LAND] = most * sea * comfort(form, t) * smooth(pressure, form.airNone, form.airGood) * (1 - smooth(drowned, LAND_FULL, LAND_DROWNED));
	const double high = t / (1 + greenhouse(p, water)); // the clouds are cooler than the ground
	limits[SKY] = skyMost * smooth(water.cover * (1 - water.frozen), 0, SEA_GOOD) * smooth(pressure, SKY_AIR_NONE, SKY_AIR_GOOD)
		* smooth(high, SKY_COLD, SKY_COOL) * (1 - smooth(high, SKY_WARM, SKY_HOT));
	const double top = between(3, form.poorMost, poorPart(p));
	for (double& limit : limits) limit = std::min(limit, top) * suits;
	if (p.mass < ASTEROID_LIMIT) limits[OCEAN] = limits[UNDER_ICE] = limits[LAND] = limits[SKY] = 0;
	return limits;
}

// Where life can come from to each place
bool spreadsTo(int place, const std::array<double, PLACES>& life, bool needsSea)
{
	const auto has = [&life](int from) { return life[from] >= LIFE_SPREAD; };
	switch (place)
	{
	case GROUND: return has(OCEAN) || has(UNDER_ICE);
	case OCEAN: return has(GROUND) || has(UNDER_ICE) || has(LAND) || has(SKY);
	case UNDER_ICE: return has(GROUND) || has(OCEAN) || has(LAND);
	case LAND: return has(OCEAN) || has(UNDER_ICE) || (!needsSea && has(GROUND));
	default: return has(OCEAN);
	}
}

// Everything after the surface temperature
void updateRest(PlanetState& p, const Look& look, double warmth, double dt, double light, double lifeRate)
{
	auto& air = p.made.air;
	auto& parts = p.made.body;
	const double radius = radiusOf(p), size = sizeOf(p);
	const double coreRate = 1 / (CORE_TIME * radius * radius);
	p.core = std::min(RULES_MAX_TEMP, settle(p.core, targetCore(p) * coreRate, coreRate, dt));
	if (parts[C::ISOTOPES] > 0.0)
	{
		const double decayed = -parts[C::ISOTOPES] * std::expm1(-dt / ISOTOPE_LIFE);
		parts[C::ISOTOPES] -= decayed;
		parts[C::ROCK] += decayed;
	}

	// 2. The star takes air. A field stops nearly all of it; big worlds hold on better.
	const double bare = bareOf(look.field);
	const double strip = look.gasWorld ? 0 : look.wind * bare / (STRIP_TIME * size * size);
	// 3. Volcanoes give CO2 and nitrogen, warm rain takes CO2 back.
	const double room = std::max(0.0, 1 - look.pressure / MAX_AIR);
	const double washing = RAIN_CO2 * look.water.cover * look.water.open * smooth(look.surface, RAIN_COLD, RAIN_WARM);
	air[C::N2] = settle(air[C::N2], VOLCANO_N2 * look.fires * room * std::max(0.0, 1 - air[C::N2] / N2_FULL), strip * STRIP_WEIGHT[C::N2], dt);
	air[C::CO2] = settle(air[C::CO2], VOLCANO_CO2 * look.fires * room, strip * STRIP_WEIGHT[C::CO2] + washing, dt);
	air[C::O2] = settle(air[C::O2], 0, strip * STRIP_WEIGHT[C::O2], dt);
	air[C::H2] = settle(air[C::H2], 0, strip * STRIP_WEIGHT[C::H2], dt);
	// Methane rises from its sea and falls back.
	if (!look.gasWorld)
		air[C::CH4] = settle(air[C::CH4], METHANE_AIR * look.methane.cover * (1 - look.methane.frozen) / METHANE_TIME, 1 / METHANE_TIME + strip * STRIP_WEIGHT[C::CH4], dt);

	// 4. Lost for good. Steam and unprotected seas: the hydrogen escapes, the oxygen rusts the rock.
	if (parts[C::WATER] > 0.0 && look.wind > 0.0 && !look.gasWorld)
	{
		const double loss = WATER_LOSS * look.wind * (look.water.vapour + WATER_BARE * bare * (look.water.open + look.water.frozen * (1 - smooth(look.pressure, 0, THIN_AIR))));
		const double dried = parts[C::WATER] * (1 - std::exp(-loss * dt));
		parts[C::WATER] -= dried;
		parts[C::ROCK] += dried;
	}
	// Methane gas in sunlight: the hydrogen escapes, the carbon stays as soot.
	if (parts[C::METHANE] > 0.0 && look.wind > 0.0 && !look.gasWorld)
	{
		const double broken = parts[C::METHANE] * (1 - std::exp(-METHANE_LOSS * look.wind * look.methane.vapour * dt));
		parts[C::METHANE] -= broken;
		parts[C::CARBON] += broken;
	}

	// 5. Life
	updateLife(p, warmth, dt, light, lifeRate);

	// 6. Life on land turns CO2 into O2; breathing, rust, rot and fire turn it back. Together they stay the same.
	const double both = air[C::CO2] + air[C::O2], into = FORM_RULES[p.form].breathes ? BREATHE_IN * landCover(p) : 0.0;
	air[C::O2] = std::clamp(settle(air[C::O2], both * into, into + BREATHE_OUT, dt), 0.0, both);
	air[C::CO2] = both - air[C::O2];
}
}

// ---------- Worked out from the state ----------

double radiusOf(const PlanetState& p) { return std::cbrt(p.mass) / (p.mass < TERRESTRIALLIMIT || !isGasWorld(p) ? smallDensity(p.mass, p.made) : 0.3); }
double sizeOf(const PlanetState& p) { const double r = std::cbrt(p.mass) / (p.mass < TERRESTRIALLIMIT || !isGasWorld(p) ? EARTH_DENSITY : 0.3); return 2 * r / (r + EARTH_RADIUS); }
bool isGasWorld(const PlanetState& p) { return p.made.body[C::GAS] >= GAS_WORLD; }

double boilingPoint(int sea, double pressure)
{
	return SEA_RULES[sea].boil * (1 + BOIL_PER_LN * std::log(std::max(pressure, MIN_PRESSURE) / 100));
}

SeaState seaState(const PlanetState& p, int sea) { return seaAt(p, sea, p.made.pressure()); }
double shownCover(const SeaState& sea) { return sea.cover * (1 - sea.vapour); }
double seaLevel(const PlanetState& p)
{
	const double pressure = p.made.pressure();
	return std::max({ shownCover(seaIfAny(p, SEA_WATER, pressure)), shownCover(seaIfAny(p, SEA_METHANE, pressure)), shownCover(seaIfAny(p, SEA_SULPHUR, pressure)) });
}

CloudState cloudsOf(const PlanetState& p)
{
	if (p.mass < ASTEROID_LIMIT || p.surface >= CLOUDS_HOT || isGasWorld(p)) return {};
	const double pressure = p.made.pressure();
	double steam = 0;
	const auto over = [&](int sea) {
		const SeaState s = seaIfAny(p, sea, pressure);
		steam += s.cover * s.vapour;
		return s.cover * (CLOUDS_OPEN * s.open + CLOUDS_VAPOUR * s.vapour);
	};
	const double water = over(SEA_WATER), methane = over(SEA_METHANE), sulphur = over(SEA_SULPHUR);
	const double co2 = CLOUDS_CO2 * smooth(p.made.air[C::CO2], CLOUDS_CO2_FROM, CLOUDS_CO2_FULL);
	const double all = water + methane + sulphur + co2;
	if (!(all > 0.0)) return {};
	return { smooth(pressure + CLOUDS_STEAM * steam, CLOUDS_AIR_NONE, CLOUDS_AIR_GOOD) * (1 - smooth(p.surface, CLOUDS_COOL, CLOUDS_HOT)) * std::min(1.0, all),
		methane / all, sulphur / all, co2 / all };
}

Scenery sceneryOf(const PlanetState& p, const CloudState& clouds, double seaFloor)
{
	const double pressure = p.made.pressure();
	Scenery s{ clouds, seaIfAny(p, SEA_WATER, pressure), seaIfAny(p, SEA_METHANE, pressure), seaIfAny(p, SEA_SULPHUR, pressure), p.made.air, p.surface, seaFloor, landCover(p) };
	s.floor = std::max({ seaFloor, shownCover(s.water), shownCover(s.methane), shownCover(s.sulphur) });
	return s;
}

Scenery towards(const Scenery& from, Scenery to, double part)
{
	// What comes or goes does not change its kind: clouds of methane do not turn white while they fade.
	Scenery start = from;
	const auto keepKind = [](auto& a, auto& b) {
		if (a.cover <= 0.0) { const auto kind = b; a = kind; a.cover = 0.0; }
		else if (b.cover <= 0.0) { const auto kind = a; b = kind; b.cover = 0.0; }
	};
	keepKind(start.clouds, to.clouds);
	keepKind(start.water, to.water);
	keepKind(start.methane, to.methane);
	keepKind(start.sulphur, to.sulphur);

	using Numbers = std::array<double, sizeof(Scenery) / sizeof(double)>;
	const auto a = std::bit_cast<Numbers>(start);
	auto b = std::bit_cast<Numbers>(to);
	for (std::size_t i = 0; i < b.size(); ++i)
		if (std::abs(a[i] - b[i]) > 1e-4) // or it is there
			b[i] = a[i] + (b[i] - a[i]) * part;
	return std::bit_cast<Scenery>(b);
}

double throughClouds(const CloudState& clouds) { return 1 - CLOUD_SHADE * clouds.cover; }

double coreMolten(const PlanetState& p) { return smooth(p.core, CORE_SOLID, CORE_MOLTEN); }
double fieldOf(const PlanetState& p)
{
	return coreMolten(p) * smooth(p.made.body[C::IRON] + p.made.body[C::GAS], 0, FIELD_IRON) * p.mass / (p.mass + FIELD_MASS);
}
double bareOf(double field) { return 1 - smooth(field, SHIELD_FROM, SHIELD_FULL); }

double cracksOf(const PlanetState& p)
{
	if (isGasWorld(p)) return 0;
	const SeaState water = seaState(p, SEA_WATER), methane = seaState(p, SEA_METHANE);
	const double icy = std::max({ water.cover * water.frozen, methane.cover * methane.frozen, p.made.body[C::SULPHUR] > 0.05 ? 1.0 : 0.0 });
	return std::max(smooth(p.surface, 750, 1100) * (1 - smooth(seaState(p, SEA_ROCK).open, 0.5, 1)),
		0.95 * smooth(p.core, 7500, 11500) * (0.35 + 0.65 * icy));
}
double volcanoes(const PlanetState& p) { return isGasWorld(p) ? 0 : smooth(p.core, VOLCANO_COLD, VOLCANO_HOT); }

double greenhouseOf(const PlanetState& p) { return greenhouse(p, seaIfAny(p, SEA_WATER, p.made.pressure())); }
double coreWarmth(const PlanetState& p) { return warmthOfCore(p.core); }
double targetCore(const PlanetState& p)
{
	const double isotopes = p.made.body[C::ISOTOPES];
	return isotopes > 0.0 ? p.surface - CORE_LIMIT * std::expm1(-ISOTOPE_HEAT * isotopes * sizeOf(p) / CORE_LIMIT) : p.surface;
}

double landComfort(double t) { return comfort(FORM_RULES[CARBON_LIFE], t); }
double lifeMost(Form form, int place) { return FORM_RULES[form].most[place]; }
double peopleWait(Form form) { return FORM_RULES[form].wait; }
int seaOf(Form form) { return FORM_RULES[form].sea; }
bool isAlive(const PlanetState& p) { return std::any_of(p.life.begin(), p.life.end(), [](double v) { return v >= SINGLE; }); }
Form formOf(const PlanetState& p)
{
	if (isGasWorld(p)) return CARBON_LIFE;
	const auto suits = suitsOf(p);
	return static_cast<Form>(std::max_element(suits.begin(), suits.end()) - suits.begin());
}
bool canSleep(const PlanetState& p) { return !isGasWorld(p) && p.surface <= FORM_RULES[p.form].burn[GROUND] && p.form == formOf(p); }
double lifeChance(const PlanetState& p)
{
	const FormRule& form = FORM_RULES[p.form];
	return between(between(form.chance, form.poorChance, poorPart(p)), ASTEROID_CHANCE, asteroidPart(p));
}
double landCover(const PlanetState& p) { return std::clamp(p.life[LAND] / MULTI, 0.0, 1.0); }

std::array<double, PLACES> lifeLimits(const PlanetState& p, double warmth)
{
	return limitsWith(p, warmth, p.made.pressure(), seaState(p, SEA_WATER));
}

std::array<double, Composition::AIRS> mildAir(double warmth, double ownWarmth, bool oxygen)
{
	std::array<double, C::AIRS> air{};
	air[C::N2] = MILD_N2;
	// Life on land keeps this part of the oxygen and CO2 as oxygen: from here on the air stays as it is.
	const double breathed = oxygen ? BREATHE_IN / (BREATHE_IN + BREATHE_OUT) : 0.0;
	const double each = breathed * GREENHOUSE[C::O2] + (1 - breathed) * GREENHOUSE[C::CO2];
	const double wanted = MILD_TEMP / std::max(warmth + ownWarmth, 1.0) - 1 - GREENHOUSE[C::N2] * MILD_N2;
	const double both = std::clamp(wanted / each, oxygen ? MILD_O2 : MILD_LEAST, MILD_MOST);
	air[C::O2] = breathed * both;
	air[C::CO2] = both - air[C::O2];
	return air;
}

// ---------- One update ----------

void updateLife(PlanetState& p, double warmth, double dt, double light, double lifeRate)
{
	const bool alive = isAlive(p), gasWorld = isGasWorld(p);
	if (!alive) p.form = formOf(p);
	const FormRule& form = FORM_RULES[p.form];
	const double rate = lifeRate * form.pace;
	const double pressure = p.made.pressure();
	const auto limits = limitsWith(p, warmth, pressure, seaIfAny(p, SEA_WATER, pressure));
	const auto before = p.life;
	const double none = std::max({ limits[GROUND], limits[OCEAN], limits[UNDER_ICE], limits[LAND], limits[SKY],
		before[GROUND], before[OCEAN], before[UNDER_ICE], before[LAND], before[SKY] });
	const double starlight = warmth > 0 ? (light > 0 ? light : USUAL_LIGHT) : 0;
	if (none <= 0.0)					// nothing lives and nothing can
	{
		p.light = starlight;
		return;
	}

	// The sea freezes over or opens: what lives in it stays in the same water
	p.life[UNDER_ICE] = std::max(before[UNDER_ICE], std::min(before[OCEAN], limits[UNDER_ICE]));
	p.life[OCEAN] = std::max(before[OCEAN], std::min(before[UNDER_ICE], limits[OCEAN]));
	// Without any life: the place where it can start, the one with the best conditions
	int start = -1;
	if (!alive && (gasWorld || p.luck > 1 - lifeChance(p)))
	{
		start = gasWorld ? SKY : OCEAN;
		if (limits[UNDER_ICE] > limits[start]) start = UNDER_ICE;
		if (limits[GROUND] > limits[start]) start = GROUND;
	}
	for (int i = 0; i < PLACES; ++i)
	{
		const double v = p.life[i], limit = limits[i];
		const LifeRule& place = LIFE[i];
		if (limit > v)
		{
			if (v >= SINGLE || spreadsTo(i, before, form.sea != NOTHING))
				p.life[i] = std::min(limit, settle(v, limit * rate / place.grow, rate / place.grow, dt));
			else if (i == start && limit > 2 * SINGLE)
				p.life[i] = std::min(limit, v + SINGLE * std::min(1.0, limit / form.most[i]) * rate * dt / LIFE_START);
		}
		else if (v > 0.0)
		{
			const double wither = 1 / place.wither + smooth(p.surface, form.burn[i], form.burn[i] + 300) / place.burnTime;
			// Life in the ground only falls asleep when it is too cold, dry or airless
			const double asleep = i == GROUND && v >= SINGLE && canSleep(p) ? std::max(0.0, std::min(v, SLEEPING) - limit) / place.wither : 0.0;
			p.life[i] = settle(v, limit * wither + asleep, wither, dt);
		}
		p.life[i] = p.life[i] < 0.001 && limit < SINGLE ? 0 : std::min(p.life[i], 3.0);
	}
	// The colour of the land is decided when life takes hold there, then remembered
	if (before[LAND] < SINGLE) p.light = starlight;
	else p.light = settle(p.light, starlight * LIGHT_DRIFT, LIGHT_DRIFT, dt);
}

void update(PlanetState& p, double warmth, double dt, double light, double lifeRate)
{
	if (!(dt > 0) || !(p.mass > 0)) return;
	const Look look = lookAt(p, warmth);
	// 1. Heat. The surface is fast (seconds), the core slow (minutes); big planets are slower in both.
	const double radius = radiusOf(p), cooling = SBconst * radius * radius / p.mass;
	const double target = std::min(RULES_MAX_TEMP, (warmth * throughClouds(cloudsOf(p)) + coreWarmth(p)) * (1 + greenhouse(p, look.water)));
	p.surface = std::min(RULES_MAX_TEMP, settle(p.surface, target * cooling, cooling, dt));
	updateRest(p, look, warmth, dt, light, lifeRate);
}

void updateInside(PlanetState& p, double warmth, double dt, double light, double lifeRate)
{
	if (!(dt > 0) || !(p.mass > 0)) return;
	updateRest(p, lookAt(p, warmth), warmth, dt, light, lifeRate);
}

// ---------- Hits ----------

void burnLife(PlanetState& p, double heating)
{
	for (int i = 0; i < PLACES; ++i) p.life[i] *= std::exp(-std::max(0.0, heating) / LIFE[i].hit);
}

double groundLifeAfter(const PlanetState& p, double heating)
{
	return p.life[GROUND] * std::exp(-std::max(0.0, heating) / LIFE[GROUND].hit) >= SINGLE ? SLEEPING : 0.0;
}

void loseAir(PlanetState& p, double part)
{
	const double kept = std::exp(-HIT_AIR_LOSS * part);
	for (double& gas : p.made.air) gas *= kept;
}

bool strike(PlanetState& p, const PlanetState& hitter, double part, double heating)
{
	const auto& other = hitter.made;
	const double ice = part * (other.body[C::WATER] + other.body[C::METHANE] + other.body[C::CARBON]);
	for (int i = 0; i < C::PARTS; ++i)
		p.made.body[i] = p.made.body[i] * (1 - part) + other.body[i] * part;
	// Two hot cores become one. A colder one does not cool: it is small, or its heat is not known.
	p.core = std::min(RULES_MAX_TEMP, p.core + part * std::max(0.0, hitter.core - p.core)
		+ HIT_CORE * heating + IRON_SINKS * part * other.body[C::IRON]);
	burnLife(p, heating);
	for (int i = 0; i < C::AIRS; ++i) p.made.air[i] += part * other.air[i];
	loseAir(p, part);
	p.made.air[C::N2] += HIT_AIR_BROUGHT * ice * 0.5;
	p.made.air[C::CO2] += HIT_AIR_BROUGHT * ice * 0.5;

	// The life in its ground is now in the ground of the planet, if that is a world for its form
	const double brought = groundLifeAfter(hitter, heating);
	const bool alive = isAlive(p);
	if (brought <= 0.0 || isGasWorld(p) || hitter.form != formOf(p) || (alive && p.form != hitter.form))
		return false;
	if (!alive) p.life = {};
	p.form = hitter.form;
	p.life[GROUND] = std::max(p.life[GROUND], brought);
	return !alive;
}

void hit(PlanetState& p, const PlanetState& hitter, double speed)
{
	const double total = p.mass + hitter.mass, part = hitter.mass / total;
	const double heating = COLLISION_HEAT_MULTIPLIER * speed * speed * part;
	strike(p, hitter, part, heating);
	p.mass = total;
	p.surface = std::min(RULES_MAX_TEMP, p.surface + heating);
}

// ---------- Words ----------

void makeOf(PlanetState& p, WorldClass kind)
{
	p.made = typicalComposition(kind);
	if (kind == WorldClass::Rock)
		p.made.air = {}; // most have none, and with air it is a desert
	if (kind == WorldClass::Radioactive)
		p.core = targetCore(p);
}

WorldClass kindOf(const PlanetState& p, WorldClass before, double warmth, bool giant)
{
	using enum WorldClass;
	constexpr double MARGIN = 10;		// K
	const auto& s = p.made.body;
	const double t = p.surface, pressure = p.made.pressure();
	const auto was = [before](std::initializer_list<WorldClass> kinds) {
		return std::find(kinds.begin(), kinds.end(), before) != kinds.end();
	};
	const auto hotter = [t, before](double limit, bool wasHotter) {
		return t > limit + (before == None ? 0 : wasHotter ? -MARGIN : MARGIN);
	};
	if (s[C::GOLD] >= 0.25) return Gold;
	if (s[C::GEMS] >= 0.25) return Ruby;
	if (s[C::CARBON] >= 0.6) return Diamond;
	if (isGasWorld(p))
	{
		if (!giant) return GasDwarf;
		if (s[C::WATER] > s[C::GAS]) return NeptuneLike;
		if (hotter(800, was({ HotGiant }))) return HotGiant;
		return p.mass > TERRESTRIALLIMIT + 0.66 * (BROWNDWARFLIMIT - TERRESTRIALLIMIT) ? SuperJupiter : JupiterLike;
	}
	if (p.mass >= TERRESTRIALLIMIT) return MegaEarth;
	if (hotter(1300, was({ Lava }))) return Lava;
	if (p.mass < ASTEROID_LIMIT)
	{
		if (s[C::WATER] >= 0.4) return IcyAsteroid;
		if (s[C::IRON] >= 0.5) return MetalAsteroid;
		return s[C::CARBON] >= 0.3 ? DarkAsteroid : Asteroid;
	}
	if (s[C::SULPHUR] >= 0.08) return Sulphur;
	if (s[C::METHANE] >= 0.03 && !hotter(125, before != Methane)) return Methane;
	// Not by a core that is only hot from a hit: its isotopes have to keep it up (not in the lab).
	const double own = warmthOfCore(std::min(p.core, targetCore(p))) * (before == Radioactive ? 1.1 : 1);
	if (own > RADIOACTIVE_WARMTH && own > warmth) return Radioactive;
	const auto steaming = [&] { return seaState(p, SEA_WATER).vapour > 0.5; };
	if (s[C::WATER] >= 0.3)
	{
		if (!hotter(273, was({ Ocean, Steam })) || (warmth == 0 && t < 273)) return Ice;
		return steaming() ? Steam : Ocean;
	}
	if (s[C::IRON] >= 0.5) return Iron;
	if (s[C::CARBON] >= 0.3) return Carbon;
	if (s[C::WATER] >= 0.012)
	{
		if (steaming()) return Steam;
		if (!hotter(256, was({ EarthLike, SuperEarth })) || warmth == 0) return Ice; // Earth-like only with a star
		return p.mass > (ROCKYLIMIT + TERRESTRIALLIMIT) / 2.0 ? SuperEarth : EarthLike;
	}
	if (p.made.air[C::CO2] > 0.6 * pressure && pressure >= 200 && hotter(350, was({ Greenhouse }))) return Greenhouse;
	return pressure > 0.3 ? Desert : Rock;
}

ShownSea shownSea(const PlanetState& p)
{
	const double pressure = p.made.pressure();
	std::array<SeaState, SEAS> seas;
	for (int i = 0; i < SEAS; ++i) seas[i] = seaAt(p, i, pressure);
	for (const SeaForm form : { SeaForm::Open, SeaForm::Vapour, SeaForm::Frozen })
	{
		ShownSea best;
		for (int i = 0; i < SEAS; ++i)
		{
			if (form == SeaForm::Frozen && i >= SEA_ROCK) continue;	// solid rock and metal are ground, not ice
			const SeaState& s = seas[i];
			const double amount = s.cover * (form == SeaForm::Open ? s.open : form == SeaForm::Vapour ? s.vapour : s.frozen);
			const double weight = i == SEA_GOLD || i == SEA_IRON ? 3 : 1; // a metal sea is worth telling before the molten rock around it
			if (amount * weight > best.amount) best = { i, form, amount * weight };
		}
		if (best.amount > 0.03) return best;
	}
	return {};
}

Description describe(const PlanetState& p)
{
	const ShownSea sea = shownSea(p);
	const SeaState water = seaState(p, SEA_WATER), rock = seaState(p, SEA_ROCK);
	Description lines;
	const bool icy = water.cover * water.frozen > 0.5;
	lines.surface = isGasWorld(p) ? "none, only gas" : rock.open > 0.9 ? "molten" : rock.open > 0.05 ? "melting"
		: p.surface > 900 ? "solid, glowing" : icy && p.surface < 273 ? "frozen" : "solid";
	const std::string name = sea.sea >= 0 ? SEA_NAMES[sea.sea] : "";
	switch (sea.form)
	{
	case SeaForm::None: lines.ocean = "none"; break;
	case SeaForm::Vapour: lines.ocean = name + ", boiled into the sky"; break;
	case SeaForm::Frozen: lines.ocean = "frozen " + name; break;
	case SeaForm::Open:
		lines.ocean = (sea.sea >= SEA_SULPHUR ? "molten " : "open ") + name;
		if (sea.sea < SEA_ROCK && seaState(p, sea.sea).frozen > 0.45) lines.ocean += ", icy";
		break;
	}
	const double molten = coreMolten(p), field = fieldOf(p);
	lines.core = std::string(molten > 0.8 ? "molten" : molten > 0.15 ? "partly molten" : "solid") + ", "
		+ (field > FIELD_STRONG ? "strong magnetic field" : field > FIELD_WEAK ? "weak magnetic field" : "no magnetic field");
	return lines;
}
}

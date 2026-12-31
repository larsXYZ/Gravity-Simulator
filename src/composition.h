#pragma once
#include <SFML/Graphics/Color.hpp>
#include <array>
#include <cmath>
#include <optional>
#include <random>
#include <string>
#include "CONSTANTS.h"

// What bodies are made of, how that is chosen, how it moves from body to body, and the names of the kinds of
// world. How a world lives, and which kind follows from its state, is in planet_state.h.

// body: shares that add up to 1. How much there is of something is its share x the body's mass.
// air: kPa of each gas; it weighs nothing. Remnants have no composition.
struct Composition
{
	enum Part { ROCK, IRON, WATER, CARBON, GAS, GOLD, GEMS, ISOTOPES, METHANE, SULPHUR, PARTS };	// water is ice, sea or steam; gas is hydrogen and helium
	enum Air { N2, CO2, O2, CH4, H2, AIRS };							// H2 with helium
	static constexpr std::array<const char*, PARTS> PART_NAMES{ "rock", "iron", "water", "carbon", "gas", "gold", "gems", "isotopes", "methane", "sulphur" };
	static constexpr std::array<const char*, AIRS> AIR_NAMES{ "n2", "co2", "o2", "ch4", "h2" };

	std::array<double, PARTS> body{};
	std::array<double, AIRS> air{};

	[[nodiscard]] bool known() const noexcept;
	[[nodiscard]] double pressure() const noexcept { return air[0] + air[1] + air[2] + air[3] + air[4]; }
	void normalize() noexcept;	// the shares of the body
	bool operator==(const Composition&) const = default;
};

// None: stars, brown dwarfs and remnants, which keep their own names.
enum class WorldClass
{
	None,
	Asteroid, MetalAsteroid, IcyAsteroid, DarkAsteroid,
	Rock, Desert, EarthLike, SuperEarth, Ocean, Ice, Steam, Iron, Lava, Greenhouse, Carbon,
	Methane, Sulphur, Radioactive, MegaEarth,
	GasDwarf, NeptuneLike, JupiterLike, HotGiant, SuperJupiter,
	Diamond, Gold, Ruby,
	Count
};

// The kinds that follow from what a world is made of, not from its temperature or mass: the player chooses from these.
inline constexpr std::array MADE_OF_KINDS{ WorldClass::Rock, WorldClass::Iron, WorldClass::Desert, WorldClass::EarthLike, WorldClass::Ocean, WorldClass::Carbon,
	WorldClass::Methane, WorldClass::Sulphur, WorldClass::Radioactive, WorldClass::Diamond, WorldClass::Gold, WorldClass::Ruby };

// --- Choosing. Temperatures are those of the place, without greenhouse. ---

// Rolls the rarity tables: what it is made of, with isotopes, and its air. Below 20 K, far from any star, the
// zone is rolled as well.
Composition chooseComposition(BodyType type, double mass, double placeTemp, std::default_random_engine& dice, bool rareAllowed = true);
// For the living worlds of a generated system: Earth-like or an ocean. Their air is up to the caller
// (PlanetRules::mildAir).
Composition chooseHabitableComposition(std::default_random_engine& dice);
// Heat of the core of a new body, K.
double chooseCore(const Composition& made, double mass, double placeTemp, std::default_random_engine& dice);
// For save files without compositions: the same on every load, and never super rare.
Composition defaultComposition(BodyType type, double mass, double temp, bool alive, int id);
// A fragment of an exploded star. Fusion made it, so it is not what the star was made of.
Composition starAsh(std::default_random_engine& dice);
// Of the gas clouds that the tools add, always the same.
Composition cloudComposition();
// Of those in a proto-system: hardly more gas than a cloud needs, so that solid worlds come out where it meets rock.
Composition protoCloudComposition();
// The middle values of a class, for COMPOSE and scenarios. Not known() for None.
Composition typicalComposition(WorldClass worldClass);

// Which of MADE_OF_KINDS it is: the one whose typical ingredients it has, wherever it is, else its present kind.
std::optional<WorldClass> madeOfKind(const Composition& made, WorldClass kind);

// --- Recipe: the sliders of the object editor. Each says how much of its ingredient goes in; the shares are these
// amounts divided by their sum (total), so moving one slider leaves the others where they are. ---

// position: 0 (none) to 1 (much). An amount of more than much is shown as much.
double recipeAmount(Composition::Part part, double position) noexcept;
double recipePosition(Composition::Part part, double amount) noexcept;
// Changes the amount of one ingredient, and total with it. With nothing left the shares stay as they were and total is 0.
void setRecipeAmount(Composition& made, double& total, Composition::Part part, double amount) noexcept;

// --- Moving matter. The amount of every ingredient stays the same. Air is not moved: see PlanetRules. ---

Composition mixed(const Composition& a, double massA, const Composition& b, double massB);
// Gas goes first, then methane, then water, then the rest evenly. The part has no air.
Composition takeOuter(Composition& from, double mass, double taken);
// One of count equal pieces, from the core (0) to the surface: half of it is from that depth, half is the
// average. Rare things are spread evenly, or torn carbon worlds would leave diamonds. Pieces have no air.
Composition piece(const Composition& whole, int index, int count);

// --- What a body is. What it is made of says what it can be, its mass says which of them. ---

constexpr double GAS_WORLD = 0.15;				// with at least this share of gas it can be a giant, a brown dwarf or a star; else it is solid
// WHITEDWARF for a solid body that its own mass crushes. Not for remnants: they stay what they are. fuelLeft: it can burn. shedding: it is losing mass to tides.
BodyType typeOf(double mass, const Composition& made, BodyType before, bool fuelLeft, bool shedding) noexcept;
// Enough gas for its mass to count as fuel. Where it is not known what a body is made of, its mass tells it.
bool isGasRich(double mass, const Composition& made) noexcept;
// Rich in gas, but too light to pull it together: a cloud where other bodies below ASTEROID_LIMIT are asteroids.
bool isGasCloud(double mass, const Composition& made) noexcept;

// --- Size. The radius of a body is cbrt(mass) / density. ---

constexpr double EARTH_DENSITY = 0.5;
// Of a rocky or terrestrial body: the volumes of what it is made of add up. EARTH_DENSITY when that is not known.
double worldDensity(const Composition& made) noexcept;
constexpr double CLOUD_SIZE = 4.0;				// a gas cloud is so many times larger than a ball of Earth's mix of the same mass
// Of anything below TERRESTRIALLIMIT, and of heavier solid worlds: worldDensity, or that of a cloud.
double smallDensity(double mass, const Composition& made) noexcept;
// The same mass of it takes up this much room; 1 for a body of rock. Cheap: to see whether the density has changed.
double volumeOf(const Composition& made) noexcept;
// At the surface, in g: 1 on an Earth-like world of mass 20, the smallest on which generated systems start life.
inline double surfaceGravity(double mass, double radius) noexcept
{
	static const double normal = std::cbrt(20.0) * EARTH_DENSITY * EARTH_DENSITY;
	return mass / (radius * radius) / normal;
}
// No world or asteroid that chooseComposition makes is larger than this many times one of Earth's mix. For
// places that are planned before it is known what will be there.
constexpr double LARGEST_WORLD = 1.18;

// --- Kinds of world ---

const char* className(WorldClass worldClass);	// empty for None
const char* classText(WorldClass worldClass);	// empty for None
// The same for the player: a body below ASTEROID_LIMIT is never called a world. Not for files and commands.
// A cloud with less than GAS_CLOUD_GAS of gas is a "Dust cloud". Only the name: ask isCloud() whether a body is one.
constexpr double GAS_CLOUD_GAS = 0.5;
const char* shownName(WorldClass worldClass, double mass, const Composition& made);
const char* shownText(WorldClass worldClass, double mass);
std::optional<WorldClass> classFromName(const std::string& name);	// any case
bool isSuperRare(WorldClass worldClass);
// Without heat colours, life and variation from body to body.
sf::Color compositionColor(const Composition& composition, double temp);

#pragma once
#include "../CONSTANTS.h"
#include "SimObject.h"
#include <SFML/Graphics.hpp>
#include <array>
#include <cstdint>
#include <random>
#include <vector>
#include <string_view>
#include "../Life.h"
#include "../planet_state.h"

class Space;

class CelestialBody : public SimObject {
private:
	std::string name = generate_name();

	//PHYSICAL
	BodyType planetType = ROCKY;

	//THE PLANET: what it is made of, its air, core and life in five places (its composition also for stars).
	//Its mass and surface temperature are only filled in by getPlanet(). Luck is drawn here.
	PlanetState state = PlanetState{ .luck = modernRandomWithLimits(0, 600) / 600.0 };
	sf::Color atmoColor = sf::Color(modernRandomWithLimits(0, 170), modernRandomWithLimits(0, 170), modernRandomWithLimits(0, 170));
	WorldClass worldClass = WorldClass::None;

	//WHAT ITS STARS DO TO IT
	double warmth = 0;                         // K that all bodies around keep this place at, without air
	double starlight = -1;                     // surface temperature of the star that warms it most, K; 0 without one, -1 not known yet

	//WORKED OUT from the state once per update
	double greenhouse = 0;                     // extra warmth by the air: 0.2 for 20%
	double coreWarmth = 0;                     // K added at the surface
	PlanetRules::CloudState clouds;            // none on what is not a world

	//LIFE
	Life life;
	double supportedBiomass = 0;               // that the land can feed

	//OTHER
	int id = -1;
	int strongestAttractorId = -1;
	double strongestAttractorStrength = 0;
	bool marked_for_removal = false;

	//STELLAR EVOLUTION
	double fuel = 0.0;                         // hydrogen fuel reserve
	double age = 0.0;                          // accumulated simulation time
	StellarSubType subType = SUBTYPE_NONE;     // pulsar/magnetar variant
	double subTypeTimer = 0.0;                 // countdown for subtype phase

	//FOR DISINTEGRATION AND IGNORING
	double disintegrate_grace_end_time = 0;
	int torn_from = -1; // id of the body that tides tore into this piece and others; not saved
	bool torn_from_star = false; // the same for a body with a stellar interior
	bool piece = false; // of a broken world: no messages about its life until it hits something else
	std::vector<int> ignore_ids;

	//TIDES
	double tidal_stretch = 0;   // extra length along tidal_angle (radians); the look of the body and where its dust starts
	double tidal_angle = 0;
	double swelling = 1;        // radius compared with a normal body of this type and mass, see RocheLimit::SETTLING_TIME
	bool cloud = false;         // a gas cloud when its size was last worked out
	int shedding_to = -1;       // body that receives the mass shed now, for one SHEDDING event per episode

	//APPEARANCE (drawn by BodyRenderer)
	double seaFloor = 0;                       // up to here the low ground is bare or under a sea, as part of the disc like SeaState::cover
	PlanetRules::Scenery scenery;              // follows the state within SCENERY_TIME; not saved
	bool hasScenery = false;                   // only on worlds with ground, not on asteroids
	int randBrightness;
	int numBands;                              // darker and lighter bands of a gas giant
	std::array<std::int8_t, maxAtmoLayer> bandBrightness{};

public:
	friend class Space;

	struct GoldilockInfo {
		double min_rad;
		double max_rad;
	};

	// Constructors
	explicit CelestialBody(double m = 6.0, double xx = 0.0, double yy = 0.0, double xvv = 0.0, double yvv = 0.0);

	// Getters
	[[nodiscard]] BodyType getType() const noexcept { return planetType; }
	[[nodiscard]] static std::string getTypeString(BodyType type) noexcept;
	[[nodiscard]] std::string getDisplayName() const noexcept;
	[[nodiscard]] std::string getObjectDescription() const;
	[[nodiscard]] int getId() const noexcept override { return id; }
	[[nodiscard]] int getStrongestAttractorId() const noexcept { return strongestAttractorId; }
	[[nodiscard]] int getStrongestAttractorIdRef() const noexcept { return strongestAttractorId; }
	[[nodiscard]] const std::string& getName() const noexcept;
	[[nodiscard]] bool emitsHeat() const noexcept;
	[[nodiscard]] std::string getFlavorTextLife(const std::string& where) const;	// where: PlanetWords::peoplePlace
	[[nodiscard]] sf::Color getStarCol() const noexcept;
	[[nodiscard]] bool isMarkedForRemoval() const noexcept { return marked_for_removal; }
	[[nodiscard]] double getStrongestAttractorStrength() const noexcept { return strongestAttractorStrength; }
	[[nodiscard]] double fusionEnergy() const noexcept;
	[[nodiscard]] double thermalEnergy() const noexcept;
	[[nodiscard]] double giveThermalEnergy(int t) const noexcept;
	// The planet as the rules in planet_state.h want it, with its mass and surface temperature. Also for gas giants.
	[[nodiscard]] PlanetState getPlanet() const;
	[[nodiscard]] bool isWorld() const noexcept { return planetType <= GASGIANT; } // lives by those rules
	[[nodiscard]] bool isCloud() const noexcept { return planetType <= TERRESTRIAL && isGasCloud(getMass(), state.made); } // nothing to stand on
	// How large a hit by it looks: a cloud is mostly empty, so like a ball of rock of its mass.
	[[nodiscard]] double getImpactRadius() const noexcept { return isCloud() ? std::cbrt(getMass()) / EARTH_DENSITY : getRadius(); }
	[[nodiscard]] double getCurrentAtmosphere() const noexcept { return isWorld() ? state.made.pressure() : 0.0; } // kPa
	[[nodiscard]] const Composition& getComposition() const noexcept { return state.made; }
	[[nodiscard]] double getCore() const noexcept { return state.core; }
	[[nodiscard]] double getLifeIn(Place place) const noexcept { return state.life[place]; }
	[[nodiscard]] double getGreenhouse() const noexcept { return greenhouse; }
	[[nodiscard]] const PlanetRules::CloudState& getClouds() const noexcept { return clouds; }
	[[nodiscard]] PlanetRules::Scenery getScenery() const { return hasScenery ? scenery : PlanetRules::sceneryOf(getPlanet(), clouds, seaFloor); }	// as it is seen
	[[nodiscard]] double getStarlight() const noexcept { return std::max(starlight, 0.0); }
	[[nodiscard]] bool knowsStarlight() const noexcept { return starlight >= 0.0; }
	// Of the place, K. For the rules it counts only when there is a star, else it is 0.
	[[nodiscard]] double getWarmth() const noexcept { return warmth; }
	[[nodiscard]] double getStarWarmth() const noexcept { return starlight > 0.0 ? warmth : 0.0; }
	[[nodiscard]] WorldClass getWorldClass() const noexcept { return worldClass; }
	[[nodiscard]] const Life& getLife() const noexcept { return life; }
	[[nodiscard]] double getSupportedBiomass() const noexcept { return supportedBiomass; }
	[[nodiscard]] GoldilockInfo getGoldilockInfo() const noexcept;
	[[nodiscard]] double getFuel() const noexcept { return fuel; }
	[[nodiscard]] double maxFuel() const noexcept;
	[[nodiscard]] double fuelFraction() const noexcept;
	[[nodiscard]] double getAge() const noexcept { return age; }
	[[nodiscard]] StellarSubType getSubType() const noexcept { return subType; }
	[[nodiscard]] sf::Color getAtmosphereColor() const noexcept { return atmoColor; }
	[[nodiscard]] double getSeaFloor() const noexcept { return seaFloor; }
	[[nodiscard]] int getBrightness() const noexcept { return randBrightness; }
	[[nodiscard]] int getBandCount() const noexcept { return numBands; }
	[[nodiscard]] int getBandBrightness(int band) const noexcept { return bandBrightness[band]; }

	// Setters
	void setName(const std::string& n) noexcept { name = n; }
	void setStrongestAttractorIdRef(int id) noexcept { strongestAttractorId = id; }
	void markForRemoval() noexcept { marked_for_removal = true; }
	void setStrongestAttractorStrength(double strength) noexcept { strongestAttractorStrength = strength; }
	void setMass(double m) noexcept override { SimObject::setMass(m); }
	void setAtmosphere(double kPa) noexcept;	// of the gases it has, or else nitrogen and CO2
	void setComposition(const Composition& c) noexcept { state.made = c; updateSize(); updateDerived(); }
	void setPlanet(const PlanetState& planet) noexcept;	// all but mass and temperature; without bare sea floor
	void remake(const PlanetState& planet) noexcept;	// the same, by hand: it can become a body of another type
	void giveMass(double m) noexcept;	// by hand: more or less of the same, as warm as before
	void setSeaFloor(double cover) noexcept;	// at least the present sea
	void setStarlight(double light) noexcept { starlight = light; }
	void setWarmth(double kelvin) noexcept { warmth = kelvin; }
	void updateDerived() noexcept;	// kind, greenhouse, core warmth and whether life is dormant: done once per update, and after changes from outside, which are seen at once
	void setLifeLevel(lType level);
	void setFuel(double f) noexcept { fuel = f; }
	void setSubType(StellarSubType st) noexcept { subType = st; }
	void setType(BodyType t) noexcept;

	// Type classification helpers
	[[nodiscard]] bool isMainSequenceStar() const noexcept { return planetType == STAR; }
	[[nodiscard]] bool isAnyStarType() const noexcept;
	[[nodiscard]] bool isCompactRemnant() const noexcept;
	[[nodiscard]] bool isMagnetar() const noexcept { return planetType == NEUTRONSTAR && subType == MAGNETAR; }
	[[nodiscard]] bool canTidallyDisrupt() const noexcept { return isCompactRemnant(); }
	[[nodiscard]] bool isFuelDepleted() const noexcept { return planetType == STAR && fuel <= 0.0; }
	[[nodiscard]] bool hasFuel() const noexcept { return (planetType == STAR || planetType == BROWNDWARF) && fuel > 0.0; }

	// State checks
	[[nodiscard]] bool canDisintegrate(double curr_time) const noexcept;
	[[nodiscard]] bool disintegrationGraceTimeIsActive(double curr_time) const noexcept;
	[[nodiscard]] bool disintegrationGraceTimeOver(double curr_time) const noexcept;
	[[nodiscard]] bool isIgnoring(int id) const noexcept;
	[[nodiscard]] bool isIgnoringAny() const noexcept { return !ignore_ids.empty(); }

	// Tides
	[[nodiscard]] double getTidalStretch() const noexcept { return tidal_stretch; }
	[[nodiscard]] float getTidalAngle() const noexcept { return static_cast<float>(tidal_angle); }
	void followTide(double stretch, sf::Vector2f towards, double turn_rate, double timestep) noexcept;
	[[nodiscard]] double getSwelling() const noexcept { return swelling; }
	void settle(double timestep) noexcept;
	void startDense() noexcept;	// a piece of a broken body: it puffs up later when it is a cloud
	[[nodiscard]] int getSheddingTo() const noexcept { return shedding_to; }
	void setSheddingTo(int id) noexcept { shedding_to = id; }
	void loseMass(double m) noexcept;
	CelestialBody splitOff(double m);
	CelestialBody splitEvenly(double m);	// the same mix as the rest, without life

	// State modifications
	[[nodiscard]] int getTornFrom() const noexcept { return torn_from; }
	void setTornFrom(int id, bool star) noexcept { torn_from = id; torn_from_star = star; }
	[[nodiscard]] bool isPiece() const noexcept { return piece; }
	void setPiece(bool p) noexcept { piece = p; }
	// A star or brown dwarf, also one that has shed so much that it is a gas giant by now: it keeps its fuel.
	[[nodiscard]] bool hasStellarInterior() const noexcept;
	[[nodiscard]] bool isTornFromStar() const noexcept { return torn_from_star; }
	// How much hotter than its temperature a piece of a star looks.
	[[nodiscard]] double getInnerHeat() const noexcept
	{
		return torn_from_star ? INNER_HEAT * (1.0 - std::exp(-age / INNER_HEAT_RISE)) * std::exp(-age / INNER_HEAT_TIME) : 0.0;
	}
	void setDisintegrationGraceTime(double grace_time, double curr_time) noexcept;
	void registerIgnoredId(int id);
	void clearIgnores() noexcept { ignore_ids.clear(); }
	bool becomeAbsorbedBy(CelestialBody& absorbing_planet);	// true when it brought life to a world without any
	void updateRadiAndType(bool shedding = false) noexcept;
	void initializeRemnantTemperature(bool force = false) noexcept;
	void resetAttractorMeasure() noexcept { strongestAttractorStrength = 0; }
	void incMass(double m) noexcept;
	bool collision(const CelestialBody& p);
	void giveID(int i) noexcept;
	void coolDown(double t) noexcept;
	void absorbHeat(double e, double t) noexcept;
	void colonize(int i, const sf::Color& c, std::string_view d, std::string_view cn);

	// Simulation
	void update(double timestep) override;
	void update_planet_sim(double timestep, bool heat_enabled = true, double fuelBurnRate = 1.0, double lifeRate = 1.0);
	void updatePlanet(double timestep, bool heat_enabled, double lifeRate);
	void coverSeaFloor(double timestep, double lifeRate) noexcept;
	void updatePeople(double timestep, double lifeRate);
	[[nodiscard]] double getDist(const CelestialBody& forcer) const noexcept;

private:
	[[nodiscard]] int naturalLevel() const noexcept;
	void updateMainSequenceType(bool shedding) noexcept;
	[[nodiscard]] double burnable() const noexcept;	// its mass, or 0 when it is no fuel
	void ignite(double burnableBefore) noexcept;	// fuel, when it has just passed a limit
	void updateDensity() noexcept;
	void updateRadius() noexcept;
	void updateSize() noexcept;	// after a change of what it is made of
	void initializeFuel() noexcept;
	[[nodiscard]] double fuelPerMass() const noexcept;	// of a full tank; 0 for what does not burn
	void refuel(double added) noexcept;

	[[nodiscard]] int modernRandomWithLimits(int min, int max) const;
	[[nodiscard]] std::string generate_name();
};

// Type alias for backward compatibility during transition
using Planet = CelestialBody;

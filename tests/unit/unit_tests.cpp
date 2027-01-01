// Fast checks of pure rules, without a window. Run through tests/run.py or directly.
#include "src/CONSTANTS.h"
#include "src/HeatSim.h"
#include "src/composition.h"
#include "src/planet_state.h"
#include "src/planet_words.h"
#include "src/roche_limit.h"
#include "src/Effect.h"
#include "src/ribbon.h"
#include "src/physics_utils.h"
#include "src/rng.h"
#include "src/sim_objects/celestial_body.h"
#include "src/space.h"
#include "src/StringConstants.h"
#include "src/diagnostics.h"
#include "src/system_insight.h"
#include "src/input.h"
#include "src/lagrange.h"
#include "src/object_info.h"
#include "src/orbit_path.h"
#include "src/test_mode.h"
#include "src/udp_server.h"
#include "src/user_functions.h"
#include "src/world_look.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <map>
#include <set>
#include <string>
#include <type_traits>

static int failures = 0;
static int checks = 0;

static void check(bool ok, const std::string& what)
{
	++checks;
	if (ok) return;
	++failures;
	std::cout << "FAIL " << what << std::endl;	// at once: the last test closes the output
}

static void near(double actual, double expected, double relative, const std::string& what)
{
	check(std::abs(actual - expected) <= relative * std::max(std::abs(expected), 1e-12),
		what + ": got " + std::to_string(actual) + ", expected " + std::to_string(expected));
}

static void typesFollowMass()
{
	const struct { double mass; BodyType type; } cases[] = {
		{ 0.01, ROCKY }, { 5, ROCKY }, { 19.99, ROCKY }, { 20, TERRESTRIAL }, { 119.99, TERRESTRIAL }, { 120, GASGIANT }, { 399.99, GASGIANT },
		{ ROCKYLIMIT * 0.5, ROCKY }, { (ROCKYLIMIT + TERRESTRIALLIMIT) / 2, TERRESTRIAL },
		{ (TERRESTRIALLIMIT + BROWNDWARFLIMIT) / 2, GASGIANT }, { (BROWNDWARFLIMIT + GASGIANTLIMIT) / 2, BROWNDWARF },
		{ 1000, STAR }, { STARLIMIT * 1.1, STAR }, // heavier stars collapse when their fuel runs out
	};
	for (const auto& c : cases)
		check(Planet(c.mass).getType() == c.type, "type of mass " + std::to_string(c.mass));
}

static void whatItIsMadeOfSaysWhatItCanBe()
{
	Composition rock, gas, little;
	rock.body[Composition::ROCK] = 1;
	gas.body[Composition::GAS] = gas.body[Composition::ROCK] = 0.5;
	little.body[Composition::GAS] = 0.149;
	little.body[Composition::ROCK] = 0.851;
	const struct { double mass; const Composition& made; BodyType before; bool fuel, shedding; BodyType type; } cases[] = {
		{ 4.9, rock, ROCKY, false, false, ROCKY }, { 120, rock, TERRESTRIAL, false, false, TERRESTRIAL }, { 599.9, rock, TERRESTRIAL, false, false, TERRESTRIAL },
		{ 599.9, little, TERRESTRIAL, false, false, TERRESTRIAL }, { 600, little, TERRESTRIAL, false, false, WHITEDWARF }, { 5000, rock, ROCKY, false, false, WHITEDWARF },
		{ 119, gas, TERRESTRIAL, false, false, TERRESTRIAL }, { 120, gas, TERRESTRIAL, false, false, GASGIANT },
		{ 5, gas, GASGIANT, false, false, GASGIANT }, { 4.9, gas, GASGIANT, false, false, ROCKY }, { 119, gas, GASGIANT, false, true, TERRESTRIAL },
		{ 6, gas, STAR, true, false, GASGIANT }, { 119, rock, GASGIANT, false, false, TERRESTRIAL },
		{ 500, gas, GASGIANT, true, false, BROWNDWARF }, { 500, gas, BROWNDWARF, false, false, GASGIANT }, { 600, gas, GASGIANT, false, false, STAR },
		{ 600, rock, STAR, true, false, STAR }, { 500, rock, STAR, true, true, BROWNDWARF }, { 610, rock, BROWNDWARF, true, false, STAR }, // what burns goes on burning
		{ 500, rock, BROWNDWARF, false, false, TERRESTRIAL } };
	for (const auto& c : cases)
		check(typeOf(c.mass, c.made, c.before, c.fuel, c.shedding) == c.type, "type of " + std::to_string(c.mass) + " with gas " + std::to_string(c.made.body[Composition::GAS])
			+ ", before " + CelestialBody::getTypeString(c.before));

	PlanetState heavy;
	heavy.made = rock;
	heavy.mass = 119.99;
	const double size = PlanetRules::sizeOf(heavy);
	heavy.mass = 120.01;
	near(PlanetRules::sizeOf(heavy), size, 0.001, "a solid world of 120 holds its heat as one of 119");
}

static void massIsShownWithOneDecimalUnderTen()
{
	const struct { double mass; const char* text; } cases[] = {
		{ 0.005, "<0.1" }, { 0.03, "<0.1" }, { 0.05, "0.1" }, { 0.37, "0.4" }, { 2.21, "2.2" }, { 5, "5.0" },
		{ 9.94, "9.9" }, { 9.97, "10" }, { 10, "10" }, { 36.84, "36" }, { 1750, "1750" },
	};
	for (const auto& c : cases)
		check(PhysicsUtils::massText(c.mass) == c.text, "mass " + std::to_string(c.mass) + " is shown as " + c.text);
}

static void radiusGrowsWithMassWithinType()
{
	check(Planet(4).getRadius() < Planet(8).getRadius(), "rocky radius grows with mass");
	check(Planet(150).getRadius() < Planet(350).getRadius(), "gas giant radius grows with mass");
	near(Planet(8).getRadius(), std::cbrt(8.0) / 0.5, 0.01, "rocky radius formula");
}

static void rocheLimits()
{
	const auto zones = [](const Planet& victim, const Planet& heavy) { return RocheLimit::zonesFor(victim, heavy); };
	const Planet star(1000), world(40), moon(5), giant(300);
	Planet hole(4000), magnetar(2000);
	hole.setType(BLACKHOLE);
	magnetar.setType(NEUTRONSTAR);
	near(zones(world, star).breakup, 70, 0.01, "breakup limit of a world at a star");
	near(zones(world, star).shedding, 90, 0.01, "shedding limit of a world at a star");
	near(zones(giant, Planet(1200)).shedding, 4.5 * giant.getRadius() * std::cbrt(4.0), 1e-6, "limit formula");
	near(zones(world, hole).breakup, 111, 0.01, "breakup limit at a black hole");
	near(zones(moon, giant).shedding, 60, 0.01, "shedding limit of a moon at a gas giant");

	magnetar.setSubType(MAGNETAR);
	const double magnetic = 10 * (world.getRadius() + magnetar.getRadius());
	near(zones(world, magnetar).breakup, magnetic, 1e-6, "magnetar limit is 10x the sum of the radii");
	check(zones(world, magnetar).sheddingDepth(magnetic * 1.01) == 0 && zones(world, magnetar).sheddingDepth(magnetic * 0.99) == 1,
		"magnetars have no shedding zone");

	check(zones(star, world).shedding == 0 && zones(Planet(400), star).shedding == 0, "heavier and similar bodies are not torn");
	check(zones(star, hole).shedding > 0 && zones(hole, star).shedding == 0, "black holes tear stars and are not torn");
	check(zones(Planet(3.9), star).shedding == 0, "small bodies hold together");
}

static void sheddingFollowsDepthAndTime()
{
	const RocheLimit::Zones zones{ 120, 90, 70 };
	check(zones.sheddingDepth(91) == 0 && zones.sheddingDepth(69) == 1, "depth is 0 outside, 1 inside");
	near(zones.sheddingDepth(80), 0.5, 1e-9, "depth halfway");
	check(zones.stretch(121) == 0 && zones.stretch(80) > zones.stretch(100), "stretching grows inwards");
	near(zones.stretch(60), RocheLimit::MAX_STRETCH, 1e-9, "stretching has a limit");

	double small_steps = 40;
	for (int i = 0; i < 100; ++i)
		small_steps -= RocheLimit::shedMass(small_steps, 0.5, 1);
	near(small_steps, 40 - RocheLimit::shedMass(40, 0.5, 100), 1e-9, "the size of the timestep does not matter");
	near(RocheLimit::shedMass(5, 1, 1e9), 1, 1e-9, "shedding stops at the minimum breakup mass");
	check(RocheLimit::shedMass(40, 0, 100) == 0, "nothing is lost outside the zone");
	for (const double mass : { 4.0, 7.9, 40.0, 300.0 })
		check(mass / RocheLimit::pieceCount(mass) < RocheLimit::MINIMUM_BREAKUP_SIZE, "pieces do not break up again");
}

static void tidalHeatingIsBounded()
{
	double small_steps = 200;
	for (int i = 0; i < 100; ++i)
		small_steps = RocheLimit::heatedTemp(small_steps, 3000, 1);
	near(small_steps, RocheLimit::heatedTemp(200, 3000, 100), 1e-9, "heating does not depend on the timestep");
	check(RocheLimit::heatedTemp(200, 3000, 1e9) <= 3000, "heating ends at its target");
	check(RocheLimit::heatedTemp(4000, 3000, 100) == 4000, "tides never cool");
}

static void airGoesFirst()
{
	const auto world = [](WorldClass kind, bool stretched) {
		Planet body(40);
		body.setComposition(typicalComposition(kind));
		body.setTemp(2000);
		if (stretched) body.followTide(0.2, { 1, 0 }, 0.0, 1000);
		return body;
	};
	const auto rim = [](const Planet& body) { return lookOf(body, false).air; };
	Planet ocean = world(WorldClass::Ocean, true), small_steps = ocean;
	const AirRing full = rim(ocean), round = rim(world(WorldClass::Ocean, false));
	check(full.alpha == round.alpha && full.width == round.width, "stretching alone does not change the rim");
	ocean.splitOff(0.4);
	check(rim(ocean).width < full.width, "the rim gets thinner");
	ocean.splitOff(0.8);
	check(rim(ocean).alpha < 0.05 * full.alpha, "and is gone, also when much water is left");
	check(ocean.getComposition().body[Composition::WATER] > 0.1, "much water is left");
	Planet cooler = ocean, whole = world(WorldClass::Ocean, false);
	for (Planet* body : { &cooler, &whole })
	{
		body->setTemp(600);
		body->updateDerived();
	}
	check(cooler.getClouds().cover > 0.5 && !lookOf(cooler, false).hasClouds() && lookOf(whole, false).hasClouds(), "the clouds go with the air");
	for (int i = 0; i < 120; ++i) small_steps.splitOff(0.01);
	near(small_steps.getComposition().pressure(), ocean.getComposition().pressure(), 1e-6, "the size of the steps does not matter");

	Planet gas = world(WorldClass::GasDwarf, true);
	const double before = gas.getComposition().pressure();
	gas.splitOff(0.4);
	near(gas.getComposition().pressure(), before * std::exp(-2.5 * 0.01), 1e-9, "a world of gas keeps to the old rule");
}

static void splittingOffNeverRefuels()
{
	Planet star(610);
	star.setFuel(100);
	const double temp = star.getTemp();
	const Planet part = star.splitOff(20);
	check(star.getType() == BROWNDWARF, "a star that sheds becomes a brown dwarf");
	near(star.getFuel() + part.getFuel(), 100, 1e-9, "fuel is only divided");
	near(star.getMass() + part.getMass(), 610, 1e-12, "mass is only divided");
	near(star.getTemp(), temp, 1e-9, "temperature stays");
}

static void gasIsNewFuelForStars()
{
	const auto body = [](double mass, double gas) {
		Planet made(mass);
		Composition mix;
		mix.body[Composition::GAS] = gas;
		mix.body[Composition::ROCK] = 1 - gas;
		made.setComposition(mix);
		return made;
	};
	const auto burning = [](double mass, double fuel, BodyType type = STAR) {
		Planet star(mass);
		star.setType(type);
		star.setFuel(fuel);
		star.setType(type); // the size of a star with so much fuel
		return star;
	};

	Planet star = burning(1000, 20000);
	body(100, 0.9).becomeAbsorbedBy(star);
	near(star.getFuel(), 20000 + 90 * 100, 1e-12, "a star gains fuel for the gas of a giant");
	Planet same = burning(1100, star.getFuel());
	near(star.getRadius(), same.getRadius(), 1e-12, "and has the size that goes with it");
	body(3, 0.18).becomeAbsorbedBy(star);
	near(star.getFuel(), 29000 + 3 * 0.18 * 100, 1e-12, "of a cloud");
	const double before = star.getFuel();
	body(50, 0).becomeAbsorbedBy(star);
	check(star.getFuel() == before, "rock is no fuel");

	Planet giant = body(300, 0.5), eating = burning(2000, 100);
	for (int i = 0; i < 100; ++i) giant.splitOff(1).becomeAbsorbedBy(eating); // tides: its gas goes first
	near(eating.getFuel(), 100 + 100 * 100, 1e-9, "what tides pull off");

	Planet once = burning(1000, 5000), often = burning(1000, 5000);
	body(100, 0.4).becomeAbsorbedBy(once);
	for (int i = 0; i < 10000; ++i) body(0.01, 0.4).becomeAbsorbedBy(often);
	near(often.getFuel(), once.getFuel(), 1e-9, "many small bits are one large one");
	near(often.getRadius(), once.getRadius(), 1e-9, "also for its size");

	for (const double left : { 70000.0, 0.0 })
	{
		Planet other = burning(700, left), big = burning(1000, 30000);
		other.setComposition(body(700, 0.9).getComposition());
		other.becomeAbsorbedBy(big);
		near(big.getFuel(), 30000 + left, 1e-12, "two stars have the sum of their fuel");
	}
	Planet dim = burning(500, 1500, BROWNDWARF), sun = burning(1000, 30000);
	dim.setComposition(body(500, 0.9).getComposition());
	dim.becomeAbsorbedBy(sun);
	near(sun.getFuel(), 31500, 1e-12, "a brown dwarf brings its own fuel");

	Planet full = burning(1000, 99999);
	body(100, 1).becomeAbsorbedBy(full);
	near(full.getFuel(), 109999, 1e-12, "all gas");
	Planet nearly = burning(1000, 100000);
	for (int i = 0; i < 20; ++i) body(10, 1).becomeAbsorbedBy(nearly);
	near(nearly.getFuel(), nearly.maxFuel(), 1e-12, "a tank stays full");
	check(nearly.getFuel() <= nearly.maxFuel() * (1 + 1e-12), "and holds no more");

	Planet dwarf = burning(450, 100, BROWNDWARF);
	body(20, 0.5).becomeAbsorbedBy(dwarf);
	near(dwarf.getFuel(), 100 + 10 * 4, 1e-12, "a brown dwarf gains by its own measure");
	Planet rich = burning(450, 40000, BROWNDWARF);
	body(20, 0.5).becomeAbsorbedBy(rich);
	check(rich.getFuel() == 40000, "more than a full tank is neither raised nor lost");
	Planet lit = burning(595, 100, BROWNDWARF);
	body(20, 1).becomeAbsorbedBy(lit);
	check(lit.getType() == STAR, "a fed brown dwarf becomes a star");
	near(lit.getFuel(), 61500, 1e-12, "with a full tank, not more");

	for (const BodyType type : { WHITEDWARF, NEUTRONSTAR, BLACKHOLE })
	{
		Planet remnant = burning(1000, 0, type);
		body(100, 0.9).becomeAbsorbedBy(remnant);
		check(remnant.getFuel() == 0, "remnants gain no fuel");
	}
	Planet cold = body(200, 0.9);
	body(100, 0.9).becomeAbsorbedBy(cold);
	check(cold.getFuel() == 0, "nor do gas giants");
}

// The limit is k x cbrt(heavy mass) / density, so a change of density at a type limit would make it jump.
static void limitStaysWhileSheddingThroughTypes()
{
	Planet hole(1e5);
	hole.setType(BLACKHOLE);
	for (const double mass : { 601.0, 401.0, 120.5 })
	{
		Planet body(mass);
		const auto type = body.getType();
		const double limit = RocheLimit::zonesFor(body, hole).shedding;
		body.loseMass(2);
		const std::string what = " of a body of mass " + std::to_string(mass);
		check(body.getType() != type, "new type" + what);
		near(RocheLimit::zonesFor(body, hole).shedding, limit, 0.001, "limit" + what);

		Planet small_steps(body);
		for (int i = 0; i < 100; ++i)
			small_steps.settle(10);
		body.settle(1000);
		near(small_steps.getRadius(), body.getRadius(), 1e-9, "settling does not depend on the timestep");
		check(body.getRadius() < 0.99 * limit / RocheLimit::SHEDDING_K / std::cbrt(1e5) * std::cbrt(body.getMass()), "shrinks afterwards");
		body.settle(1e6);
		check(body.getSwelling() == 1.0, "ends at the normal size" + what);
	}

	Planet body(120.5);
	body.loseMass(1);
	const double radius = body.getRadius();
	body.incMass(1);
	check(body.getType() == GASGIANT, "a gas giant again");
	near(body.getRadius(), radius, 0.01, "no jump back up either");

	for (const bool sheds : { true, false }) // a brown dwarf that burns out becomes a gas giant
	{
		Planet dwarf(500);
		const double before = dwarf.getRadius();
		dwarf.setFuel(1e-9);
		dwarf.setSheddingTo(sheds ? 1 : -1);
		dwarf.update_planet_sim(1);
		check(dwarf.getType() == GASGIANT, "a burnt out brown dwarf");
		near(dwarf.getRadius(), sheds ? before : Planet(350).getRadius() * std::cbrt(500.0 / 350.0), 1e-9, "only a shedding one keeps its size");
	}

	Planet merged(119.5);
	merged.incMass(1);
	check(merged.getSwelling() == 1.0 && merged.getRadius() == Planet(120.5).getRadius(), "only tides swell bodies");
}

static void shapeFollowsTheTide()
{
	const double amount = RocheLimit::MAX_STRETCH;
	Planet small_steps(40), one_step(40);
	for (int i = 0; i < 100; ++i)
		small_steps.followTide(amount, { 1, 1 }, 0, 1);
	one_step.followTide(amount, { 1, 1 }, 0, 100);
	near(small_steps.getTidalStretch(), one_step.getTidalStretch(), 1e-9, "stretching does not depend on the timestep");
	near(one_step.getTidalStretch(), amount * (1 - std::exp(-100 / RocheLimit::STRETCH_TIME)), 1e-6, "takes time");
	near(one_step.getTidalAngle(), PI / 4, 1e-6, "points towards the heavy body");

	// Another body pulls, from the side: no sudden turn while it is visibly stretched.
	Planet body(one_step);
	for (int i = 0; i < 1000; ++i)
	{
		const double stretch = body.getTidalStretch(), angle = body.getTidalAngle();
		body.followTide(amount, { -1, 0.8f }, 0, 1);
		const double turn = std::abs(std::remainder(body.getTidalAngle() - angle, PI));
		check(std::abs(body.getTidalStretch() - stretch) < 0.01 && turn * stretch < 0.01, "changes smoothly to another pull");
	}
	near(body.getTidalStretch(), amount, 0.001, "ends at the new tide");
	near(std::remainder(body.getTidalAngle() - std::atan2(0.8, -1), PI) + 1, 1, 0.001, "ends in the new direction");

	// On an orbit it keeps pointing at the heavy body.
	const double turn_rate = 0.004;
	for (int i = 1; i <= 1000; ++i)
		body.followTide(amount, { static_cast<float>(std::cos(turn_rate * i)), static_cast<float>(std::sin(turn_rate * i)) }, turn_rate, 1);
	near(std::remainder(body.getTidalAngle() - turn_rate * 1000, PI) + 1, 1, 0.01, "does not lag on an orbit");

	body.followTide(0, { 0, 0 }, 0, 100);
	near(body.getTidalStretch(), amount * std::exp(-100 / RocheLimit::STRETCH_TIME), 0.01, "relaxes over time");
	body.followTide(0, { 0, 0 }, 0, 1e5);
	check(body.getTidalStretch() == 0, "and ends round");
}

// A gas giant that sheds until it is of a denser type must end where the predicted path ends.
static void predictorAgreesAboutSheddingBodies()
{
	sf::RenderWindow window(testmode::createHiddenWindow(100, 100));
	tgui::Gui gui{ window }; // Space has widgets
	Space space;
	space.addPlanet(Planet(2518, -99.34, -5.70, 0.0055, 0.0020));
	space.flushPlanets();
	Planet giant(120, 196.65, 17.35, -0.1125, -0.2148);
	giant.setComposition(typicalComposition(WorldClass::JupiterLike));
	// It passes at 140; the limit is 204 and 159
	const auto predicted = predict_trajectory(space.getPlanets(), giant);
	check(predicted.reason == PredictionEndReason::Disintegration, "the prediction ends with a breakup");

	const int id = space.addPlanet(Planet(giant));
	sf::Vector2f last;
	for (int i = 0; i * TIMESTEP_VALUE_START < 1000 && space.findPlanetPtr(id); ++i)
	{
		last = space.findPlanetPtr(id)->getPosition();
		space.update();
	}
	check(!space.findPlanetPtr(id), "and so does the simulation");
	const float apart = std::hypot(last.x - predicted.endPoint.x, last.y - predicted.endPoint.y);
	check(apart < 30, "at the same place: " + std::to_string(apart) + " apart"); // the prediction moves 50 time units a step
}

// Bodies collide a little inside each other, but none whose circles overlap gets away.
static void bodiesCollideInsideEachOther()
{
	using namespace PhysicsUtils;
	near(contactDistance(8, 3), 10, 1e-9, "a moon sinks in by the depth");
	near(contactDistance(8, 0.4), 8, 1e-9, "a small asteroid to its middle");
	near(contactDistance(0.4, 0.4), 0.4, 1e-9, "two of them as well");
	near(contactDistance(3, 8), contactDistance(8, 3), 1e-12, "the same for both");

	// One of radius 3 beside one of radius 8, which moves with this velocity compared with it
	check(!collide(11.1, 0, { -0.1f, 0 }, 3, 8, 1), "not before they touch");
	check(!collide(10.5, 0, { -0.1f, 0 }, 3, 8, 1), "still falling in");
	check(collide(9.9, 0, { -0.1f, 0 }, 3, 8, 1), "deep enough");
	check(collide(10.5, 0, { -12, 0 }, 3, 8, 1), "so fast that it would be past the middle");
	check(collide(10.5, 0, { 0, 0.3f }, 3, 8, 1), "circles inside the ground");
	check(collide(10.5, 0, { 0.1f, 0 }, 3, 8, 1), "moves away again");
	check(collide(10.5, 0, { 0, 0 }, 3, 8, 1), "at rest");
	check(!collide(11.1, 0, { 0, 0 }, 3, 8, 1), "at rest beside it");
}

// With the same timestep, the predicted path ends in the same update and place as in the simulation.
static void predictorAgreesAboutCollisions()
{
	sf::RenderWindow window(testmode::createHiddenWindow(100, 100));
	tgui::Gui gui{ window }; // Space has widgets
	struct Case { double world, mass; sf::Vector2f place, velocity; };
	for (const Case& c : { Case{ 0.02, 0.01, { 1.05f, 0 }, { 0, 0 } }, // let go just above the ground: sinks in for some updates
		Case{ 55, 0.01, { 150, 3 }, { -0.2f, 0 } }, Case{ 55, 1, { 150, 9 }, { -0.4f, 0 } }, Case{ 15, 7, { -90, 0 }, { 0.1f, 0 } } })
	{
		Space space;
		space.addPlanet(Planet(c.world, 0, 0));
		space.flushPlanets();
		const std::vector<Planet> world(space.getPlanets());

		// Adding it decides what it is made of, and so its size: the prediction needs the same body.
		const int id = space.addPlanet(Planet(c.mass, c.place.x, c.place.y, c.velocity.x, c.velocity.y));
		space.flushPlanets();
		const Planet falling(*space.findPlanetPtr(id));
		const auto predicted = predict_trajectory(world, falling, 1000, 30, 0.0, 3.0, TIMESTEP_VALUE_START);
		const std::string name = std::to_string(c.mass) + " on " + std::to_string(c.world);
		check(predicted.reason == PredictionEndReason::Collision, name + ": predicted to collide");

		size_t updates = 0;
		for (; updates < 1000 && space.findPlanetPtr(id); ++updates)
			space.update();
		check(updates == predicted.path.size(), name + ": after " + std::to_string(updates) + " updates, predicted " + std::to_string(predicted.path.size()));
		if (c.world < 1)
			check(updates > 1, name + ": not as soon as they touch");
	}
}

static void gravityPointsTowardsTheOtherBody()
{
	const Planet a(10, 0, 0), b(1000, 300, 400);
	const auto d = PhysicsUtils::calculateDistance(a, b);
	near(d.dist, 500, 1e-6, "distance");
	Acceleration2D acc;
	near(PhysicsUtils::accumulate_acceleration(d, acc, b), G * 1000 / 250000, 1e-6, "strength");
	near(acc.x / acc.y, 0.75, 1e-4, "direction");
}

static void segmentHitsCircle()
{
	sf::Vector2f hit;
	check(PhysicsUtils::segmentIntersectsCircle({ -10, 0 }, { 10, 0 }, { 0, 0 }, 2, hit) && std::abs(hit.x + 2) < 1e-4f, "segment enters circle");
	check(!PhysicsUtils::segmentIntersectsCircle({ -10, 3 }, { 10, 3 }, { 0, 0 }, 2, hit), "segment misses circle");
	check(!PhysicsUtils::segmentIntersectsCircle({ -10, 0 }, { -5, 0 }, { 0, 0 }, 2, hit), "segment stops short");
}

static void plannedSystemsAreOrdered()
{
	for (int planets = 1; planets <= 10; ++planets)
	{
		const auto plan = Space::planStableSystem(1000, planets, 3000);
		check(plan.planetCount == static_cast<int>(plan.orbits.size()) || !plan.orbits.empty(), "plan has orbits");
		const double spacing = planets <= 4 ? 3.39 : 3.99;
		for (size_t i = 1; i < plan.orbits.size(); ++i)
		{
			const double inner = plan.orbits[i - 1], outer = plan.orbits[i];
			const auto heaviest = [&plan](double orbit) {
				return orbit < plan.habitableOrbit * 0.999 ? plan.otherMassMax : orbit > plan.habitableOrbit * 1.001 ? plan.outerMassMax : plan.habitableMassMax; };
			const double hill = std::cbrt((heaviest(inner) + heaviest(outer)) / (3 * plan.starMass)) * (inner + outer) / 2;
			check(outer - inner > spacing * hill, "orbits increase outwards, with room for the heaviest planets");
		}
		if (!plan.orbits.empty())
			check(plan.orbits.front() > RocheLimit::zonesFor(Planet(50), Planet(plan.starMass)).shedding, "innermost orbit is outside the shedding zone");
	}
}

static void plannedSystemsFitTheirCircle()
{
	bool moon = false, belt = false;
	for (double radius = 20; radius <= 6000; radius += 1)
	{
		const auto plan = Space::planStableSystem(130 * std::cbrt(radius), 4, radius);
		for (const double orbit : plan.orbits)
			check(orbit <= (plan.hasAsteroidBelt ? plan.beltInner : radius), "planets are inside the circle and the belt");
		check(plan.beltOuter <= radius && plan.moonOrbit <= radius, "belt and moon are inside the circle");
		check(Planet(plan.starMass).getRadius() <= radius, "so is the centre");
		check((plan.planetCount > 0) == (plan.habitableOrbit > 0), "planets only with a habitable world");
		if (plan.planetCount > 0) // once there, they stay in every bigger circle
		{
			check(plan.hasMoon || !moon, "no moon is lost in a bigger circle");
			check(plan.hasAsteroidBelt || !belt, "nor the belt");
			moon = plan.hasMoon;
			belt = plan.hasAsteroidBelt;
		}
	}
	check(moon && belt, "big circles have both");
}

static void plannedSystemsFillTheirCircle()
{
	for (const auto& [radius, planets] : { std::pair{ 1000.0, 3 }, { 1500.0, 3 }, { 2000.0, 4 }, { 4000.0, 4 }, { 6000.0, 5 }, { 10000.0, 6 } })
	{
		const auto plan = Space::planStableSystem(130 * std::cbrt(radius), planets, radius);
		check(plan.planetCount == planets && plan.beltOuter == radius,
			"all planets and the belt at the edge of a circle of " + std::to_string(radius));
	}
}

static void sameSeedSameNumbers()
{
	simrng::seed(42); const auto a = simrng::engine()();
	simrng::engine()();
	simrng::seed(42); const auto b = simrng::engine()();
	check(a == b, "reseeding restarts the sequence");
}

static void storedOptionsAreKeptInRange()
{
	const auto folder = std::filesystem::temp_directory_path() / "gravity-unit-options";
	std::filesystem::create_directories(folder / "Gravity-Simulator");
	std::ofstream(folder / "Gravity-Simulator" / "options.json") << "{\"fuel_burn_rate\": 25, \"autobound_size\": 999999}";
	const char* before = std::getenv("APPDATA");
	const std::string appData = before ? before : "";
	_putenv_s("APPDATA", folder.string().c_str());
	{
		sf::RenderWindow window(testmode::createHiddenWindow(100, 100));
		tgui::Gui gui{ window };
		const Space space;
		check(space.config.fuel_burn_rate == 10, "stored fuel burn is at most 10x");
		check(space.config.autobound_size == AUTOBOUND_SIZE_MAX, "stored bound size is clamped");
	}
	_putenv_s("APPDATA", appData.c_str());
	std::filesystem::remove_all(folder);
}

// The commands that use the interface, asked of a game that was not started with --test.
// Loading a scene deletes the old dust through this type, else the lists in it are never freed.
static void oldDustIsFreed()
{
	check(std::has_virtual_destructor_v<IParticleContainer>, "IParticleContainer has a virtual destructor");
}

static void normalGameKeepsItsMouse()
{
	sf::RenderWindow window(testmode::createHiddenWindow(100, 100));
	tgui::Gui gui{ window };
	Space space;
	sf::View view;
	UdpCommandServer server(0);
	sf::UdpSocket script;
	check(server.start() && script.bind(sf::Socket::AnyPort) == sf::Socket::Done, "sockets open");
	script.setBlocking(false);

	for (const std::string command : { "MOUSE MOVE 5 5", "MOUSE CLICK", "KEYDOWN UP", "KEYUP UP", "UI LIST", "UI CLICK clear_button" })
	{
		script.send(command.data(), command.size(), sf::IpAddress::LocalHost, server.getPort());
		char reply[100];
		std::size_t size = 0;
		sf::IpAddress sender;
		unsigned short port;
		for (int i = 0; i < 200 && size == 0; ++i)
		{
			server.waitForCommand(std::chrono::milliseconds(10));
			server.processCommands(space, view, window, gui);
			script.receive(reply, sizeof(reply), size, sender, port);
		}
		check(std::string(reply, size) == "ERR only in --test", command + " is refused: " + std::string(reply, size));
	}
	check(!input::isBusy(), "nothing was queued");
}

// Two bodies on a circular orbit, off centre and moving, with the second one on the x axis.
static std::pair<lagrange::Body, lagrange::Body> circularPair(double ratio, double direction, double distance = 300)
{
	const double mass = 1000, light = mass / ratio;
	const double speed = direction * std::sqrt(G * (mass + light) / distance);
	return { { 70, -40, 0.3, 0.2 - speed * light / (mass + light), mass, 20 },
		{ 70 + distance, -40, 0.3, 0.2 + speed * mass / (mass + light), light, 1 } };
}

static void nothingPullsAtLagrangePoints()
{
	for (const double ratio : { 1.0, 2.0, 24.0, 50.0, 1000.0, 4000.0 })
	for (const double direction : { 1.0, -1.0 })
	{
		const auto [a, b] = circularPair(ratio, direction);
		const auto points = lagrange::points(a, b);
		const double centerX = (a.mass * a.x + b.mass * b.x) / (a.mass + b.mass);
		const double turning = (b.yv - a.yv) / (b.x - a.x);
		for (int i = 0; i < 5; ++i)
		{
			const std::string name = "L" + std::to_string(i + 1) + " at 1:" + std::to_string(static_cast<int>(ratio));
			const auto& p = points[i];
			double x = turning * turning * (p.x - centerX), y = turning * turning * (p.y - a.y);
			const double scale = turning * turning * (b.x - a.x);
			for (const auto& body : { a, b })
			{
				const double d = std::hypot(body.x - p.x, body.y - p.y);
				x += G * body.mass * (body.x - p.x) / (d * d * d);
				y += G * body.mass * (body.y - p.y) / (d * d * d);
			}
			check(std::hypot(x, y) < 1e-6 * scale, name + " has no net pull");
			near(p.confidence, 1, 1e-6, name + " confidence");
			check(p.stable == (i >= 3 && ratio >= 25), name + " stable or not");
		}
		check(a.x < points[0].x && points[0].x < b.x && points[1].x > b.x && points[2].x < a.x, "L1 between, L2 and L3 outside");
		check(points[3].y * direction > a.y * direction && points[4].y * direction < a.y * direction, "L4 ahead, L5 behind");
	}
}

static void lagrangePointsMatchKnownValues()
{
	// Earth and Moon, from the literature: distance 1, centre of mass at 0.
	const double mu = 0.012150585;
	const auto points = lagrange::points({ -mu, 0, 0, 0, 1 - mu, 0 }, { 1 - mu, 0, 0, std::sqrt(G), mu, 0 });
	near(points[0].x, 0.836915, 1e-5, "Earth-Moon L1");
	near(points[1].x, 1.155682, 1e-5, "Earth-Moon L2");
	near(points[2].x, -1.005063, 1e-5, "Earth-Moon L3");
	near(points[3].x, 0.5 - mu, 1e-6, "Earth-Moon L4 x");
	near(points[3].y, std::sqrt(0.75), 1e-6, "Earth-Moon L4 y");
}

static void lagrangePointsFadeWhenWrong()
{
	auto [a, b] = circularPair(50, 1);
	auto confidence = [&](int point, const std::vector<lagrange::Body>& others = {}) {
		return lagrange::points(a, b, others)[point - 1].confidence;
	};
	check(confidence(4, { { 500, 300, 0, 0, 0.01, 1 } }) > 0.99, "a light body elsewhere does not matter");
	const auto l4 = lagrange::points(a, b)[3];
	check(confidence(4, { { l4.x, l4.y, 0, 0, 0.01, 1 } }) > 0.99, "nor one resting at the point");
	check(confidence(4, { { 70, 40000, 0, 0, 5000, 1 } }) > 0.9, "a star that pulls the whole pair along does not matter");
	const double some = confidence(4, { { 70, 1300, 0, 0, 1000, 1 } });
	check(some > 0.1 && some < 0.95, "another star further out fades the points");
	check(confidence(4, { { 370, 300, 0, 0, 1000, 1 } }) < 0.05, "a star next to the pair hides them");

	const double speed = b.yv - a.yv;
	double previous = 1.0;
	for (const double factor : { 1.05, 1.15, 1.25, 1.35 }) // eccentricity 0.1 to 0.8
	{
		b.yv = a.yv + factor * speed;
		check(confidence(4) < previous, "fades more the less circular the orbit is");
		previous = confidence(4);
	}
	b.yv = a.yv + 1.5 * speed;
	check(confidence(4) == 0.0, "no points when the bodies fly apart");
	b.yv = a.yv;
	check(confidence(4) == 0.0, "no points when the bodies fall together");

	b.yv = a.yv + speed;
	b.radius = 80;
	check(confidence(1) == 0.0 && confidence(4) > 0.99, "L1 inside the light body");
	check(lagrange::points(a, a)[0].confidence == 0.0, "two bodies in the same place");
}

static void partnerIsTheStrongestPull()
{
	auto body = [](int id, double mass, double x) {
		Planet p(mass, x, 0);
		p.giveID(id);
		return p;
	};
	std::vector<Planet> planets{ body(1, 1000, 0), body(2, 1, 600), body(3, 0.01, 622) };
	auto partner = [&](int index) { return findStrongestAttractor(planets, planets[index]); };
	check(partner(2) == 1, "a moon goes with the star where the star pulls harder");
	planets[2] = body(3, 0.01, 610);
	check(partner(2) == 2, "a moon closer to its planet goes with the planet");
	check(partner(1) == 1, "planet goes with the star");
	check(partner(0) == 2, "star goes with the planet that pulls it most");
	planets[1].markForRemoval();
	check(partner(0) == 3, "not with a body that is gone");
	planets.resize(1, planets[0]);
	check(partner(0) == -1, "alone");
}

static void partnerDoesNotFlicker()
{
	SteadyPartner partner;
	partner.update(1, false, 0.02);
	check(partner.get() == 1, "the first one is taken at once");
	for (int i = 0; i < 200; ++i)
	{
		partner.update(i % 2 ? 1 : 2, true, 0.1);
		check(partner.get() == 1, "no switching back and forth");
	}
	for (int i = 0; i < 5; ++i)
		partner.update(2, true, 0.1);
	check(partner.get() == 1, "not at once");
	partner.update(2, true, 0.11);
	check(partner.get() == 2, "switches when the new one stays stronger");
	partner.update(3, false, 0.02);
	check(partner.get() == 3, "at once when the old one is gone");
	partner.update(-1, true, 0.02);
	check(partner.get() == -1, "nothing left");
}

static void onlyFallingMatterHits()
{
	const double gm = G * 4000, radius = 18, distance = 80;
	const auto circling = static_cast<float>(std::sqrt(gm / distance)), escaping = 1.5f * circling;
	const sf::Vector2f place(80, 0);
	check(!willHit(place, { 0, circling }, gm, radius), "a circle never hits");
	check(willHit(place, { 0, 0 }, gm, radius), "at rest it falls straight in");
	check(willHit(place, { 0, 0.3f * circling }, gm, radius), "a narrow orbit hits");
	check(!willHit(place, { escaping, 0 }, gm, radius), "leaving for good");
	check(willHit(place, { -escaping, 0 }, gm, radius), "straight at it");
	check(!willHit(place, { -escaping, escaping }, gm, radius), "passing by");
	check(willHit({ 10, 0 }, { 9, 9 }, gm, radius), "already there");
}

static void effectsAgeWithTheSimulation()
{
	Explosion explosion{ { { 0, 0 }, { 2, 0 }, 3 }, 10.0 };
	for (int i = 0; i < 3; ++i)
	{
		check(!explosion.isOver(), "an explosion lasts its lifetime");
		explosion.update(0.5f);
	}
	check(explosion.isOver(), "and not longer");
	near(explosion.position.x, 3.0, 1e-6, "it moves with what exploded");
}

static void ribbonsHaveEvenWidth()
{
	const std::vector<sf::Vector2f> line = { { 0, 0 }, { 10, 0 }, { 10, 0 }, { 20, 0 }, { 30, 0 } }; // one point twice
	std::vector<sf::Vertex> strip;
	const auto add = [&] { appendRibbon(strip, line.size(), 1.5f, { -100, -100, 200, 200 }, [&](std::size_t i) { return line[i]; }, [](std::size_t) { return sf::Color::White; }); };
	add();
	check(strip.size() == 2 * line.size(), "two corners for each point");
	for (std::size_t i = 0; i < strip.size(); i += 2)
		near(std::hypot(strip[i].position.x - strip[i + 1].position.x, strip[i].position.y - strip[i + 1].position.y), 3.0, 1e-5, "width of a ribbon");
	add();
	check(strip.size() == 4 * line.size() + 2, "a second ribbon in the same strip");
}

// What is left out must not change the rest.
static void ribbonsAreOnlyMadeInView()
{
	std::vector<sf::Vector2f> line; // a wave that leaves the view and comes back
	for (int i = 0; i < 200; ++i)
		line.push_back({ i * 1.0f, 40.0f * std::sin(i * 0.1f) });
	const auto make = [&](sf::FloatRect view)
	{
		std::vector<sf::Vertex> strip;
		appendRibbon(strip, line.size(), 1.5f, view, [&](std::size_t i) { return line[i]; }, [](std::size_t i) { return sf::Color(static_cast<sf::Uint8>(i), 0, 0); });
		return strip;
	};
	const auto all = make({ -100, -100, 400, 400 }), some = make({ 0, 20, 200, 100 });
	std::map<int, std::vector<sf::Vector2f>> corners; // of each point, by its colour
	for (std::size_t i = 0; i < some.size(); ++i)
		corners[some[i].color.r].push_back(some[i].position);
	check(corners.size() > 40 && corners.size() < 120, "part of the ribbon is made: " + std::to_string(corners.size()));
	for (int i = 0; i < 200; ++i)
	{
		if (line[i].y >= 20.0f)
			check(corners.count(i) == 1, "a point in view is in the ribbon");
		if (corners.count(i))
			for (const sf::Vector2f corner : corners[i])
				check(corner == all[2 * i].position || corner == all[2 * i + 1].position, "its corners are where they always are");
	}
	check(make({ 0, 500, 200, 100 }).empty(), "nothing out of view");
}

static void dustSeenInAnyPictureIsSpared()
{
	const auto left = [](const std::vector<sf::FloatRect>& views)
	{
		DecimatedLegacyParticleContainer dust;
		for (const float x : { 0.0f, 1000.0f, 5000.0f })
			dust.add_particle({ x, 0 }, {}, 2, 6000, 300, false, 0.0);
		check(dust.remove_spent(1, views, DUST_YOUNG + 1000) == 1, "one is removed");
		const std::string rest = dust.dumpParticles();
		return std::string(rest.find("\"x\":0,") != std::string::npos ? "a" : "") + (rest.find("\"x\":1000,") != std::string::npos ? "b" : "")
			+ (rest.find("\"x\":5000,") != std::string::npos ? "c" : "");
	};
	const sf::FloatRect here(-50, -50, 100, 100), there(4950, -50, 100, 100);
	check(left({ here }) == "ab", "the farthest goes first");
	check(left({ here, there }) == "ac" && left({ there, here }) == "ac", "unless another picture shows it");
}

static void dustGlowsInTheColourOfItsHeat()
{
	LegacyParticle dust({}, {}, 2, 1e9, 3000, false, 0.0, INNER_HEAT);
	for (int i = 0; i < 50; ++i)
	{
		check(dust.get_glow_color() == heat_color(dust.get_shown_temp()), "colour of glowing dust");
		dust.absorb_heat(i % 7 * 100.0);
		dust.cool_down(50);
	}
}

static void heatColorsAreBlackbodyColors()
{
	// The colours of stars since v1.4.
	const struct { double temperature; int r, g, b; } stars[] = {
		{ 1600, 255, 118, 0 }, { 2800, 255, 155, 51 }, { 3000, 255, 162, 60 }, { 3700, 255, 180, 107 }, { 4500, 255, 206, 146 },
		{ 5500, 255, 219, 186 }, { 6000, 255, 228, 204 }, { 6500, 255, 238, 222 }, { 7200, 255, 249, 251 }, { 8000, 240, 241, 255 },
		{ 9000, 227, 233, 255 }, { 10000, 214, 225, 255 }, { 11000, 207, 218, 255 }, { 12000, 200, 213, 255 },
		{ 13000, 191, 211, 255 }, { 28000, 191, 211, 255 } };
	for (const auto& s : stars)
	{
		const sf::Color c = heat_color(s.temperature);
		check(std::abs(c.r - s.r) <= 1 && std::abs(c.g - s.g) <= 1 && std::abs(c.b - s.b) <= 1,
			"star colour at " + std::to_string(s.temperature));
	}

	const sf::Color red = heat_color(900), orange = heat_color(1600), white = heat_color(7000), blue = heat_color(12000);
	check(red.r > 4 * red.g && red.r < 200, "dark red at 900 K");
	check(orange.r == 255 && orange.g > 90 && orange.g < 150 && orange.b < 40, "orange at 1,600 K");
	check(std::min({ white.r, white.g, white.b }) > 235, "nearly white at 7,000 K");
	check(blue.b == 255 && blue.r < 210, "blue-white at 12,000 K");
	for (double t = 700; t < 13000; t += 50) // hotter is never redder
	{
		const sf::Color a = heat_color(t), b = heat_color(t + 50);
		check(b.g * (a.r + 1) + 255 >= a.g * b.r && (b.b + 1) * a.r + 255 >= a.b * b.r, "redder above " + std::to_string(t));
	}

	const sf::Color own(10, 200, 30);
	check(heated_color(own, 400) == own, "a cold body keeps its colour");
	check(heated_color(own, 1200) == heat_color(1200), "a hot body has only the colour of its heat");
}

// At distance 300 from a mass of 1000, moving across at a multiple of the speed of a circle.
static OrbitPath pathAt(double factor, double reach = 1000)
{
	return orbitPath({ 300, 0 }, { 0, factor * std::sqrt(G * 1000 / 300) }, 1000, reach);
}

static void orbitPathsMatchKnownShapes()
{
	const auto distance = [](const OrbitPath& path, double t) { return std::hypot(path.at(t).x, path.at(t).y); };

	const OrbitPath circle = pathAt(1);
	check(circle.closed && circle.eccentricity < 1e-9, "circle");
	for (double t = -circle.end; t < circle.end; t += 0.1)
		near(distance(circle, t), 300, 1e-9, "circle radius");

	const OrbitPath ellipse = pathAt(std::sqrt(1.5)); // starts at its nearest place
	check(ellipse.closed, "ellipse is closed");
	near(ellipse.eccentricity, 0.5, 1e-9, "ellipse eccentricity");
	near(ellipse.at(0).x, 300, 1e-9, "nearest place of the ellipse");
	near(ellipse.at(ellipse.end).x, -900, 1e-9, "farthest place of the ellipse");
	near(ellipse.halfWidth, 600 * std::sqrt(0.75), 1e-9, "ellipse width");

	const OrbitPath fall = pathAt(0.01); // starts at its farthest place
	check(fall.closed && fall.eccentricity > 0.999 && fall.halfWidth < 3, "almost straight fall is a needle");
	near(fall.at(fall.end).x, 300, 1e-6, "the needle starts at the body");
	check(fall.nearest < 0.1, "and reaches the other body");
	near(pathAt(0).at(PI).x, 300, 1e-9, "straight fall");
	near(pathAt(0).nearest, 0, 1e-9, "straight fall ends at the other body");

	const OrbitPath escape = pathAt(2, 5000);
	check(!escape.closed && escape.eccentricity > 1, "escape is open");
	near(escape.at(0).x, 300, 1e-9, "nearest place of the escape");
	near(distance(escape, escape.end), 5000, 1e-6, "escape is followed as far as asked");
	near(distance(escape, -escape.end), 5000, 1e-6, "also where it came from");

	// At escape speed the path is a parabola: at height y it has fallen back y^2 / 1200.
	for (const double factor : { std::sqrt(2.0), std::sqrt(2.0) * (1 - 1e-13), std::sqrt(2.0) * (1 + 1e-13) })
	{
		const OrbitPath parabola = pathAt(factor, 5000);
		const auto p = parabola.at(300 / parabola.halfWidth);
		near(p.y, 300, 1e-6, "parabola, across");
		near(p.x, 300 - 75, 1e-3, "parabola, along");
	}

	check(orbitPath({ 0, 0 }, { 1, 0 }, 1000, 100).size == 0.0, "no path for two bodies in the same place");
	check(orbitPath({ 100, 0 }, { 1, 0 }, 0, 100).size == 0.0, "no path without mass");
}

static void orbitPathGoesThroughTheBody()
{
	const double circular = std::sqrt(G * 1000 / 300);
	for (const double speed : { 0.05, 0.5, 1.0, 1.3, 1.41, 1.5, 3.0 })
	for (double direction = 0.1; direction < 2 * PI; direction += 0.4)
	{
		const sf::Vector2<double> body(180, -240);
		const OrbitPath path = orbitPath(body, { speed * circular * std::cos(direction), speed * circular * std::sin(direction) }, 1000, 1000);
		// The distance grows with |t| on both sides, so the place at 300 is found by halving.
		double best = 1e9;
		for (const double side : { -1.0, 1.0 })
		{
			double from = 0, to = path.end;
			for (int i = 0; i < 100; ++i)
			{
				const double middle = (from + to) / 2;
				const auto p = path.at(side * middle);
				(std::hypot(p.x, p.y) < 300 ? from : to) = middle;
			}
			const auto p = path.at(side * from) - body;
			best = std::min(best, std::hypot(p.x, p.y));
		}
		check(best < 1e-4, "body is " + std::to_string(best) + " from its path at speed " + std::to_string(speed));
	}
}

static double partsSum(const Composition& c)
{
	double total = 0;
	for (const double share : c.body) total += share;
	return total;
}

// The kind of a world with nothing remarkable inside, in a place that a star keeps warm.
static WorldClass kind(const Composition& made, double mass, BodyType type, double temp, double air = -1, WorldClass before = WorldClass::None)
{
	PlanetState p;
	p.mass = mass;
	p.surface = temp;
	p.core = 1000;
	p.made = made;
	const double pressure = made.pressure();
	if (air >= 0)
		for (double& gas : p.made.air) gas = pressure > 0 ? gas / pressure * air : air / Composition::AIRS;
	return PlanetRules::kindOf(p, before, 280, type == GASGIANT);
}

static void rolledWorldsStayInTheirClass()
{
	std::default_random_engine dice(1);
	for (const BodyType type : { ROCKY, TERRESTRIAL, GASGIANT })
		for (const double mass : { 0.01, 5.0, 40.0, 150.0, 350.0 })
			for (int i = 0; i < 2000; ++i)
			{
				const Composition c = chooseComposition(type, mass, i % 500, dice);
				const double core = chooseCore(c, mass, i % 500, dice);
				if (std::abs(partsSum(c) - 1.0) > 1e-9 || !c.known() || c.body[Composition::ISOTOPES] <= 0 || !(c.pressure() <= 600.0) || !(core >= 0 && core <= 20000))
					return check(false, "a rolled composition is not right");
			}
	check(!chooseComposition(BLACKHOLE, 5000, 300, dice).known(), "black holes have no composition");
	check(chooseComposition(STAR, 1000, 300, dice).body[Composition::GAS] == 1.0, "stars are gas");
	check(classFromName("gold WORLD") == WorldClass::Gold && !classFromName("") && !classFromName("Gold"), "class names");

	// No roll of a recipe falls into another class. Lava, steam, ice and greenhouse need their temperature.
	for (int i = 0; i < 5000; ++i)
	{
		const WorldClass light = kind(chooseComposition(ROCKY, 5, 500, dice), 5, ROCKY, 500);
		check(light == WorldClass::Rock || light == WorldClass::Desert || light == WorldClass::Iron || light == WorldClass::Carbon || light == WorldClass::Sulphur || isSuperRare(light), "hot rocky class");
		const WorldClass living = kind(chooseHabitableComposition(dice), 30, TERRESTRIAL, 298);
		check(living == WorldClass::EarthLike || living == WorldClass::Ocean, "habitable class");
		const WorldClass giant = kind(chooseComposition(GASGIANT, 150, 100, dice), 150, GASGIANT, 100);
		check(giant == WorldClass::JupiterLike || giant == WorldClass::NeptuneLike, "giant class");
	}
}

// Volumes add up, and the radius is cbrt(mass) / density.
static void worldsAreAsLargeAsWhatTheyAreMadeOf()
{
	const auto radius = [](WorldClass kind) {
		Planet world(55);
		world.setComposition(typicalComposition(kind));
		return world.getRadius();
	};
	using enum WorldClass;
	const double rock = radius(Rock);
	near(radius(EarthLike), std::cbrt(55.0) / 0.5, 1e-9, "Earth has the size it always had");
	near(worldDensity({}), 0.5, 1e-12, "so has what is not known");
	near(radius(Iron) / rock, 0.87, 0.02, "iron worlds are small");
	near(radius(Gold) / rock, 0.88, 0.02, "gold worlds too");
	near(radius(Ocean) / rock, 1.11, 0.02, "ocean worlds are large");
	near(radius(Ice) / rock, 1.11, 0.02, "ice worlds too");
	near(radius(GasDwarf), std::cbrt(55.0) / 0.5, 0.03, "gas makes no difference");

	for (int part = 0; part < Composition::PARTS; ++part)
	{
		Composition pure;
		pure.body[part] = 1.0;
		const double size = 0.5 / worldDensity(pure);
		check(size > 0.7 && size < 1.4, std::string("nothing extreme: ") + Composition::PART_NAMES[part]);
		Planet body(55), giant(200);
		body.setComposition(pure);
		giant.setComposition(pure);
		near(body.getRadius(), std::cbrt(55.0) / worldDensity(pure), 1e-9, "a body follows it");
		near(giant.getRadius(), std::cbrt(200.0) / 0.3, 1e-9, "a giant does not");
	}
	Composition gas;
	gas.body[Composition::GAS] = 1.0;
	near(worldDensity(gas), 0.5, 1e-12, "pieces of torn giants and stars have the size they always had");

	std::default_random_engine dice(1);
	double largest = 0.0;
	for (int i = 0; i < 40000; ++i)
		for (const double mass : { 0.005, 8.0, 40.0 })
			largest = std::max(largest, 0.5 / worldDensity(chooseComposition(mass < ROCKYLIMIT ? ROCKY : TERRESTRIAL, mass, 40.0 + i % 400, dice)));
	check(largest <= LARGEST_WORLD && largest > 0.97 * LARGEST_WORLD, "the largest of all: " + std::to_string(largest));
}

// Whatever changes the mix changes the size at once, and evenly.
static void sizeFollowsTheMix()
{
	Planet world(40), moon(8);
	world.setComposition(typicalComposition(WorldClass::Rock));
	moon.setComposition(typicalComposition(WorldClass::IcyAsteroid));
	const auto fits = [](const Planet& p) { return std::abs(p.getRadius() - std::cbrt(p.getMass()) / worldDensity(p.getComposition())) < 1e-9; };
	moon.becomeAbsorbedBy(world);
	check(fits(world) && world.getRadius() > 1.01 * Planet(48).getRadius(), "an impact of ice");

	// Near a star without a field: the sea is lost.
	Planet wet(30);
	Composition made = typicalComposition(WorldClass::Ocean);
	made.air = {};
	wet.setComposition(made);
	wet.setWarmth(700);
	wet.setStarlight(5700);
	const double before = wet.getRadius();
	double last = before, step = 0.0;
	for (int i = 0; i < 20000; ++i)
	{
		wet.setTemp(700);
		wet.update_planet_sim(20);
		check(wet.getRadius() <= last * (1 + 1e-12), "it only shrinks");
		step = std::max(step, last - wet.getRadius());
		last = wet.getRadius();
	}
	check(fits(wet) && wet.getComposition().body[Composition::WATER] < 0.05 && last < 0.93 * before, "a world without its sea is smaller");
	check(step < 0.001 * before, "slowly");

	// A shedding body loses its gas and water first.
	Planet dwarf(60);
	dwarf.setComposition(typicalComposition(WorldClass::GasDwarf));
	last = dwarf.getRadius();
	while (dwarf.getMass() > 20)
	{
		dwarf.splitOff(0.05);
		check(dwarf.getRadius() < last && dwarf.getRadius() > 0.99 * last, "no jump while it sheds");
		last = dwarf.getRadius();
	}
	check(fits(dwarf) && dwarf.getRadius() < std::cbrt(20.0) / 0.5, "only the dense core is left");
}

static void raritiesMatchTheTables()
{
	std::default_random_engine dice(7);
	constexpr int ROLLS = 100000;
	const auto count = [&](BodyType type, double mass, double place, double temp) {
		std::array<int, static_cast<size_t>(WorldClass::Count)> counts{};
		for (int i = 0; i < ROLLS; ++i)
			++counts[static_cast<size_t>(kind(chooseComposition(type, mass, place, dice), mass, type, temp))];
		return [counts](WorldClass c) { return counts[static_cast<size_t>(c)]; };
	};
	const auto expect = [](int found, double chance, const std::string& what) {
		const double expected = ROLLS * chance, tolerance = 5 * std::sqrt(expected);
		check(std::abs(found - expected) < tolerance, what + ": " + std::to_string(found) + ", expected " + std::to_string(expected));
	};
	constexpr double ORDINARY = 1.0 - 1.0 / 600 - 1.0 / 800 - 1.0 / 1000;

	const auto mild = count(TERRESTRIAL, 30, 280, 290);
	expect(mild(WorldClass::EarthLike), 0.45 * ORDINARY, "mild earth-like");
	expect(mild(WorldClass::Ocean), 0.25 * ORDINARY, "mild ocean");
	expect(mild(WorldClass::Desert), 0.20 * ORDINARY, "mild desert");
	expect(mild(WorldClass::Iron), 0.05 * ORDINARY, "mild iron");
	expect(mild(WorldClass::Carbon), 0.05 * ORDINARY, "mild carbon");
	expect(mild(WorldClass::Diamond), 1.0 / 600, "diamond");
	expect(mild(WorldClass::Ruby), 1.0 / 800, "ruby");
	expect(mild(WorldClass::Gold), 1.0 / 1000, "gold");
	const auto cold = count(ROCKY, 5, 150, 150);
	expect(cold(WorldClass::Ice), 0.65 * ORDINARY, "cold ice");
	expect(cold(WorldClass::Rock) + cold(WorldClass::Desert), 0.15 * ORDINARY, "cold rock");
	expect(cold(WorldClass::Sulphur), 0.05 * ORDINARY, "cold sulphur");
	const auto frozen = count(ROCKY, 5, 95, 95);
	expect(frozen(WorldClass::Methane), 0.15 * ORDINARY, "methane worlds far out");
	const auto asteroids = count(ROCKY, 4.99, 100, 100);
	expect(asteroids(WorldClass::IcyAsteroid), 0.55, "icy asteroids");
	expect(asteroids(WorldClass::Asteroid), 0.25, "stony asteroids");
	expect(asteroids(WorldClass::Diamond) + asteroids(WorldClass::Ruby) + asteroids(WorldClass::Gold), 0.1 * (1 - ORDINARY), "rare asteroids");
	const auto giants = count(GASGIANT, 300, 100, 100);
	expect(giants(WorldClass::NeptuneLike), 0.10, "heavy worlds like Neptune");
	check(giants(WorldClass::Diamond) + giants(WorldClass::Gold) + giants(WorldClass::Ruby) == 0, "giants are not super rare worlds");
	const auto space = count(TERRESTRIAL, 30, 0, 290);
	expect(space(WorldClass::EarthLike), 0.15 * ORDINARY, "far from any star, the zone is rolled");

	for (int id = 0; id < 20000; ++id)
	{
		const Composition c = defaultComposition(ROCKY, 5, 100, false, id);
		check(!isSuperRare(kind(c, 5, ROCKY, 100)) && c == defaultComposition(ROCKY, 5, 100, false, id), "default composition");
	}
}

static void matterIsNeitherMadeNorLost()
{
	std::default_random_engine dice(3);
	for (int i = 0; i < 3000; ++i)
	{
		const Composition a = chooseComposition(TERRESTRIAL, 40, 100, dice), b = chooseComposition(GASGIANT, 200, 250, dice);
		const Composition both = mixed(a, 40, b, 200);
		Composition rest = both;
		const double taken = 240 * i / 3000.0 + 0.01;
		const Composition part = takeOuter(rest, 240, taken);
		constexpr int PIECES = 11;
		std::array<Composition, PIECES> pieces;
		for (int n = 0; n < PIECES; ++n)
			pieces[n] = piece(both, n, PIECES);
		for (int p = 0; p < Composition::PARTS; ++p)
		{
			const double whole = both.body[p] * 240;
			near(a.body[p] * 40 + b.body[p] * 200 + 1, whole + 1, 1e-12, "mixing");
			near(rest.body[p] * (240 - taken) + part.body[p] * taken + 1, whole + 1, 1e-11, "taking outer layers");
			double sum = 0;
			for (const auto& one : pieces) sum += one.body[p] * 240 / PIECES;
			near(sum + 1, whole + 1, 1e-12, "pieces");
		}
		for (const auto& one : pieces) near(partsSum(one), 1, 1e-12, "sum of a piece");
	}

	Composition giant = typicalComposition(WorldClass::JupiterLike);
	const Composition coat = takeOuter(giant, 200, 100);
	near(coat.body[Composition::GAS], 1, 1e-12, "gas goes first");
	takeOuter(giant, 100, 90);
	near(giant.body[Composition::GAS] + giant.body[Composition::WATER] + 1, 1, 1e-9, "a giant can lose all but its core");
}

static void carbonNeverBecomesDiamond()
{
	std::default_random_engine dice(5);
	int found = 0;
	for (int i = 0; i < 20000; ++i)
	{
		const Composition a = chooseComposition(ROCKY, 5, 500, dice, false), b = chooseComposition(ROCKY, 0.01, 500, dice, false);
		if (a.body[Composition::CARBON] < 0.3) continue;
		++found;
		Composition merged = mixed(a, 5, b, i % 5);
		takeOuter(merged, 5 + i % 5, 2);	// also not when its water is gone
		check(!isSuperRare(kind(merged, 10, ROCKY, 300)), "carbon became diamond");
		check(!isSuperRare(kind(piece(merged, i % 7, 7), 3, ROCKY, 300)), "a piece of carbon became diamond");
	}
	check(found > 500, "enough carbon worlds");
	const Composition diamond = typicalComposition(WorldClass::Diamond);
	check(kind(mixed(diamond, 5, typicalComposition(WorldClass::Carbon), 5), 10, ROCKY, 300) == WorldClass::Diamond, "half a diamond");
}

// The sliders of the object editor
static void recipesGiveTheWorldBack()
{
	using C = Composition;
	for (int k = 1; k < static_cast<int>(WorldClass::Count); ++k)
	{
		const auto kind = static_cast<WorldClass>(k);
		const std::string name = className(kind);
		const C world = typicalComposition(kind);
		C again = world, byHand;	// every slider put where it stands already; and all of them from nothing
		double total = 1.0, handTotal = 0.0;
		for (int i = 0; i < C::PARTS; ++i)
		{
			const auto part = static_cast<C::Part>(i);
			const double position = recipePosition(part, world.body[i]);
			check((position == 0.0) == (world.body[i] == 0.0) && position < 0.8, name + ": a readable place for " + C::PART_NAMES[i]);
			setRecipeAmount(again, total, part, recipeAmount(part, position));
			if (position > 0.0)
				setRecipeAmount(byHand, handTotal, part, recipeAmount(part, position));
		}
		near(total, 1.0, 1e-9, name + ": all amounts together");
		for (int i = 0; i < C::PARTS; ++i)
		{
			near(again.body[i], world.body[i], 1e-9, name + ": there and back");
			near(byHand.body[i], world.body[i], 1e-9, name + ": made from nothing");
		}
		check(again.air == world.air, name + ": the air is left alone");
	}

	C made = typicalComposition(WorldClass::EarthLike);
	const C before = made;
	double total = 1.0;
	setRecipeAmount(made, total, C::WATER, recipeAmount(C::WATER, 1.0));
	check(made.body[C::WATER] > 0.75, "much water is mostly water");
	near(partsSum(made), 1.0, 1e-9, "shares");
	for (const auto part : { C::ROCK, C::IRON, C::ISOTOPES })
		near(recipePosition(part, made.body[part] * total), recipePosition(part, before.body[part]), 1e-9, "the other sliders stay");
	setRecipeAmount(made, total, C::WATER, recipeAmount(C::WATER, 0.0));
	check(made.body[C::WATER] == 0.0, "none is none");
	for (int i = C::PARTS - 1; i >= 0; --i)
		setRecipeAmount(made, total, static_cast<C::Part>(i), 0.0);
	check(total == 0.0 && std::abs(made.body[C::ROCK] - 1.0) < 1e-9, "with nothing left the last mix stays");
	setRecipeAmount(made, total, C::GOLD, 0.1);
	near(made.body[C::GOLD], 1.0, 1e-12, "and the next one is all there is");

	std::default_random_engine dice(3);
	for (const WorldClass kind : MADE_OF_KINDS)
		check(madeOfKind(typicalComposition(kind), WorldClass::Ice) == kind, std::string("known by its mix: ") + className(kind));
	check(madeOfKind(chooseHabitableComposition(dice), WorldClass::SuperEarth) == WorldClass::EarthLike, "a heavy one");
	check(!madeOfKind(typicalComposition(WorldClass::IcyAsteroid), WorldClass::Ice), "not one of the list");
}

static void classesFollowTheRules()
{
	using enum WorldClass;
	const auto of = [](WorldClass recipe, double mass, BodyType type, double temp, double air = 0, WorldClass before = None) {
		return kind(typicalComposition(recipe), mass, type, temp, air, before);
	};
	const struct { WorldClass expected, found; } cases[] = {
		{ Ice, of(Ocean, 30, TERRESTRIAL, 200) }, { Ocean, of(Ice, 30, TERRESTRIAL, 300, 100) }, { Steam, of(Ocean, 30, TERRESTRIAL, 500, 100) },
		{ Lava, of(Ocean, 30, TERRESTRIAL, 1500) }, { Lava, of(Iron, 5, ROCKY, 1500) }, { Gold, of(Gold, 5, ROCKY, 5000) },
		{ EarthLike, of(EarthLike, 30, TERRESTRIAL, 298, 300) }, { SuperEarth, of(EarthLike, 80, TERRESTRIAL, 298, 300) },
		{ EarthLike, of(EarthLike, 5, ROCKY, 298, 100) }, { Asteroid, of(EarthLike, 4.99, ROCKY, 298, 100) }, { Steam, of(EarthLike, 5, ROCKY, 298) },
		{ Ice, of(EarthLike, 30, TERRESTRIAL, 100) }, { Steam, of(EarthLike, 30, TERRESTRIAL, 450, 300) }, { MegaEarth, of(EarthLike, 120, GASGIANT, 298) }, { SuperEarth, of(EarthLike, 119.9, TERRESTRIAL, 298, 300) },
		{ Greenhouse, of(Desert, 30, TERRESTRIAL, 500, 500) }, { Desert, of(Greenhouse, 30, TERRESTRIAL, 300, 500) },
		{ Desert, of(Rock, 30, TERRESTRIAL, 298, 100) }, { Rock, of(Rock, 30, TERRESTRIAL, 100) }, { Desert, of(Desert, 6, ROCKY, 200, 2) },
		{ Methane, of(Methane, 5, ROCKY, 95, 140) }, { Ice, of(Methane, 5, ROCKY, 160, 140) }, { Sulphur, of(Sulphur, 5, ROCKY, 400) },
		{ JupiterLike, of(JupiterLike, 200, GASGIANT, 100) }, { SuperJupiter, of(JupiterLike, 350, GASGIANT, 100) }, { HotGiant, of(JupiterLike, 350, GASGIANT, 900) },
		{ JupiterLike, of(JupiterLike, 20, GASGIANT, 100) }, { GasDwarf, of(JupiterLike, 20, TERRESTRIAL, 100) }, { NeptuneLike, of(NeptuneLike, 150, GASGIANT, 100) },
		{ Asteroid, of(Asteroid, 0.005, ROCKY, 200) }, { Asteroid, of(Asteroid, 4.99, ROCKY, 200) }, { Rock, of(Asteroid, 5, ROCKY, 200) }, { MetalAsteroid, of(MetalAsteroid, 0.005, ROCKY, 200) },
		{ IcyAsteroid, of(IcyAsteroid, 0.005, ROCKY, 200) }, { DarkAsteroid, of(DarkAsteroid, 0.005, ROCKY, 200) },
	};
	int line = 0;
	for (const auto& c : cases)
		check(c.expected == c.found, "class case " + std::to_string(line++) + " is " + className(c.found) + ", expected " + className(c.expected));

	PlanetState warm;
	warm.mass = 6;
	warm.made = typicalComposition(Radioactive);
	warm.core = PlanetRules::targetCore(warm);
	warm.surface = 60;
	check(PlanetRules::kindOf(warm, None, 0, false) == Radioactive && PlanetRules::kindOf(warm, None, 1000, false) == Ice, "a core counts when no star is warmer");

	// Swinging 9 K around a limit changes the class at most once, and 11 K changes it every time.
	const struct { WorldClass recipe; BodyType type; double mass, limit, air; } limits[] = {
		{ Ocean, TERRESTRIAL, 30, 273, 100 }, { Rock, ROCKY, 5, 1300, 0 }, { Ocean, TERRESTRIAL, 30, 1300, 0 },
		{ JupiterLike, GASGIANT, 200, 800, 0 }, { EarthLike, TERRESTRIAL, 30, 256, 300 }, { Greenhouse, TERRESTRIAL, 30, 350, 500 }, { Methane, ROCKY, 5, 125, 100 } };
	for (const auto& l : limits)
		for (const double swing : { 9.0, 11.0 })
		{
			WorldClass now = None;
			int changes = 0;
			for (int i = 0; i < 20; ++i)
			{
				const WorldClass next = of(l.recipe, l.mass, l.type, l.limit + (i % 2 ? swing : -swing), l.air, now);
				changes += i > 0 && next != now;
				now = next;
			}
			check(swing < 10 ? changes <= 1 : changes == 19, "class changes " + std::to_string(changes) + " times around " + std::to_string(l.limit));
		}
}

static void everyClassHasNameAndText()
{
	for (int i = 1; i < static_cast<int>(WorldClass::Count); ++i)
	{
		const auto c = static_cast<WorldClass>(i);
		const std::string name = className(c), text = classText(c);
		check(name.size() >= 4 && name.size() <= 20 && classFromName(name) == c, "name of class " + std::to_string(i));
		check(text.size() >= 20 && text.size() <= 70 && text.find('.') == text.size() - 1, "text of " + name + " is not one short sentence");
		check(std::all_of(text.begin(), text.end(), [](char l) { return l >= 32 && l < 127; }), "plain letters in " + name);
		near(partsSum(typicalComposition(c)), 1, 1e-9, "typical " + name);
	}
}

// ---------- The rules of planets (planet_state.h) ----------

// Just enough JSON for tests/planet_check_values.json: every number, text and null under its path, e.g. cases/0/start/air/2
class JsonValues
{
	std::string text;
	size_t at = 0;

	char next() { at = text.find_first_not_of(" \t\r\n", at); return at < text.size() ? text[at] : '\0'; }
	std::string quoted()
	{
		std::string out;
		for (++at; at < text.size() && text[at] != '"'; ++at)
		{
			if (text[at] != '\\') out += text[at];
			else out += text[++at] == 'n' ? '\n' : text[at];
		}
		++at;
		return out;
	}
	void read(const std::string& path)
	{
		const char first = next();
		if (first == '{' || first == '[')
		{
			++at;
			for (int n = 0; next() != '}' && text[at] != ']'; ++n)
			{
				if (text[at] == ',') ++at, next();
				const std::string key = first == '{' ? quoted() : std::to_string(n);
				if (first == '{') next(), ++at;	// the colon
				read(path.empty() ? key : path + "/" + key);
			}
			++at;
		}
		else if (first == '"')
			texts[path] = quoted();
		else
		{
			const size_t end = text.find_first_of(",]} \r\n", at);
			const std::string word = text.substr(at, end - at);
			if (word != "null") numbers[path] = std::stod(word);
			at = end;
		}
	}

public:
	std::map<std::string, double> numbers;
	std::map<std::string, std::string> texts;
	explicit JsonValues(const std::filesystem::path& file)
	{
		std::ifstream in(file, std::ios::binary);
		text.assign(std::istreambuf_iterator<char>(in), {});
		if (!text.empty()) read("");
	}
	double operator[](const std::string& path) const { const auto it = numbers.find(path); return it == numbers.end() ? 0.0 : it->second; }
};

static PlanetState readPlanet(const JsonValues& json, const std::string& path)
{
	PlanetState p;
	p.mass = json[path + "/mass"];
	p.surface = json[path + "/surface"];
	p.core = json[path + "/core"];
	p.light = json[path + "/light"];
	p.luck = json[path + "/luck"];
	for (int i = 0; i < Composition::PARTS; ++i) p.made.body[i] = json[path + "/parts/" + std::to_string(i)];
	for (int i = 0; i < Composition::AIRS; ++i) p.made.air[i] = json[path + "/air/" + std::to_string(i)];
	for (int i = 0; i < PLACES; ++i) p.life[i] = json[path + "/life/" + std::to_string(i)];
	return p;
}

static void sameWindow(const JsonValues& json, const std::string& at, const PlanetState& p, double warmth, const std::string& where)
{
	PlanetWords::Memory memory;
	const WorldClass kind = PlanetRules::kindOf(p, WorldClass::None, warmth, p.mass >= TERRESTRIALLIMIT);
	PlanetWords::Info info = PlanetWords::info(p, kind, memory, warmth);
	std::erase_if(info.bottom, [](const PlanetWords::Row& row) { return row.label == "Life is" || row.label == "Kind of life" || row.label == "Clouds"; }); // the lab does not have them
	// The game also has kinds of asteroids, with their own sentences.
	const bool asteroid = json.texts.at(at + "/top/0/1") == "Asteroid";
	if (!asteroid)
		check(info.about == json.texts.at(at + "/about"), where + ": about \"" + info.about + "\"");
	const auto same = [&](const std::vector<PlanetWords::Row>& rows, const std::string& block) {
		size_t i = 0;
		for (; json.texts.contains(at + "/" + block + "/" + std::to_string(i) + "/0"); ++i)
		{
			const std::string row = at + "/" + block + "/" + std::to_string(i);
			const std::string label = json.texts.at(row + "/0"), value = json.texts.at(row + "/1");
			const bool found = i < rows.size() && rows[i].label == label && (rows[i].value == value || (asteroid && label == "Type"));
			check(found, where + ", " + label + ": \"" + (i < rows.size() ? rows[i].value : "no row") + "\", expected \"" + value + "\"");
		}
		check(rows.size() == i, where + ": " + std::to_string(rows.size()) + " rows in " + block + ", expected " + std::to_string(i));
	};
	same(info.top, "top");
	same(info.bottom, "bottom");
}

// The file is written by tools/make_planet_check_values.py, from a copy of the lab with what the game has changed since.
static void planetsLiveAsInTheLab()
{
	const JsonValues json(std::filesystem::path(__FILE__).parent_path().parent_path() / "planet_check_values.json");
	int cases = 0;
	for (; json.texts.contains("cases/" + std::to_string(cases) + "/name"); ++cases)
	{
		const std::string c = "cases/" + std::to_string(cases), name = json.texts.at(c + "/name");
		PlanetState p = readPlanet(json, c + "/start");
		if (json.numbers.contains(c + "/hit/mass"))
			PlanetRules::hit(p, readPlanet(json, c + "/hit"), json[c + "/hit/speed"]);
		const double warmth = json[c + "/warmth"];
		int steps = 0;
		for (int k = 0; k < 3; ++k)
		{
			const std::string e = c + "/expected/" + std::to_string(k), where = name + " after " + std::to_string(int(json[e + "/updates"]));
			for (; steps < json[e + "/updates"]; ++steps)
				PlanetRules::update(p, warmth, json[c + "/timestep"], json[c + "/light"], json[c + "/lifeRate"]);
			const auto same = [&](double found, double expected, const std::string& what) {
				check(std::abs(found - expected) <= 1e-6 * std::abs(expected) + 1e-12, where + ", " + what + ": " + std::to_string(found) + ", expected " + std::to_string(expected));
			};
			const PlanetState expected = readPlanet(json, e + "/planet");
			same(p.surface, expected.surface, "surface");
			same(p.core, expected.core, "core");
			same(p.light, expected.light, "light");
			same(p.mass, expected.mass, "mass");
			for (int i = 0; i < Composition::PARTS; ++i) same(p.made.body[i], expected.made.body[i], Composition::PART_NAMES[i]);
			for (int i = 0; i < Composition::AIRS; ++i) same(p.made.air[i], expected.made.air[i], Composition::AIR_NAMES[i]);
			const auto limits = PlanetRules::lifeLimits(p, warmth);
			for (int i = 0; i < PLACES; ++i)
			{
				same(p.life[i], expected.life[i], std::string("life in ") + PlanetRules::PLACE_NAMES[i]);
				if (p.form == CARBON_LIFE) // the lab has no other
					same(limits[i], json[e + "/limits/" + std::to_string(i)], std::string("limit in ") + PlanetRules::PLACE_NAMES[i]);
			}
			same(PlanetRules::fieldOf(p), json[e + "/field"], "field");
			// The words of Object Info, without memory, as words.js gives them
			sameWindow(json, e + "/window", p, warmth, where);
			const auto words = PlanetRules::describe(p);
			check(words.surface == json.texts.at(e + "/surface") && words.ocean == json.texts.at(e + "/ocean") && words.core == json.texts.at(e + "/core"),
				where + ": " + words.surface + "; " + words.ocean + "; " + words.core);
			// The game also has kinds of asteroids, and names a gas dwarf by its type.
			const std::string found = className(PlanetRules::kindOf(p, WorldClass::None, warmth, p.mass >= TERRESTRIALLIMIT)), wanted = json.texts.at(e + "/kind");
			check(found == wanted || (wanted == "Asteroid" && found.ends_with("asteroid")), where + " is a " + found + ", expected " + wanted);
		}
	}
	check(cases == 25, "planets of the lab: " + std::to_string(cases));
}

// The worlds of the design (todo/clouds.md), and nothing jumps while a sea boils away and rains out again.
static void cloudsFollowTheSeas()
{
	using C = Composition;
	struct Case { const char* name; double temperature, water, methane, sulphur; std::array<double, C::AIRS> air; double clouds; };
	const auto world = [](const Case& c) {
		PlanetState p;
		p.mass = 20;
		p.surface = c.temperature;
		p.made.air = c.air;
		p.made.body[C::WATER] = c.water;
		p.made.body[C::METHANE] = c.methane;
		p.made.body[C::SULPHUR] = c.sulphur;
		p.made.body[C::ROCK] = 1 - c.water - c.methane - c.sulphur;
		return p;
	};
	const Case mild{ "mild sea world", 295, 0.05, 0, 0, { 78, 8, 15 }, 0.32 };
	for (const Case& c : { mild, Case{ "ocean world", 297, 0.4, 0, 0, { 78, 10 }, 0.50 }, Case{ "desert", 297, 0.005, 0, 0, { 8, 1 }, 0.01 },
		Case{ "ice world", 142, 0.2, 0, 0, { 70 }, 0 }, Case{ "steam world", 488, 0.15, 0, 0, { 78, 10 }, 0.96 }, Case{ "thick greenhouse", 566, 0, 0, 0, { 15, 374 }, 0.67 },
		Case{ "methane world", 99, 0, 0.06, 0, { 140, 0, 0, 10 }, 0.37 }, Case{ "hot sulphur world", 670, 0, 0, 0.2, { 10 }, 0.85 },
		Case{ "airless rock", 280, 0, 0, 0, {}, 0 }, Case{ "sea without air", 262, 0.05, 0, 0, { 1.0 }, 0 }, Case{ "lava world", 1530, 0.05, 0, 0, { 78 }, 0 } })
	{
		const double found = PlanetRules::cloudsOf(world(c)).cover;
		check(std::abs(found - c.clouds) < 0.03, std::string("clouds of a ") + c.name + ": " + std::to_string(found));
	}
	PlanetState small = world(mild), giant = world(mild);
	small.mass = 4.9;
	giant.made.body[C::GAS] = 0.5;
	giant.made.normalize();
	check(PlanetRules::cloudsOf(small).cover == 0 && PlanetRules::cloudsOf(giant).cover == 0, "clouds on an asteroid or a gas world");

	PlanetState hot = world(mild);
	double before = 0.0, most = 0.0;
	for (hot.surface = 1200; hot.surface > 240; hot.surface -= 0.5)
	{
		const auto clouds = PlanetRules::cloudsOf(hot);
		check(std::abs(clouds.cover - before) < 0.02 && clouds.methane + clouds.sulphur + clouds.co2 == 0, "clouds jump at " + std::to_string(hot.surface));
		most = std::max(most, before = clouds.cover);
	}
	check(most > 0.6 && before == 0, "a boiled sea fills the sky, a frozen one leaves it clear");
	const auto greenhouse = PlanetRules::cloudsOf(world({ "", 566, 0, 0, 0, { 15, 374 }, 0 }));
	check(greenhouse.co2 == 1 && greenhouse.methane == 0, "clouds of CO2");
}

static PlanetState wordsPlanet()
{
	PlanetState p;
	p.mass = 7.2;
	p.surface = 290;
	p.core = 5500;
	p.made.body[Composition::ROCK] = 0.65;
	p.made.body[Composition::IRON] = 0.3;
	p.made.body[Composition::WATER] = 0.05;
	p.made.air[Composition::N2] = 78;
	p.made.air[Composition::O2] = 21;
	return p;
}

static void wordsAreHeld()
{
	using namespace PlanetWords;
	Memory memory;
	PlanetState p = wordsPlanet();
	const auto air = [&](double n2, double o2) {
		p.made.air = {};
		p.made.air[Composition::N2] = n2;
		p.made.air[Composition::O2] = o2;
		return airWords(p, memory);
	};
	check(air(78, 21) == "Mostly nitrogen, some oxygen (99\xc2\xa0kPa)", "air: " + air(78, 21));
	check(air(79, 21) == "Mostly nitrogen, some oxygen (99\xc2\xa0kPa)", "a number that hardly changes stays");
	check(air(82, 21) == "Mostly nitrogen, some oxygen (103\xc2\xa0kPa)", "a changed number is shown");
	check(air(0, 0).empty(), "no air, no words");
	// Two of about the same size do not swap places
	memory = {};
	check(air(51, 49) == "Mostly nitrogen, some oxygen (100\xc2\xa0kPa)", "air: " + air(51, 49));
	check(air(48, 52) == "Mostly nitrogen, some oxygen (100\xc2\xa0kPa)", "held order: " + air(48, 52));
	check(air(40, 60).starts_with("Mostly oxygen"), "clearly more: " + air(40, 60));

	// Life: a limit that was passed must be left by 10%
	memory = {};
	const auto life = [&](double land) {
		p.life = {};
		p.life[LAND] = land;
		return lifeText(lifeWords(p, 280, memory), NONE);
	};
	const std::string below = life(1.9), over = life(2.1);
	check(below == "Multicellular, on land" && over == below, "not clearly large yet: " + over);
	check(life(2.5) == "Large multicellular, on land", "clearly large");
	memory = {};
	check(life(2.5) == "Large multicellular, on land" && life(1.9) == "Large multicellular, on land", "held");
	check(life(1.7).starts_with("Multicellular, on land"), "clearly less: " + life(1.7));
	check(life(0).empty(), "nothing lives, no words");

	check(amount(0.0123) == "0.01" && amount(2.21) == "2.2" && amount(36.84) == "37", "numbers");
}

static void peopleAreTheTopLineOfLife()
{
	using namespace PlanetWords;
	Memory memory;
	PlanetState p = wordsPlanet();
	p.life = { 0.8, 2.5, 0, 2.5, 0 };
	const auto lines = lifeWords(p, 280, memory);
	check(lifeText(lines, MULTICELL_COMPLEX) == "Large multicellular, on land\nLarge multicellular, in the ocean\nSingle celled, in the ground",
		"the most advanced first: " + lifeText(lines, MULTICELL_COMPLEX));
	check(lifeText(lines, INTELLIGENT_GLOBAL) == "Global civilization, on land\nLarge multicellular, in the ocean\nSingle celled, in the ground",
		"people are the life on land: " + lifeText(lines, INTELLIGENT_GLOBAL));
	check(lifeText({}, COLONY) == "Colony", "a colony on a dead world");
	check(lifeText({}, INTELLIGENT_INTERPLANETARY) == "Interplanetary civilization", "they live anywhere");
	check(lifeText({}, INTELLIGENT_TRIBAL) == "Tribal communities, on land", "tribes");
}

static void theFirstLifeTakesHalfAMinute()
{
	PlanetState p = wordsPlanet();
	p.luck = 0.6;
	double seconds = 0;
	for (; p.life[OCEAN] < PlanetRules::SINGLE && p.life[GROUND] < PlanetRules::SINGLE && seconds < 100; seconds += 10 / PlanetRules::SECOND)
		PlanetRules::updateLife(p, 280, 10, 5700, 1);
	near(seconds, 30, 0.01, "seconds until the first life");
}

static void lifeIsToldInAWord()
{
	using namespace PlanetWords;
	// Life on land that has `here` where the oxygen and the cold allow `limit` of 3
	const auto world = [](double here, double limit) {
		PlanetState p = wordsPlanet();
		p.life[LAND] = here;
		double low = 250, high = 280;
		for (int i = 0; i < 50; ++i)
			(PlanetRules::lifeLimits(p, 280)[LAND] < limit ? low : high) = p.surface = (low + high) / 2;
		return p;
	};
	const auto word = [&](double here, double limit) {
		Memory memory;
		const PlanetState p = world(here, limit);
		return lifeIs(p, lifeWords(p, 280, memory), 280, memory);
	};
	const struct { double here, limit; const char* expected; } cases[] = {
		{ 2.8, 2.9, "flourishing" }, { 1.7, 1.8, "doing well" }, { 0.7, 0.8, "struggling" }, { 0.2, 0.22, "barely hanging on" },
		{ 0.5, 2.9, "growing" }, { 0.06, 0.8, "growing" }, { 2.8, 1.5, "struggling" }, { 0.3, 0.01, "barely hanging on" }, { 0, 2.9, "" } };
	for (const auto& c : cases)
		check(word(c.here, c.limit) == c.expected, "life with " + std::to_string(c.here) + " of " + std::to_string(c.limit) + " is \"" + word(c.here, c.limit) + "\", expected \"" + c.expected + "\"");

	// Small changes around every limit do not make the word flicker
	for (double middle = 0.1; middle < 2.9; middle += 0.02)
		for (const bool limitMoves : { false, true })
		{
			Memory memory;
			std::string before;
			int changes = 0;
			for (int i = 0; i < 12; ++i)
			{
				const double moved = middle * (i % 2 ? 1.02 : 0.98);
				const PlanetState p = limitMoves ? world(1.2, moved) : world(moved, 1.6);
				const std::string now = lifeIs(p, lifeWords(p, 280, memory), 280, memory);
				changes += i > 0 && now != before;
				before = now;
			}
			check(changes <= 1, "the word about life flickers at " + std::to_string(middle));
		}

	// Always about the first line of "Life"
	PlanetState hidden = wordsPlanet();
	hidden.surface = 230;
	hidden.life = { 0.8, 0, 1.7, 0, 0 };
	Memory memory;
	const Info info = PlanetWords::info(hidden, WorldClass::Ice, memory, 200);
	check(info.bottom.back().label == "Life is" && info.bottom.back().value == "flourishing", "life under the ice is " + info.bottom.back().value);
}

static void peopleLiveWhereTheyCan()
{
	using namespace PlanetWords;
	using C = Composition;
	const auto place = [](double temp, double water, double air, lType stage = COLONY, double warmth = 280) {
		Memory memory;
		PlanetState p = wordsPlanet();
		p.surface = temp;
		p.made.body[C::WATER] = water;
		p.made.air = { air };
		return peoplePlace(p, warmth, stage, memory);
	};
	const struct { std::string found, expected; } cases[] = {
		{ place(290, 0.05, 100), "by the shore" }, { place(290, 0.08, 100), "on islands in a wide sea" },
		{ place(290, 0.01, 100), "on wide plains between small seas" }, { place(290, 0.001, 100), "on dry plains" },
		{ place(290, 0.05, 400), "under a thick, heavy sky" }, { place(275, 0.05, 100), "near the ice" }, { place(325, 0.05, 100), "in shady places on hot ground" },
		{ place(290, 0.05, 100, INTELLIGENT_GLOBAL, 0), "under a sky that is always dark" },
		{ place(290, 0.45, 100), "in floating towns on a sea without land" }, { place(200, 0.45, 100), "in heated shelters on the ice" },
		{ place(200, 0, 100), "in heated shelters on frozen ground" }, { place(200, 0, 0), "in sealed shelters with hardly any air outside" },
		{ place(600, 0, 100), "deep underground, away from the heat" }, { place(2000, 0, 0), "in sealed shelters above the lava" },
		{ place(600, 0, 100, INTELLIGENT_TRIBAL), "hiding in caves" } };
	for (const auto& c : cases)
		check(c.found == c.expected, "people live " + c.found + ", expected " + c.expected);

	// Nothing flickers when the weather changes a little
	for (double temp = 230; temp < 360; temp += 0.5)
	{
		Memory memory;
		PlanetState p = wordsPlanet();
		std::string before;
		int changes = 0;
		for (int i = 0; i < 12; ++i)
		{
			p.surface = temp + (i % 2 ? 1 : -1);
			const std::string now = peoplePlace(p, 280, INTELLIGENT_GLOBAL, memory);
			changes += i > 0 && now != before;
			before = now;
		}
		check(changes <= 1, "the place of the people flickers at " + std::to_string(temp));
	}
}

static void thePlaceIsNotPartOfThePeople()
{
	Life life;
	for (const auto& [old, kind] : { std::pair("Flat reptiles on the seabed", "Flat reptiles"), std::pair("Multi-limbed fungi-like organisms floating in organic balloons", "Multi-limbed fungi-like organisms"),
		std::pair("Tiny worms deep underground", "Tiny worms"), std::pair("Big tentacled beasts attached to massive fungal towers", "Big tentacled beasts"),
		std::pair("Soft birds near active volcanoes", "Soft birds"), std::pair("Soft birds across endless desert dunes", "Soft birds"), std::pair("Tall snails", "Tall snails") })
	{
		life.giveDesc(old);
		check(life.getDesc() == kind, std::string(old) + " became " + life.getDesc());
	}
	for (int i = 0; i < 2000; ++i)
	{
		life.genDesc();
		const std::string made = life.getDesc();
		life.giveDesc(made);
		check(life.getDesc() == made, made + " comes back from a file as " + life.getDesc());
		for (const char* word : { "Gaseous", "Gelatinous", "fishes", "jellies", "polyps", "cephalopods", "mollusks" })
			check(made.find(word) == std::string::npos, made + " do not live on land");
	}
	CelestialBody world(5.0, 0.0, 0.0, 0.0, 0.0);
	world.colonize(3, sf::Color::White, "Flat reptiles on the seabed", "Testers");
	check(world.getFlavorTextLife("by the shore").starts_with("The Testers.\nFlat reptiles by the shore. "), world.getFlavorTextLife("by the shore"));
}

// The odds of the adjective lean with the gravity; the stream is used as if they did not
static std::map<std::string, int> adjectives(double gravity)
{
	Life life;
	// An Earth-like world of mass 20 has gravity 1
	life.setGravity(20.0, std::cbrt(20.0) / EARTH_DENSITY / std::sqrt(gravity));
	std::map<std::string, int> found;
	simrng::seed(5);
	for (int i = 0; i < 40000; ++i)
	{
		auto expected = simrng::engine();
		std::uniform_int_distribution<int>(0, 19)(expected);
		std::uniform_int_distribution<int>(0, 12)(expected);
		life.genDesc();
		check(simrng::engine() == expected, "a description draws as many numbers as before");
		const std::string made = life.getDesc();
		++found[made.substr(0, made.find(' '))];
	}
	return found;
}

static void gravityLeansTheDescriptions()
{
	auto weak = adjectives(0.5), middle = adjectives(1.0), strong = adjectives(2.0);
	for (auto* found : { &weak, &middle, &strong })
		check(found->size() == 20, "every adjective stays possible");
	for (const auto& [word, count] : middle)
		near(count, 2000, 0.12, word + " at normal gravity");
	const auto sum = [](std::map<std::string, int>& found, std::initializer_list<const char*> words) {
		double total = 0;
		for (const char* word : words) total += found[word];
		return total / words.size();
	};
	const std::initializer_list<const char*> low = { "Flat", "Wide", "Armored" }, high = { "Tall", "Big", "Feathered", "Soft" },
		little = { "Small", "Tiny", "Multi-limbed" };
	near(sum(strong, low) / sum(strong, high), 2.5, 0.1, "flat to tall where gravity is strong");
	near(sum(weak, high) / sum(weak, low), 2.5, 0.1, "tall to flat where gravity is weak");
	near(sum(strong, little) / sum(strong, high), 2.5, 0.1, "small to tall where gravity is strong");
	near(sum(weak, little) / sum(weak, { "Slimy", "Hairy" }), 1.0, 0.1, "small where gravity is weak");
}

static PlanetState randomPlanet(std::default_random_engine& dice)
{
	const auto random = [&dice] { return std::uniform_real_distribution<double>(0, 1)(dice); };
	PlanetState p;
	p.mass = std::pow(10, -4 + 6.6 * random());
	p.surface = 1500 * std::pow(random(), 2);
	p.core = 12000 * random();
	p.light = 30000 * random();
	p.luck = random();
	p.made.body[Composition::ROCK] = 0.01;
	for (double& share : p.made.body) share += random() < 0.4 ? 0 : std::pow(random(), 3);
	p.made.normalize();
	for (double& gas : p.made.air) gas = random() < 0.4 ? 0 : 300 * std::pow(random(), 3);
	for (double& life : p.life) life = random() < 0.4 ? 0 : 3 * random();
	return p;
}

static bool healthy(const PlanetState& p)
{
	const auto good = [](double v) { return std::isfinite(v) && v >= 0; };
	return good(p.mass) && good(p.surface) && good(p.light) && good(p.core) && p.surface <= 20000 && p.core <= 20000
		&& std::all_of(p.made.body.begin(), p.made.body.end(), good) && std::abs(partsSum(p.made) - 1) < 1e-9
		&& std::all_of(p.made.air.begin(), p.made.air.end(), good) && p.made.pressure() < 1e6
		&& std::all_of(p.life.begin(), p.life.end(), [&](double v) { return good(v) && v <= 3; });
}

// What the sentence about a kind says is so for every world of that kind.
static void classTextsAreTrue()
{
	std::default_random_engine dice(21);
	const auto random = [&dice] { return std::uniform_real_distribution<double>(0, 1)(dice); };
	using C = Composition;
	double warmth = 0;
	struct Claim { const char* word; std::function<bool(const PlanetState&)> holds; };
	const auto water = [](const PlanetState& p) { return PlanetRules::seaState(p, SEA_WATER); };
	const Claim claims[] = {
		{ "too cold or too dark", [&](const auto& p) { return p.surface < 273 || warmth == 0; } }, { "freezing", [](const auto& p) { return p.surface < 273; } },
		{ "frozen", [](const auto& p) { return p.surface < 273; } }, { "slushy", [](const auto& p) { return p.surface < 273; } },
		{ " ice", [&](const auto& p) { return p.surface < 273 && water(p).frozen > 0.5; } },
		{ "mild", [](const auto& p) { return p.surface > 255 && p.surface < 320; } },
		{ "hot ", [](const auto& p) { return p.surface > 320; } }, { "glow", [](const auto& p) { return p.surface > 700; } },
		{ "has melted", [](const auto& p) { return PlanetRules::seaState(p, SEA_ROCK).open > 0.5; } },
		{ "melt rock", [](const auto& p) { return PlanetRules::seaState(p, SEA_ROCK).open > 0; } },
		{ "with land", [&](const auto& p) { return water(p).cover < 0.97; } }, { "without any land", [&](const auto& p) { return water(p).cover > 0.97; } },
		{ "turn to steam", [&](const auto& p) { return water(p).vapour > 0.5; } },
		{ "by its core", [&](const auto& p) { return PlanetRules::coreWarmth(p) > warmth; } },
		{ "of metal", [](const auto& p) { return p.made.body[C::IRON] >= 0.5; } },
		{ "much heavier than most", [](const auto& p) { return p.mass > 300; } },
		{ "liquid methane", [](const auto& p) { return PlanetRules::seaState(p, SEA_METHANE).open > 0.3; } },
		{ "hot lakes", [](const auto& p) { return PlanetRules::seaState(p, SEA_SULPHUR).open > 0.1; } },
		{ "thin air", [](const auto& p) { return p.made.pressure() < 100; } }, { "thick", [](const auto& p) { return p.made.pressure() > 100; } },
		{ "without air", [](const auto& p) { return p.made.pressure() < 0.01; } }, { "no air", [](const auto& p) { return p.made.pressure() < 1; } },
		{ "water, air", [](const auto& p) { return p.made.body[C::WATER] > 0.01 && p.made.pressure() > 0.3; } },
		{ "but little water", [](const auto& p) { return p.made.body[C::WATER] < 0.012; } },
		{ "layer of water", [](const auto& p) { return p.made.body[C::WATER] > 0.15 && p.made.body[C::GAS] > 0.1; } },
		{ "solid world", [](const auto& p) { return PlanetRules::seaState(p, SEA_ROCK).open < 0.1; } },
		{ "of gas", [](const auto& p) { return p.made.body[C::GAS] >= 0.15; } }, { "but not made of gas", [](const auto& p) { return p.made.body[C::GAS] < 0.15; } },
		{ "pure", [](const auto& p) { return p.made.body[C::CARBON] > 0.95; } }, { "of diamond", [](const auto& p) { return p.made.body[C::CARBON] > 0.5; } },
		{ "gold", [](const auto& p) { return p.made.body[C::GOLD] >= 0.25; } }, { "rubies", [](const auto& p) { return p.made.body[C::GEMS] >= 0.25; } },
		{ "cloud, too light", [](const auto& p) { return isGasCloud(p.mass, p.made); } }, { "world", [](const auto& p) { return p.mass >= ASTEROID_LIMIT; } },
		{ "small", [](const auto& p) { return p.mass < 5; } }, { "eavy", [](const auto& p) { return p.mass > 10; } } };
	std::set<std::string> wrong;
	std::set<WorldClass> seen;
	for (int i = 0; i < 60000; ++i)
	{
		PlanetState p = randomPlanet(dice);
		const auto recipe = static_cast<WorldClass>(1 + static_cast<int>(random() * (static_cast<int>(WorldClass::Count) - 1)));
		if (i % 3) p.made.body = typicalComposition(recipe).body;
		const bool giant = p.mass >= TERRESTRIALLIMIT;
		warmth = random() < 0.2 ? 0 : p.surface * random();
		const WorldClass kind = PlanetRules::kindOf(p, WorldClass::None, warmth, giant);
		seen.insert(kind);
		const std::string text = shownText(kind, p.mass), name = shownName(kind, p.mass, p.made);
		const bool asteroid = name.find("steroid") != std::string::npos || name == "Gas cloud" || name == "Dust cloud";
		if (asteroid != (p.mass < ASTEROID_LIMIT) || (asteroid && name.find("dwarf") != std::string::npos))
			wrong.insert(name + " as the name of a body of any mass");
		// A giant that has lost its light gas is not told as gas.
		for (const Claim& claim : claims)
			if (text.find(claim.word) != std::string::npos && !claim.holds(p)
				&& !(claim.word == std::string("of gas") && text.find("not made of gas") != std::string::npos))
				wrong.insert(text + " (" + claim.word + ")");
	}
	for (const std::string& text : wrong)
		check(false, "not always true: " + text);
	check(seen.size() == static_cast<size_t>(WorldClass::Count) - 1, "kinds seen: " + std::to_string(seen.size()));
}

static void cloudsAreNamedByWhatMostOfThemIs()
{
	const struct { double gas; const char* name; } cases[] = { { 0.18, "Dust cloud" }, { 0.49, "Dust cloud" }, { 0.5, "Gas cloud" },
		{ 0.51, "Gas cloud" }, { 0.75, "Gas cloud" } };
	for (const auto& c : cases)
	{
		Composition made;
		made.body[Composition::GAS] = c.gas;
		made.body[Composition::ROCK] = 1 - c.gas;
		check(std::string(shownName(WorldClass::GasDwarf, 1, made)) == c.name, "a cloud of " + std::to_string(c.gas) + " gas: " + c.name);
		check(std::string(shownName(WorldClass::GasDwarf, 20, made)) == "Gas dwarf", "a world keeps its name");
		check(std::string(shownText(WorldClass::GasDwarf, 1)) == "A thin cloud, too light to pull itself together.", "one text for both");
	}
}

// The rows of the window do not deny each other or the sentence above them.
static void rowsAgreeWithEachOther()
{
	std::default_random_engine dice(5);
	const auto random = [&dice] { return std::uniform_real_distribution<double>(0, 1)(dice); };
	std::set<std::string> wrong, seen;
	for (int i = 0; i < 60000; ++i)
	{
		PlanetState p = randomPlanet(dice);
		if (i % 3) p.made.body = typicalComposition(static_cast<WorldClass>(1 + i % (static_cast<int>(WorldClass::Count) - 1))).body;
		if (i % 5 == 0) p.surface = 1000 + 8000 * random();
		if (i % 5 == 1) p.surface = 230 + 80 * random();
		const double warmth = i % 4 ? p.surface * random() : 0;
		const lType stage = i % 2 ? NONE : i % 4 ? COLONY : INTELLIGENT_INTERPLANETARY;
		PlanetWords::Memory memory;
		const WorldClass kind = PlanetRules::kindOf(p, WorldClass::None, warmth, p.mass >= TERRESTRIALLIMIT);
		const PlanetWords::Info info = PlanetWords::info(p, kind, memory, warmth, stage);
		std::map<std::string, std::string> row;
		for (const auto& [label, value] : info.bottom) row[label] = value;
		const std::string surface = row["Surface"], ocean = row["Ocean"], core = row["Core"], clouds = row["Clouds"];
		seen.insert(surface); seen.insert(ocean); seen.insert(core); seen.insert(clouds);
		const auto water = PlanetRules::seaState(p, SEA_WATER), rock = PlanetRules::seaState(p, SEA_ROCK);
		const double frozen = water.vapour < 1 ? water.frozen / (1 - water.vapour) : 0;
		const auto has = [](const std::string& text, const char* word) { return text.find(word) != std::string::npos; };
		const auto must = [&](bool good, const std::string& what) { if (!good) wrong.insert(what); };
		must(info.top[0].value == shownName(kind, p.mass, p.made) && info.about == shownText(kind, p.mass), "the type or its sentence is another");
		must(!has(surface, "Solid") || rock.frozen > 0.9, "solid where rock melts or boils");
		must(!has(surface, "olten") || core != "Solid", "molten above a core that is only called solid");
		must(!has(core, "not hot enough") || (has(surface, "olten") && PlanetRules::coreMolten(p) <= 0.15), "a core not hot enough to melt");
		must(!has(ocean, "oil") && !has(ocean, "sky"), "boiled into a sky without steam: " + ocean);
		must(clouds.empty() || row.contains("Air") || has(ocean, "vaporat"), "clouds without air or steam");
		must(clouds != "Hardly a gap" || !has(ocean, "Frozen water"), "a closed sky over a frozen sea");
		must(clouds.empty() || (!has(surface, "Molten") && !PlanetRules::isGasWorld(p)), "clouds over molten ground or on a gas world");
		must(!has(surface, "poles") || frozen <= 0.5, "ice at the poles where most is frozen");
		must(!has(surface, "mostly frozen") || frozen > 0.5, "mostly frozen where it is not");
		must(!has(surface, "Under water") || PlanetRules::lifeLimits(p, warmth)[LAND] < 0.01 || p.form != CARBON_LIFE, "under water with room for life on land");
		must(kind != WorldClass::Ocean || !has(surface, "Solid") || water.vapour > 0.01, "solid ground on an ocean world");
		must(stage == NONE || !row.contains("Life is") || p.life[LAND] >= PlanetRules::SINGLE, "\"Life is\" about other life than the people");
		must(!has(row["Life"], "on land") || stage == NONE, "a colony on land");
	}
	for (const std::string& text : wrong)
		check(false, text);
	for (const char* text : { "Under water", "Under water, ice at the poles", "Under water, sea mostly frozen", "Solid, ice at the poles", "Solid, sea mostly frozen",
		"Evaporating", "Evaporated", "Evaporated rock", "Solid, not hot enough to melt", "A few", "Many", "Hardly a gap" })
		check(seen.contains(text), std::string("never seen: ") + text);

	// The words follow a sea that rises, and "Life is" is about the land of the people, not about the richer sea.
	PlanetWords::Memory memory;
	const auto row = [&memory](const PlanetState& p, lType stage, const std::string& label) {
		const PlanetWords::Info info = PlanetWords::info(p, WorldClass::EarthLike, memory, 280, stage);
		for (const auto& [name, value] : info.bottom)
			if (name == label) return value;
		return std::string("no row");
	};
	PlanetState p = wordsPlanet();
	p.surface = 310;
	check(row(p, NONE, "Surface") == "Solid", "land and sea: " + row(p, NONE, "Surface"));
	p.made.body[Composition::WATER] = 0.45;
	check(row(p, NONE, "Surface") == "Under water", "the land is gone: " + row(p, NONE, "Surface"));
	p = wordsPlanet();
	p.life = { 0, 2.9, 0, 0.2, 0 };
	const std::string sea = row(p, NONE, "Life is"), land = row(p, COLONY, "Life is");
	check(sea == "flourishing" && land == "growing", "the sea is " + sea + ", the land of the colony " + land);
	p.life[LAND] = 0;
	check(row(p, COLONY, "Life is") == "no row", "a colony without life on land is " + row(p, COLONY, "Life is"));
}

static void starsAreToldPlainly()
{
	for (double mass = 600; mass < 12000; mass += 97)
		for (const double fuel : { 1.0, 0.3 })
		{
			CelestialBody star(mass, 0.0, 0.0, 0.0, 0.0);
			if (star.getType() == STAR) star.setFuel(star.maxFuel() * fuel);
			const std::string name = star.getDisplayName(), text = star.getObjectDescription();
			check(text.size() > 20 && text.back() == '.', "no sentence for " + name);
			for (const char* word : { "Red giant", "Red super", "Sun", "galaxy", "lighthouse", "million", "common" })
				check((name + text).find(word) == std::string::npos, name + ": " + text);
			if (star.getType() == STAR && fuel < 0.35)
				check(name == (mass > 2300 ? "Supergiant" : "Giant star"), "an old star is a " + name);
		}
}

// ---------- Forms of life ----------

// Mild for each form, with a sea if it needs one, and much luck
static PlanetState worldFor(Form form)
{
	using C = Composition;
	PlanetState p = wordsPlanet();
	p.luck = 0.84;
	if (form == METHANE_LIFE) p.made = typicalComposition(WorldClass::Methane), p.surface = 104, p.core = 300;
	if (form == SULPHUR_LIFE) p.made = typicalComposition(WorldClass::Sulphur), p.surface = 450, p.made.air = { 2, 2 };
	if (form == EXOTIC_LIFE) p.made = typicalComposition(WorldClass::Gold), p.made.air = {}, p.luck = 0.95;
	p.made.body[C::ISOTOPES] = 0;
	p.made.normalize();
	return p;
}

static void live(PlanetState& p, double seconds, double warmth = 280)
{
	for (int i = 0; i < seconds * 12; ++i) PlanetRules::updateLife(p, warmth, 50, 5700, 1);
}

static void theFormOfLifeFollowsFromTheKind()
{
	std::default_random_engine dice(31);
	std::set<int> seen;
	for (int i = 0; i < 40000; ++i)
	{
		PlanetState p = randomPlanet(dice);
		if (i % 4) p.made.body = typicalComposition(static_cast<WorldClass>(1 + i % (static_cast<int>(WorldClass::Count) - 1))).body;
		const WorldClass kind = PlanetRules::kindOf(p, WorldClass::None, 100, p.mass >= TERRESTRIALLIMIT);
		if (PlanetRules::isGasWorld(p) || p.mass < ASTEROID_LIMIT || p.mass >= TERRESTRIALLIMIT || kind == WorldClass::Lava)
			continue;
		const Form form = PlanetRules::formOf(p);
		seen.insert(form);
		using enum WorldClass;
		const Form expected = kind == Gold || kind == Ruby || kind == Diamond ? EXOTIC_LIFE : kind == Sulphur ? SULPHUR_LIFE : kind == Methane ? METHANE_LIFE : CARBON_LIFE;
		// Below the limit of a kind the form already changes softly
		const auto& s = p.made.body;
		using C = Composition;
		const bool edge = form == EXOTIC_LIFE ? s[C::GOLD] > 0.2 || s[C::GEMS] > 0.2 || s[C::CARBON] > 0.55 : form == SULPHUR_LIFE ? s[C::SULPHUR] > 0.06 : form == METHANE_LIFE && s[C::METHANE] > 0.02;
		check(form == expected || (expected != EXOTIC_LIFE && edge), std::string("life on a ") + className(kind) + " is " + PlanetRules::FORM_NAMES[form]);
	}
	check(seen.size() == FORMS, "forms seen: " + std::to_string(seen.size()));
}

static void lifeStartsByLuck()
{
	using C = Composition;
	const struct { const char* name; PlanetState p; double chance; } cases[] = {
		{ "carbon", worldFor(CARBON_LIFE), 0.5 }, { "methane", worldFor(METHANE_LIFE), 0.3 }, { "sulphur", worldFor(SULPHUR_LIFE), 0.3 }, { "exotic", worldFor(EXOTIC_LIFE), 0.1 },
		{ "iron", [] { PlanetState p = wordsPlanet(); p.made.body[C::IRON] = 2; p.made.normalize(); return p; }(), 0.2 },
		{ "much carbon", [] { PlanetState p = wordsPlanet(); p.made.body[C::CARBON] = 0.6; p.made.normalize(); return p; }(), 0.2 },
		{ "large asteroid", [] { PlanetState p; p.mass = 4.5; p.surface = p.core = 60; p.made = typicalComposition(WorldClass::IcyAsteroid); return p; }(), 0.1 },
		{ "asteroid", [] { PlanetState p; p.mass = 0.005; p.surface = p.core = 60; p.made = typicalComposition(WorldClass::IcyAsteroid); return p; }(), 0.1 } };
	for (const auto& c : cases)
		for (const bool lucky : { false, true })
		{
			PlanetState p = c.p;
			p.luck = 1 - c.chance + (lucky ? 0.01 : -0.01);
			p.form = PlanetRules::formOf(p);
			near(PlanetRules::lifeChance(p), c.chance, 1e-9, std::string("chance, ") + c.name);
			live(p, 100);
			check(PlanetRules::isAlive(p) == lucky, std::string(c.name) + (lucky ? " with" : " without") + " luck");
		}
	// Life that is there does not ask for luck
	PlanetState p = worldFor(CARBON_LIFE);
	p.luck = 0;
	p.life[OCEAN] = 0.1;
	live(p, 300);
	check(p.life[LAND] > 1 && p.life[OCEAN] > 2, "life without luck goes on");
	// Giants have a rule of their own
	for (const double luck : { 0.55, 0.65 })
	{
		PlanetState giant;
		giant.mass = 250;
		giant.surface = 150;
		giant.core = 9000;
		giant.luck = luck;
		giant.made = typicalComposition(WorldClass::JupiterLike);
		live(giant, 100);
		check(PlanetRules::isAlive(giant) == (luck > 0.6), "life in a giant with luck " + std::to_string(luck));
	}
	// A little more or less of something changes the chance and the limits only a little
	for (int part = 0; part < C::PARTS; ++part)
	{
		if (part == C::GAS) continue;	// a gas world is another thing
		double chance = -1, land = -1;
		for (double share = 0; share < 0.95; share += 0.0005)
		{
			PlanetState q = wordsPlanet();
			q.made.body[part] = 0;
			q.made.normalize();
			for (double& other : q.made.body) other *= 1 - share;
			q.made.body[part] = share;
			q.form = CARBON_LIFE;
			const double nowChance = PlanetRules::lifeChance(q), nowLand = PlanetRules::lifeLimits(q, 280)[GROUND];
			if (chance >= 0)
				check(std::abs(nowChance - chance) < 0.01 && std::abs(nowLand - land) < 0.3, std::string("no jump with ") + C::PART_NAMES[part] + " at " + std::to_string(share));
			chance = nowChance;
			land = nowLand;
		}
	}
}

static void everyFormLivesInItsOwnWay()
{
	for (int i = 0; i < FORMS; ++i)
	{
		PlanetState p = worldFor(static_cast<Form>(i));
		live(p, 900);
		const std::string name = PlanetRules::FORM_NAMES[i];
		check(p.form == i && p.life[LAND] > 2.5 && p.life[GROUND] > 0.8, name + " life on land " + std::to_string(p.life[LAND]));
		check((p.life[OCEAN] > 2.5) == (i != EXOTIC_LIFE), name + " life in the sea " + std::to_string(p.life[OCEAN]));
		// Nothing of it on the world of another form
		for (int k = 0; k < FORMS; ++k)
			if (PlanetState other = worldFor(static_cast<Form>(k)); k != i)
			{
				other.form = static_cast<Form>(i);
				const auto limits = PlanetRules::lifeLimits(other, 280);
				check(*std::max_element(limits.begin(), limits.end()) == 0, name + " life has no place on a world for " + PlanetRules::FORM_NAMES[k]);
			}
	}
	// Only simple life on a world of iron
	PlanetState iron = wordsPlanet();
	iron.luck = 0.84;
	iron.made.body[Composition::IRON] = 2;
	iron.made.normalize();
	live(iron, 900);
	check(iron.life[LAND] > 1.5 && *std::max_element(iron.life.begin(), iron.life.end()) < TRIBAL_LAND, "an iron world has no large life");
	// On asteroids of any kind only in the ground
	for (int i = 0; i < FORMS; ++i)
	{
		PlanetState asteroid = worldFor(static_cast<Form>(i));
		asteroid.mass = ASTEROID_LIMIT - 0.01;
		asteroid.form = static_cast<Form>(i);
		asteroid.life = { 0.9, 2, 2, 2, 2 };
		const double ground = PlanetRules::lifeLimits(asteroid, 280)[GROUND];
		live(asteroid, 900);
		check(ground > 0.8 && asteroid.life[GROUND] > 0.8, "life in the ground of an asteroid " + std::to_string(asteroid.life[GROUND]));
		check(std::max({ asteroid.life[OCEAN], asteroid.life[UNDER_ICE], asteroid.life[LAND], asteroid.life[SKY] }) == 0, "and nowhere else");
	}
	// When all life of one form is gone, another can start
	PlanetState p = worldFor(EXOTIC_LIFE);
	p.form = CARBON_LIFE;
	p.life[LAND] = 1;
	live(p, 200);
	check(p.form == EXOTIC_LIFE && PlanetRules::isAlive(p), "another form follows");
}

static void lifeInTheGroundSleeps()
{
	using C = Composition;
	const auto after = [](auto change, double seconds = 3000) {
		PlanetState p = wordsPlanet();
		p.core = 300;
		p.luck = 0;
		p.life = { 0.9, 2.5, 0, 2.5, 0 };
		change(p);
		live(p, seconds, 100);
		return p;
	};
	const PlanetState cold = after([](auto& p) { p.surface = 60; }), dry = after([](auto& p) { p.made.body[C::ROCK] += p.made.body[C::WATER]; p.made.body[C::WATER] = 0; }),
		airless = after([](auto& p) { p.surface = 200; p.made.air = {}; }), hot = after([](auto& p) { p.surface = 1100; }), warm = after([](auto& p) { p.surface = 600; });
	for (const PlanetState* p : { &cold, &dry, &airless, &warm })
		check(std::abs(p->life[GROUND] - PlanetRules::SLEEPING) < 0.01 && p->life[LAND] < 0.05 && p->life[OCEAN] < 0.05, "it sleeps: " + std::to_string(p->life[GROUND]));
	check(!PlanetRules::isAlive(hot), "strong heat kills it");

	// Nor does it sleep when what the world is made of no longer suits it; then the world's own form can start
	const auto gilded = [](auto& p) { p.surface = 60; p.made = typicalComposition(WorldClass::Gold); };
	check(!PlanetRules::isAlive(after(gilded)), "life dies out on a world that has become one for another form");
	const PlanetState own = after([&](auto& p) { gilded(p); p.surface = 290; p.luck = 0.95; });
	check(own.form == EXOTIC_LIFE && own.life[GROUND] > 0.5, "and its own form follows");

	PlanetWords::Memory memory;
	const auto lines = PlanetWords::lifeWords(cold, 100, memory);
	check(PlanetWords::lifeText(lines, NONE) == "Single celled, in the ground, dormant", PlanetWords::lifeText(lines, NONE));
	check(PlanetWords::lifeIs(cold, lines, 100, memory).empty(), "nothing to say about how it does");
	PlanetState burning = cold;
	burning.surface = 900;
	memory = {};
	check(PlanetWords::lifeText(PlanetWords::lifeWords(burning, 100, memory), NONE) == "Single celled, in the ground, dying out", "in strong heat it dies");

	// On an asteroid it is always dormant, however well it does; from ASTEROID_LIMIT on a world like any other
	for (PlanetState asteroid : { cold, burning, wordsPlanet() })
	{
		asteroid.mass = ASTEROID_LIMIT - 0.01;
		asteroid.life = { 0.9, 0, 0, 0.5, 0 };
		memory = {};
		const auto found = PlanetWords::lifeWords(asteroid, 100, memory);
		check(PlanetWords::lifeText(found, NONE) == "Dormant life, in the ground", PlanetWords::lifeText(found, NONE));
		check(PlanetWords::lifeText(found, COLONY) == "Colony\nDormant life, in the ground", "people live above it");
		check(PlanetWords::lifeIs(asteroid, found, 100, memory).empty(), "and nothing about how it does");
		asteroid.life = {};
		memory = {};
		check(PlanetWords::lifeWords(asteroid, 100, memory).empty(), "no life, no words");
	}
	PlanetState grown = wordsPlanet();
	grown.mass = ASTEROID_LIMIT;
	grown.life = { 0.9, 0, 0, 0, 0 };
	memory = {};
	check(PlanetWords::lifeText(PlanetWords::lifeWords(grown, 280, memory), NONE) == "Single celled, in the ground", "awake on a world");

	Life life;
	life.setLifeLevel(SINGLECELL);
	life.setDormant(true);
	check(life.getTypeEnum() == NONE && life.getNaturalLevel() == SINGLECELL, "dormant life does not count as alive, but is still there");
	life.setLifeLevel(COLONY);
	check(life.getTypeEnum() == COLONY, "people do");
	life.endCivilization();
	life.setDormant(false);
	check(life.getTypeEnum() == SINGLECELL, "it wakes");

	PlanetState again = cold;
	again.surface = 290;
	live(again, 200);
	check(again.life[LAND] > 1.5, "it wakes up and spreads: " + std::to_string(again.life[LAND]));
}

static void bodiesBringLife()
{
	using C = Composition;
	PlanetState rock;
	rock.mass = 0.005;
	rock.surface = rock.core = 60;
	rock.made = typicalComposition(WorldClass::IcyAsteroid);
	rock.form = SULPHUR_LIFE;
	rock.life[GROUND] = 0.5;
	PlanetState world = wordsPlanet();
	world.luck = 0;

	PlanetState p = world;
	check(!PlanetRules::strike(p, rock, 0.002, 100) && !PlanetRules::isAlive(p) && p.form == CARBON_LIFE, "life dies at once on a world for another form");
	p = world;
	p.surface = 60;
	p.core = 300;
	rock.form = CARBON_LIFE;
	check(PlanetRules::strike(p, rock, 0.002, 100) && p.life[GROUND] == PlanetRules::SLEEPING, "but arrives where it is only too cold");
	live(p, 1000);
	check(p.form == CARBON_LIFE && std::abs(p.life[GROUND] - PlanetRules::SLEEPING) < 0.01 && p.life[OCEAN] == 0, "and sleeps there");
	for (const WorldClass kind : { WorldClass::Rock, WorldClass::Ocean, WorldClass::Ice, WorldClass::Desert, WorldClass::Iron, WorldClass::Carbon, WorldClass::Sulphur, WorldClass::Gold })
	{
		p = world;
		p.made = typicalComposition(kind);
		check(PlanetRules::strike(p, rock, 0.002, 100) == (kind != WorldClass::Sulphur && kind != WorldClass::Gold), std::string("carbon-based life on a ") + className(kind));
	}
	rock.form = SULPHUR_LIFE;

	p = world;
	check(!PlanetRules::strike(p, rock, 0.002, 6000) && !PlanetRules::isAlive(p), "burnt by a hard impact");
	p = world;
	p.life[OCEAN] = 1;
	check(!PlanetRules::strike(p, rock, 0.002, 0) && p.form == CARBON_LIFE && p.life[GROUND] == 0, "never in place of another form");
	rock.form = CARBON_LIFE;
	check(!PlanetRules::strike(p, rock, 0.002, 0) && p.life[GROUND] == PlanetRules::SLEEPING, "the same form: nothing new on a living world");
	p = world;
	check(PlanetRules::strike(p, rock, 0.002, 0), "carbon-based life");
	live(p, 150);
	check(p.life[LAND] > 1, "the land turns green: " + std::to_string(p.life[LAND]));
	p = world;
	p.made = typicalComposition(WorldClass::JupiterLike);
	check(!PlanetRules::strike(p, rock, 0.002, 0) && !PlanetRules::isAlive(p), "a giant has no ground");
	rock.life = { 0, 2, 0, 2, 0 };
	p = world;
	check(!PlanetRules::strike(p, rock, 0.002, 0), "only life in the ground travels");
}

static void otherPeopleComeLater()
{
	const auto mean = [](Form form) {
		simrng::seed(9);
		double sum = 0;
		for (int i = 0; i < 300; ++i)
		{
			Life life;
			Homeland home{ 3, 2.6, 80000, 80000, PlanetRules::peopleWait(form) };
			for (; !life.hasCivilization(); sum += 100) life.update(home, 100, 5, 1);
		}
		return sum / 300;
	};
	const double carbon = mean(CARBON_LIFE);
	near(carbon, TRIBAL_WAIT + TRIBAL_MEAN, 0.1 * carbon, "people of carbon");
	near(mean(METHANE_LIFE) / carbon, 3, 0.4, "of methane");
	near(mean(SULPHUR_LIFE) / carbon, 3, 0.4, "of sulphur");
	near(mean(EXOTIC_LIFE) / carbon, 10, 1.3, "exotic ones");
}

static void wordsFitTheFormOfLife()
{
	using namespace PlanetWords;
	const struct { Form form; const char* kind; const char* place; } cases[] = { { CARBON_LIFE, "Carbon-based", "by the shore" }, { METHANE_LIFE, "Methane-based", "by the shore" },
		{ SULPHUR_LIFE, "Sulphur-based", "on islands in a wide sea" }, { EXOTIC_LIFE, "Exotic", "on dry plains" } };
	for (const auto& c : cases)
	{
		PlanetState p = worldFor(c.form);
		const auto row = [&] {
			Memory memory;
			for (const Row& r : info(p, WorldClass::Rock, memory, 280).bottom)
				if (r.label == "Kind of life") return r.value;
			return std::string();
		};
		p.form = c.form;
		check(row().empty(), "no life, no kind of life");
		p.life = { 0.9, c.form == EXOTIC_LIFE ? 0.0 : 2.5, 0, 2.5, 0 };
		check(row() == c.kind, "kind of life: " + row());
		Memory memory;
		const std::string home = peoplePlace(p, 280, INTELLIGENT_GLOBAL, memory);
		check(home == c.place, std::string(c.kind) + " people live " + home);
		// Much colder and much hotter they need shelter
		for (const double factor : { 0.45, 3.0 })
		{
			PlanetState q = p;
			q.surface *= factor;
			memory = {};
			const std::string there = peoplePlace(q, 280, INTELLIGENT_GLOBAL, memory);
			check(there.find("shelters") != std::string::npos || there.find("underground") != std::string::npos, std::string(c.kind) + " people in bad weather live " + there);
		}
	}
	// A colony on dead ground lives as before
	Memory memory;
	PlanetState dead = worldFor(METHANE_LIFE);
	dead.form = METHANE_LIFE;
	check(peoplePlace(dead, 280, COLONY, memory) == "in heated shelters on the ice", "a colony " + peoplePlace(dead, 280, COLONY, memory));
}

static void starsBurnTheirFuelAtTheBaseRate()
{
	CelestialBody star(1000.0);
	const double before = star.getFuel(), perTime = star.fusionEnergy() * 0.00025;
	star.update_planet_sim(10, true, 1.0);
	near(before - star.getFuel(), 10 * perTime, 1e-9, "fuel of a star");
}

static void planetsStayWithinBounds()
{
	std::default_random_engine dice(11);
	const auto random = [&dice] { return std::uniform_real_distribution<double>(0, 1)(dice); };
	const double steps[] = { 1, 10, 50, 1000, 1e7 };
	for (int i = 0; i < 5000; ++i)
	{
		PlanetState p = randomPlanet(dice);
		const double warmth = random() < 0.1 ? 0 : std::pow(10, 0.5 + 3.5 * random());
		bool good = true;
		for (int k = 0; k < 20 && good; ++k)
		{
			if (k == 10)
			{
				PlanetState other = randomPlanet(dice);
				other.mass = p.mass * random();
				const PlanetState before = p;
				PlanetRules::hit(p, other, random());
				for (int n = 0; n < Composition::PARTS; ++n)
					near(p.made.body[n] * p.mass + p.mass, before.made.body[n] * before.mass + other.made.body[n] * other.mass + p.mass, 1e-9, "a hit keeps every ingredient");
			}
			const double mass = p.mass;
			PlanetRules::update(p, warmth, steps[i % 5], 30000 * random(), i % 3 ? 1 : 10 * random());
			good = healthy(p) && p.mass == mass;
		}
		check(good, "random planet " + std::to_string(i));
	}
	PlanetState extreme;
	extreme.mass = 1e-9;
	extreme.made.body[Composition::ROCK] = 1;
	extreme.made.air[Composition::N2] = 1e5;
	extreme.life.fill(3);
	for (const double dt : { 0.0, 1e-6, 1.0, 1e12 }) PlanetRules::update(extreme, 1e5, dt, 0);
	check(healthy(extreme), "extreme planet");
}

static void matterOnlyChangesInKnownWays()
{
	using C = Composition;
	PlanetState p;
	p.mass = 1;
	p.surface = p.core = 500;
	p.made.body = { 0.5, 0.2, 0.1, 0.05, 0, 0, 0, 0.05, 0.1, 0 };
	p.made.air = { 10, 10 };
	const auto before = p.made.body;
	for (int i = 0; i < 5000; ++i) PlanetRules::update(p, 600, 10, 5700);
	const auto& now = p.made.body;
	near(now[C::ROCK] - before[C::ROCK], before[C::WATER] - now[C::WATER] + before[C::ISOTOPES] - now[C::ISOTOPES], 1e-9, "water and isotopes become rock");
	near(now[C::CARBON] - before[C::CARBON], before[C::METHANE] - now[C::METHANE], 1e-9, "methane becomes carbon");
	check(now[C::METHANE] < 0.05 && now[C::WATER] < 0.05 && now[C::IRON] == before[C::IRON], "and iron stays");
}

static void timestepHardlyMattersForPlanets()
{
	const JsonValues json(std::filesystem::path(__FILE__).parent_path().parent_path() / "planet_check_values.json");
	for (int c = 0; c < 9; ++c)	// the stories
		for (const double seconds : { 60.0 })
		{
			const std::string path = "cases/" + std::to_string(c);
			const auto run = [&](double dt) {
				PlanetState p = readPlanet(json, path + "/start");
				for (int i = 0; i < seconds * PlanetRules::SECOND / dt; ++i) PlanetRules::update(p, json[path + "/warmth"], dt, json[path + "/light"]);
				return p;
			};
			const PlanetState exact = run(1);
			for (const double dt : { 10.0, 50.0 })
			{
				const PlanetState p = run(dt);
				double life = 0;
				for (int i = 0; i < PLACES; ++i) life = std::max(life, std::abs(p.life[i] - exact.life[i]) / 3);
				check(std::abs(p.surface / exact.surface - 1) < 0.02 && std::abs(p.core / exact.core - 1) < 0.01 && life < 0.03
					&& std::abs(p.made.pressure() - exact.made.pressure()) < 0.02 * (exact.made.pressure() + 5)
					&& std::abs(p.made.body[Composition::WATER] - exact.made.body[Composition::WATER]) < 0.002,
					"timestep " + std::to_string(int(dt)) + " in " + json.texts.at(path + "/name"));
			}
		}
}

static void mildAirKeepsAWorldMild()
{
	for (const double warmth : { 230.0, 240.0, 280.0 })
	{
		PlanetState p;
		p.mass = 30;
		p.surface = 288;
		p.core = 5500;
		p.made = typicalComposition(WorldClass::EarthLike);
		p.made.air = PlanetRules::mildAir(warmth, PlanetRules::coreWarmth(p), true);
		p.life = { 0.5, 2.5, 0, 2.5, 0 };
		double least = 1e9, most = 0;
		for (int i = 0; i < 30000; ++i)
		{
			PlanetRules::update(p, warmth, 50, 5700);
			least = std::min(least, p.surface);
			most = std::max(most, p.surface);
		}
		check(least > 265 && most < 320 && p.life[LAND] > 2.2, "a mild world stays mild at " + std::to_string(warmth) + ": " + std::to_string(least) + " to " + std::to_string(most) + " K, land " + std::to_string(p.life[LAND]));
	}
}

static void peopleLiveFromTheirLand()
{
	simrng::seed(5);
	Homeland home{ 3, 2.6, 80000, 80000 };
	const auto wait = [&home](Life& life, double rate) {
		double t = 0;
		for (; !life.hasCivilization() && t < 1e6; t += 10) life.update(home, 10, 5, rate);
		return t;
	};
	Life life;
	check(wait(life, 0) >= 1e6, "at life rate 0 no people appear");
	const double normal = wait(life, 1);
	check(normal > TRIBAL_WAIT && normal < TRIBAL_WAIT + 10 * TRIBAL_MEAN && life.getTypeEnum() == INTELLIGENT_TRIBAL && !life.getCivName().empty() && life.getId() == -1, "tribes after a while: " + std::to_string(normal));
	Life fast;
	check(wait(fast, 10) < TRIBAL_WAIT / 10 + TRIBAL_MEAN, "sooner at life rate 10");
	for (int i = 0; i < 100000 && life.getTypeEnum() == INTELLIGENT_TRIBAL; ++i) life.update(home, 10, 5, 1);
	check(life.getTypeEnum() == INTELLIGENT_GLOBAL, "then a global civilization");
	life.giveId(7);
	home.land = 1.2;
	home.level = 2;
	life.update(home, 10, 5, 1);
	check(life.getTypeEnum() == INTELLIGENT_TRIBAL && life.getId() == 7, "it falls back when the land withers");
	home.land = 0.5;
	home.level = 1;
	life.update(home, 10, 5, 1);
	check(!life.hasCivilization() && life.getTypeEnum() == SINGLECELL && life.getId() == -1 && life.getCivName().empty(), "and dies out, but not the other life");

	Life colony(3);
	home = {};
	for (int i = 0; i < 1000; ++i) colony.update(home, 10, 5, 1);
	check(colony.getTypeEnum() >= INTELLIGENT_INTERPLANETARY && colony.getId() == 3 && colony.getBmass() > 100, "a colony lives on a dead world");
}

// Every name the Type column of System Insight can show fits it, as does the Life column its longest text.
static void typeNamesFitSystemInsight()
{
	sf::Font font;
	check(diag::loadAppFont(font), "font");
	// TGUI cuts a cell off at this much inside both edges of its column.
	const float padding = std::round(std::max(font.getLineSpacing(11), 11.f) / 6.f);
	const auto fits = [&](const std::string& text, int column) {
		const sf::Text drawn(text, font, 11);
		const float width = drawn.findCharacterPos(text.size()).x, room = SystemInsight::kColumnWidths[column] - 2 * padding - 1;
		check(width <= room, "\"" + text + "\" fits System Insight: " + std::to_string(width) + " of " + std::to_string(room));
	};
	std::set<std::string> names = { StringConstants::PLANET_ASTEROID, StringConstants::PLANET_GAS_CLOUD, StringConstants::PLANET_ROCKY,
		StringConstants::PLANET_TERRESTRIAL, StringConstants::PLANET_GAS_GIANT, StringConstants::PLANET_BROWN_DWARF, StringConstants::PLANET_STAR,
		StringConstants::PLANET_WHITE_DWARF, StringConstants::PLANET_NEUTRON_STAR, StringConstants::PLANET_BLACK_HOLE,
		"Giant star", "Supergiant", "Pulsar", "Magnetar", "Supermassive black hole" };	// not reached by the masses below
	for (int kind = 1; kind < static_cast<int>(WorldClass::Count); ++kind)
		for (const double mass : { 1.0, 200.0 })	// some are called differently as asteroids
			for (const WorldClass mix : { static_cast<WorldClass>(kind), WorldClass::Rock })	// with much gas and with none
				names.insert(shownName(static_cast<WorldClass>(kind), mass, typicalComposition(mix)));
	for (int type = ROCKY; type <= BLACKHOLE; ++type)
		names.insert(CelestialBody::getTypeString(static_cast<BodyType>(type)));
	for (double mass = 1; mass < 100.0 * STARLIMIT; mass *= 1.05)	// the spectral classes and black holes
		names.insert(Planet(mass).getDisplayName());
	for (const auto& name : names)
		fits(name, 1);
	fits("Interplan. Grommualians", 6);	// the widest of Life::genCivName()
}

int main()
{
	heatColorsAreBlackbodyColors();
	onlyFallingMatterHits();
	effectsAgeWithTheSimulation();
	ribbonsHaveEvenWidth();
	ribbonsAreOnlyMadeInView();
	dustSeenInAnyPictureIsSpared();
	dustGlowsInTheColourOfItsHeat();
	typesFollowMass();
	whatItIsMadeOfSaysWhatItCanBe();
	radiusGrowsWithMassWithinType();
	massIsShownWithOneDecimalUnderTen();
	rocheLimits();
	sheddingFollowsDepthAndTime();
	tidalHeatingIsBounded();
	airGoesFirst();
	splittingOffNeverRefuels();
	gasIsNewFuelForStars();
	limitStaysWhileSheddingThroughTypes();
	shapeFollowsTheTide();
	predictorAgreesAboutSheddingBodies();
	bodiesCollideInsideEachOther();
	predictorAgreesAboutCollisions();
	gravityPointsTowardsTheOtherBody();
	segmentHitsCircle();
	plannedSystemsAreOrdered();
	plannedSystemsFitTheirCircle();
	plannedSystemsFillTheirCircle();
	nothingPullsAtLagrangePoints();
	lagrangePointsMatchKnownValues();
	lagrangePointsFadeWhenWrong();
	partnerIsTheStrongestPull();
	partnerDoesNotFlicker();
	orbitPathsMatchKnownShapes();
	orbitPathGoesThroughTheBody();
	rolledWorldsStayInTheirClass();
	worldsAreAsLargeAsWhatTheyAreMadeOf();
	sizeFollowsTheMix();
	raritiesMatchTheTables();
	matterIsNeitherMadeNorLost();
	carbonNeverBecomesDiamond();
	recipesGiveTheWorldBack();
	classesFollowTheRules();
	everyClassHasNameAndText();
	planetsLiveAsInTheLab();
	cloudsFollowTheSeas();
	wordsAreHeld();
	peopleAreTheTopLineOfLife();
	theFirstLifeTakesHalfAMinute();
	lifeIsToldInAWord();
	peopleLiveWhereTheyCan();
	thePlaceIsNotPartOfThePeople();
	gravityLeansTheDescriptions();
	classTextsAreTrue();
	cloudsAreNamedByWhatMostOfThemIs();
	rowsAgreeWithEachOther();
	starsAreToldPlainly();
	theFormOfLifeFollowsFromTheKind();
	lifeStartsByLuck();
	everyFormLivesInItsOwnWay();
	lifeInTheGroundSleeps();
	bodiesBringLife();
	otherPeopleComeLater();
	wordsFitTheFormOfLife();
	starsBurnTheirFuelAtTheBaseRate();
	planetsStayWithinBounds();
	matterOnlyChangesInKnownWays();
	timestepHardlyMattersForPlanets();
	mildAirKeepsAWorldMild();
	peopleLiveFromTheirLand();
	sameSeedSameNumbers();
	storedOptionsAreKeptInRange();
	oldDustIsFreed();
	normalGameKeepsItsMouse();
	typeNamesFitSystemInsight();
	std::cout << checks - failures << " of " << checks << " unit checks passed\n";
	return failures ? 1 : 0;
}

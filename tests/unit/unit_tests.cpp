// Fast checks of pure rules, without a window. Run through tests/run.py or directly.
#include "src/CONSTANTS.h"
#include "src/HeatSim.h"
#include "src/roche_limit.h"
#include "src/Effect.h"
#include "src/ribbon.h"
#include "src/physics_utils.h"
#include "src/rng.h"
#include "src/sim_objects/celestial_body.h"
#include "src/space.h"
#include "src/input.h"
#include "src/lagrange.h"
#include "src/object_info.h"
#include "src/orbit_path.h"
#include "src/test_mode.h"
#include "src/udp_server.h"
#include "src/user_functions.h"

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

static int failures = 0;
static int checks = 0;

static void check(bool ok, const std::string& what)
{
	++checks;
	if (ok) return;
	++failures;
	std::cout << "FAIL " << what << "\n";
}

static void near(double actual, double expected, double relative, const std::string& what)
{
	check(std::abs(actual - expected) <= relative * std::max(std::abs(expected), 1e-12),
		what + ": got " + std::to_string(actual) + ", expected " + std::to_string(expected));
}

static void typesFollowMass()
{
	const struct { double mass; BodyType type; } cases[] = {
		{ ROCKYLIMIT * 0.5, ROCKY }, { (ROCKYLIMIT + TERRESTRIALLIMIT) / 2, TERRESTRIAL },
		{ (TERRESTRIALLIMIT + BROWNDWARFLIMIT) / 2, GASGIANT }, { (BROWNDWARFLIMIT + GASGIANTLIMIT) / 2, BROWNDWARF },
		{ 1000, STAR }, { STARLIMIT * 1.1, STAR }, // heavier stars collapse when their fuel runs out
	};
	for (const auto& c : cases)
		check(Planet(c.mass).getType() == c.type, "type of mass " + std::to_string(c.mass));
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

// The limit is k x cbrt(heavy mass) / density, so a change of density at a type limit would make it jump.
static void limitStaysWhileSheddingThroughTypes()
{
	Planet hole(1e5);
	hole.setType(BLACKHOLE);
	for (const double mass : { 601.0, 401.0, 100.5 })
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

	Planet body(100.5);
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

	Planet merged(99.5);
	merged.incMass(1);
	check(merged.getSwelling() == 1.0 && merged.getRadius() == Planet(100.5).getRadius(), "only tides swell bodies");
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
	const Planet giant(100, 196.65, 17.35, -0.1125, -0.2148); // passes at 140; the limit is 204 and 159
	const auto predicted = predict_trajectory(space.getPlanets(), giant);
	check(predicted.reason == PredictionEndReason::Disintegration, "the prediction ends with a breakup");

	const int id = space.addPlanet(Planet(giant));
	sf::Vector2f last;
	for (int i = 0; i < 100 && space.findPlanetPtr(id); ++i)
	{
		last = space.findPlanetPtr(id)->getPosition();
		space.update();
	}
	check(!space.findPlanetPtr(id), "and so does the simulation");
	const float apart = std::hypot(last.x - predicted.endPoint.x, last.y - predicted.endPoint.y);
	check(apart < 25, "at the same place: " + std::to_string(apart) + " apart"); // the prediction moves 50 time units a step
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
		for (size_t i = 1; i < plan.orbits.size(); ++i)
			check(plan.orbits[i] > plan.orbits[i - 1], "orbits increase outwards");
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
	sf::VertexArray strip(sf::TriangleStrip);
	const auto add = [&] { appendRibbon(strip, line.size(), 1.5f, [&](std::size_t i) { return line[i]; }, [](std::size_t) { return sf::Color::White; }); };
	add();
	check(strip.getVertexCount() == 2 * line.size(), "two corners for each point");
	for (std::size_t i = 0; i < strip.getVertexCount(); i += 2)
		near(std::hypot(strip[i].position.x - strip[i + 1].position.x, strip[i].position.y - strip[i + 1].position.y), 3.0, 1e-5, "width of a ribbon");
	add();
	check(strip.getVertexCount() == 4 * line.size() + 2, "a second ribbon in the same strip");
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

int main()
{
	heatColorsAreBlackbodyColors();
	onlyFallingMatterHits();
	effectsAgeWithTheSimulation();
	ribbonsHaveEvenWidth();
	typesFollowMass();
	radiusGrowsWithMassWithinType();
	massIsShownWithOneDecimalUnderTen();
	rocheLimits();
	sheddingFollowsDepthAndTime();
	tidalHeatingIsBounded();
	splittingOffNeverRefuels();
	limitStaysWhileSheddingThroughTypes();
	shapeFollowsTheTide();
	predictorAgreesAboutSheddingBodies();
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
	sameSeedSameNumbers();
	storedOptionsAreKeptInRange();
	normalGameKeepsItsMouse();
	std::cout << checks - failures << " of " << checks << " unit checks passed\n";
	return failures ? 1 : 0;
}

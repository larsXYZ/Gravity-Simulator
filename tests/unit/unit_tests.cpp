// Fast checks of pure rules, without a window. Run through tests/run.py or directly.
#include "src/CONSTANTS.h"
#include "src/roche_limit.h"
#include "src/physics_utils.h"
#include "src/rng.h"
#include "src/sim_objects/celestial_body.h"
#include "src/space.h"
#include "src/input.h"
#include "src/test_mode.h"
#include "src/udp_server.h"

#include <cmath>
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

static void radiusGrowsWithMassWithinType()
{
	check(Planet(4).getRadius() < Planet(8).getRadius(), "rocky radius grows with mass");
	check(Planet(150).getRadius() < Planet(350).getRadius(), "gas giant radius grows with mass");
	near(Planet(8).getRadius(), std::cbrt(8.0) / 0.5, 0.01, "rocky radius formula");
}

static void rocheLimits()
{
	const double radii = 10;
	auto breached = [&](double dist, bool compact, bool magnetar) {
		return RocheLimit::isBreached(dist, radii, 10.0, 1000.0, compact, magnetar);
	};
	check(breached(14.9, false, false) && !breached(15.1, false, false), "normal limit is 1.5x");
	check(breached(29.9, true, false) && !breached(30.1, true, false), "compact remnant limit is 3x");
	check(breached(99.9, true, true) && !breached(100.1, true, true), "magnetar limit is 10x");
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
			check(plan.orbits.front() > plan.starRadius * 1.5, "innermost orbit is outside the Roche limit");
	}
}

static void sameSeedSameNumbers()
{
	simrng::seed(42); const auto a = simrng::engine()();
	simrng::engine()();
	simrng::seed(42); const auto b = simrng::engine()();
	check(a == b, "reseeding restarts the sequence");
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

int main()
{
	typesFollowMass();
	radiusGrowsWithMassWithinType();
	rocheLimits();
	gravityPointsTowardsTheOtherBody();
	segmentHitsCircle();
	plannedSystemsAreOrdered();
	sameSeedSameNumbers();
	normalGameKeepsItsMouse();
	std::cout << checks - failures << " of " << checks << " unit checks passed\n";
	return failures ? 1 : 0;
}

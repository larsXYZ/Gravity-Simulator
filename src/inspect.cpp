// Readouts of the simulation for tests and tools (UDP METRICS, OBJECT, HISTORY).
#include "space.h"

#include <cmath>
#include <cstdio>
#include <sstream>

namespace
{
	constexpr size_t MAX_SIM_EVENTS = 5000;

	std::string num(double value)
	{
		if (!std::isfinite(value))
			return "null";
		char buffer[32];
		std::snprintf(buffer, sizeof(buffer), "%.10g", value);
		return buffer;
	}

	// Same names as UDP ADD and the save files.
	const char* typeName(BodyType type)
	{
		static const char* names[] = { "ROCKY", "TERRESTRIAL", "GASGIANT", "BROWNDWARF",
			"STAR", "WHITEDWARF", "NEUTRONSTAR", "BLACKHOLE" };
		return names[type];
	}

	std::string quoted(const std::string& text)
	{
		std::string out = "\"";
		for (const char c : text)
		{
			if (c == '"' || c == '\\') out += '\\';
			if (static_cast<unsigned char>(c) >= 0x20) out += c;
		}
		return out + "\"";
	}
}

void Space::recordEvent(const char* kind, const Planet& body, int otherId)
{
	sim_events.push_back({ iteration, curr_time, kind, body.getId(),
		typeName(body.getType()), body.getMass(), otherId });
	if (sim_events.size() > MAX_SIM_EVENTS)
		sim_events.pop_front();
}

std::string Space::metricsJson() const
{
	double mass = 0, px = 0, py = 0, mx = 0, my = 0, angular = 0, kinetic = 0, potential = 0;
	int invalid = 0;
	for (size_t i = 0; i < planets.size(); ++i)
	{
		const Planet& p = planets[i];
		const double m = p.getMass();
		const double x = p.getPosition().x, y = p.getPosition().y;
		const double vx = p.getVelocity().x, vy = p.getVelocity().y;
		if (!std::isfinite(m + x + y + vx + vy + p.getTemp() + p.getRadius()))
		{
			++invalid;
			continue;
		}
		mass += m;
		mx += m * x;
		my += m * y;
		px += m * vx;
		py += m * vy;
		angular += m * (x * vy - y * vx);
		kinetic += 0.5 * m * (vx * vx + vy * vy);
		for (size_t j = i + 1; j < planets.size(); ++j)
		{
			const double dx = planets[j].getPosition().x - x, dy = planets[j].getPosition().y - y;
			const double dist = std::sqrt(std::max(dx * dx + dy * dy, 0.01)); // same floor as update()
			if (std::isfinite(dist))
				potential -= G * m * planets[j].getMass() / dist;
		}
	}

	std::ostringstream out;
	out << "{\"iteration\":" << iteration << ",\"time\":" << num(curr_time)
		<< ",\"bodies\":" << planets.size() << ",\"particles\":" << particles->size()
		<< ",\"colony_ships\":" << colony_ships.size()
		<< ",\"mass\":" << num(mass)
		<< ",\"center_x\":" << num(mass > 0 ? mx / mass : 0) << ",\"center_y\":" << num(mass > 0 ? my / mass : 0)
		<< ",\"momentum_x\":" << num(px) << ",\"momentum_y\":" << num(py)
		<< ",\"angular_momentum\":" << num(angular)
		<< ",\"kinetic_energy\":" << num(kinetic) << ",\"potential_energy\":" << num(potential)
		<< ",\"energy\":" << num(kinetic + potential)
		<< ",\"invalid_bodies\":" << invalid
		<< ",\"fps\":" << fps << ",\"update_ms\":" << num(update_ms) << ",\"draw_ms\":" << num(draw_ms) << "}";
	return out.str();
}

std::string Space::objectJson(const Planet& p) const
{
	static const char* subtypes[] = { "NONE", "PULSAR", "MAGNETAR" };
	std::ostringstream out;
	out << "{\"id\":" << p.getId() << ",\"name\":" << quoted(p.getName())
		<< ",\"type\":\"" << typeName(p.getType()) << "\""
		<< ",\"subtype\":\"" << subtypes[p.getSubType()] << "\""
		<< ",\"x\":" << num(p.getPosition().x) << ",\"y\":" << num(p.getPosition().y)
		<< ",\"xv\":" << num(p.getVelocity().x) << ",\"yv\":" << num(p.getVelocity().y)
		<< ",\"mass\":" << num(p.getMass()) << ",\"radius\":" << num(p.getRadius())
		<< ",\"temp\":" << num(p.getTemp())
		<< ",\"fuel\":" << num(p.getFuel()) << ",\"age\":" << num(p.getAge())
		<< ",\"atmosphere\":" << num(p.getCurrentAtmosphere())
		<< ",\"attractor\":" << p.getStrongestAttractorId()
		<< ",\"life_level\":" << static_cast<int>(p.getLife().getTypeEnum())
		<< ",\"biomass\":" << num(p.getLife().getBmass())
		<< ",\"supported_biomass\":" << num(p.getSupportedBiomass())
		<< ",\"civ_name\":" << quoted(p.getLife().getCivName()) << "}";
	return out.str();
}

std::string Space::lagrangeJson()
{
	object_info.updatePartner(*this);
	const auto pair = object_info.lagrangePair(*this);
	if (!pair)
		return "NONE";
	std::ostringstream out;
	out << "{\"primary\":" << pair->primaryId << ",\"secondary\":" << pair->secondaryId << ",\"points\":[";
	for (int i = 0; i < 5; ++i)
	{
		const lagrange::Point& p = pair->points[i];
		out << (i ? "," : "") << "{\"name\":\"L" << i + 1 << "\",\"x\":" << num(p.x) << ",\"y\":" << num(p.y)
			<< ",\"stable\":" << (p.stable ? "true" : "false") << ",\"confidence\":" << num(p.confidence) << "}";
	}
	out << "]}";
	return out.str();
}

std::string Space::historyJson(int sinceIteration) const
{
	std::ostringstream out;
	out << "[";
	bool first = true;
	for (const SimEvent& e : sim_events)
	{
		if (e.iteration < sinceIteration)
			continue;
		if (!first) out << ",";
		first = false;
		out << "{\"iteration\":" << e.iteration << ",\"time\":" << num(e.time)
			<< ",\"kind\":\"" << e.kind << "\",\"id\":" << e.id << ",\"type\":\"" << e.type << "\""
			<< ",\"mass\":" << num(e.mass) << ",\"other\":" << e.otherId << "}";
	}
	out << "]";
	return out.str();
}

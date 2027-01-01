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

	// {"rock":0.65,...}
	template <size_t N>
	std::string named(const std::array<const char*, N>& names, const std::array<double, N>& values)
	{
		std::string out = "{";
		for (size_t i = 0; i < N; ++i)
			out += (i ? ",\"" : "\"") + std::string(names[i]) + "\":" + num(values[i]);
		return out + "}";
	}

	// All that the rules of planets know and work out, for worlds only.
	std::string planetText(const Planet& p)
	{
		if (!p.isWorld())
			return "";
		static const char* forms[] = { "none", "open", "vapour", "frozen" };
		const PlanetState planet = p.getPlanet();
		const auto words = PlanetRules::describe(planet);
		const auto shown = PlanetRules::shownSea(planet);
		const auto sea = shown.sea >= 0 ? PlanetRules::seaState(planet, shown.sea) : PlanetRules::SeaState{};
		std::ostringstream out;
		out << ",\"atmosphere\":" << num(p.getCurrentAtmosphere())
			<< ",\"air\":" << named(Composition::AIR_NAMES, planet.made.air)
			<< ",\"greenhouse\":" << num(p.getGreenhouse())
			<< ",\"warmth\":" << num(p.getWarmth()) << ",\"starlight\":" << num(p.getStarlight())
			<< ",\"surface_text\":" << quoted(words.surface) << ",\"ocean_text\":" << quoted(words.ocean)
			<< ",\"core_text\":" << quoted(words.core)
			<< ",\"sea\":{\"kind\":\"" << (shown.sea >= 0 ? PlanetRules::SEA_NAMES[shown.sea] : "none")
			<< "\",\"form\":\"" << forms[static_cast<int>(shown.form)] << "\",\"cover\":" << num(sea.cover)
			<< ",\"open\":" << num(sea.open) << ",\"frozen\":" << num(sea.frozen) << ",\"vapour\":" << num(sea.vapour) << "}"
			<< ",\"clouds\":" << num(p.getClouds().cover)
			<< ",\"sea_floor\":" << num(p.getSeaFloor())
			<< ",\"core\":" << num(planet.core) << ",\"field\":" << num(PlanetRules::fieldOf(planet))
			<< ",\"volcanoes\":" << num(PlanetRules::volcanoes(planet))
			<< ",\"life\":" << named(PlanetRules::PLACE_NAMES, planet.life)
			<< ",\"life_limits\":" << named(PlanetRules::PLACE_NAMES, PlanetRules::lifeLimits(planet, p.getStarWarmth()))
			<< ",\"life_form\":\"" << PlanetRules::FORM_NAMES[planet.form] << "\""
			<< ",\"life_light\":" << num(planet.light) << ",\"luck\":" << num(planet.luck);
		return out.str();
	}
}

void Space::recordEvent(const char* kind, const Planet& body, int otherId)
{
	addSimEvent({ iteration, curr_time, kind, body.getId(), typeName(body.getType()), body.getMass(), otherId });
}

void Space::addSimEvent(const SimEvent& event)
{
	sim_events.push_back(event);
	if (sim_events.size() > MAX_SIM_EVENTS)
		sim_events.pop_front();
}

std::string Space::metricsJson() const
{
	double mass = 0, px = 0, py = 0, mx = 0, my = 0, angular = 0, kinetic = 0, potential = 0;
	int invalid = 0;
	double remnants = 0;
	std::array<double, Composition::PARTS> ingredients{};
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
		for (size_t part = 0; part < ingredients.size(); ++part)
			ingredients[part] += m * p.getComposition().body[part];
		if (!p.getComposition().known())
			remnants += m;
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
		<< ",\"effects\":" << explosions.size() + starshine_fades.size() + torn_body_fades.size()
		<< ",\"colony_ships\":" << colony_ships.size()
		<< ",\"mass\":" << num(mass)
		<< ",\"ingredients\":" << named(Composition::PART_NAMES, ingredients) << ",\"remnants\":" << num(remnants)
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
		<< ",\"class\":" << quoted(className(p.getWorldClass())) << ",\"class_text\":" << quoted(shownText(p.getWorldClass(), p.getMass()))
		<< ",\"super_rare\":" << (isSuperRare(p.getWorldClass()) ? "true" : "false")
		<< ",\"made_of\":" << named(Composition::PART_NAMES, p.getComposition().body)
		<< planetText(p)
		<< ",\"attractor\":" << p.getStrongestAttractorId()
		<< ",\"life_level\":" << static_cast<int>(p.getLife().getTypeEnum())
		<< ",\"biomass\":" << num(p.getLife().getBmass())
		<< ",\"supported_biomass\":" << num(p.getSupportedBiomass())
		<< ",\"civ_id\":" << p.getLife().getId()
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

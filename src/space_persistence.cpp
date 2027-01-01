// Save files (DUMP/LOAD, F5/F7) and options.json.
#include "space.h"

#include "space_persistence.h"
#include "diagnostics.h"
#include "rng.h"
#include "roche_limit.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <sstream>

std::filesystem::path saveStatePath()
{
	const char* appData = std::getenv("APPDATA");
	if (appData) {
		auto dir = std::filesystem::path(appData) / "Gravity-Simulator";
		std::error_code ec;
		std::filesystem::create_directories(dir, ec);
		if (ec)
			diag::warn("Config", "Could not create configuration directory", dir.string() + ": " + ec.message());
		return dir / "savestate.json";
	}
	return "savestate.json";
}

static std::filesystem::path optionsPath()
{
	const char* appData = std::getenv("APPDATA");
	if (appData) {
		auto dir = std::filesystem::path(appData) / "Gravity-Simulator";
		std::error_code ec;
		std::filesystem::create_directories(dir, ec);
		if (ec)
			diag::warn("Config", "Could not create configuration directory", dir.string() + ": " + ec.message());
		return dir / "options.json";
	}
	return "options.json";
}

static std::string saveTypeName(BodyType t)
{
	switch (t) {
	case ROCKY: return "ROCKY"; case TERRESTRIAL: return "TERRESTRIAL";
	case GASGIANT: return "GASGIANT"; case BROWNDWARF: return "BROWNDWARF";
	case STAR: return "STAR"; case WHITEDWARF: return "WHITEDWARF";
	case NEUTRONSTAR: return "NEUTRONSTAR"; case BLACKHOLE: return "BLACKHOLE";
	default: return "ROCKY";
	}
}

static std::string saveSubTypeName(StellarSubType t)
{
	switch (t) {
	case PULSAR: return "PULSAR"; case MAGNETAR: return "MAGNETAR";
	default: return "NONE";
	}
}

std::string jsonEscape(const std::string& s)
{
	std::string out;
	for (char c : s) {
		if (c == '"' || c == '\\') out += '\\';
		out += c;
	}
	return out;
}

static std::string jsonNum(double v)
{
	if (!std::isfinite(v)) v = 0.0;
	std::ostringstream oss;
	oss << std::setprecision(17) << v;
	return oss.str();
}

std::string Space::dumpState(const sf::View* view) const
{
	std::ostringstream oss;
	oss << "{\"format\":\"gravity-simulator-save\",\"version\":1";
	oss << ",\"curr_time\":" << jsonNum(curr_time);
	oss << ",\"iteration\":" << iteration;
	oss << ",\"config\":{";
	oss << "\"paused\":" << (config.paused ? 1 : 0);
	oss << ",\"gravity_enabled\":" << (config.gravity_enabled ? 1 : 0);
	oss << ",\"heat_enabled\":" << (config.heat_enabled ? 1 : 0);
	oss << ",\"show_gui\":" << (config.show_gui ? 1 : 0);
	oss << ",\"bloom_enabled\":" << (config.bloom_enabled ? 1 : 0);
	oss << ",\"autobound\":" << (config.autobound ? 1 : 0);
	oss << ",\"autobound_size\":" << config.autobound_size;
	oss << ",\"layer_gravity\":" << (config.layer_gravity ? 1 : 0);
	oss << ",\"layer_temperature\":" << (config.layer_temperature ? 1 : 0);
	oss << ",\"layer_gravity_vectors\":" << (config.layer_gravity_vectors ? 1 : 0);
	oss << ",\"layer_life\":" << (config.layer_life ? 1 : 0);
	oss << ",\"layer_trails\":" << (config.layer_trails ? 1 : 0);
	oss << ",\"layer_habitability\":" << (config.layer_habitability ? 1 : 0);
	oss << ",\"layer_orbit\":" << (config.layer_orbit ? 1 : 0);
	oss << ",\"layer_roche\":" << (config.layer_roche ? 1 : 0);
	oss << ",\"layer_lagrange\":" << (config.layer_lagrange ? 1 : 0);
	// Legacy mirror of layer_life so older builds still load life visuals correctly.
	oss << ",\"render_life_always\":" << (config.layer_life ? 1 : 0);
	oss << ",\"viz_density\":" << config.viz_density;
	oss << ",\"timestep\":" << jsonNum(config.timestep_slider_value);
	oss << ",\"fuel_burn_rate\":" << jsonNum(config.fuel_burn_rate);
	oss << ",\"life_rate\":" << jsonNum(config.life_rate);
	oss << ",\"rng_seed\":" << config.rng_seed;
	oss << ",\"predictor_max_bodies\":" << config.predictor_max_bodies;
	oss << ",\"predictor_mass_ratio\":" << jsonNum(config.predictor_mass_ratio);
	oss << ",\"predictor_corridor\":" << jsonNum(config.predictor_corridor_factor);
	oss << ",\"temperature_unit\":" << config.temperature_unit;
	oss << ",\"max_particles\":" << config.max_particles;
	oss << "}";
	if (view) {
		const auto c = view->getCenter();
		const auto s = view->getSize();
		oss << ",\"camera\":{\"cx\":" << jsonNum(c.x) << ",\"cy\":" << jsonNum(c.y)
			<< ",\"w\":" << jsonNum(s.x) << ",\"h\":" << jsonNum(s.y) << "}";
	}
	oss << ",\"bodies\":[";
	bool first = true;
	for (const auto* list : { &planets, &pending_planets })
	for (const auto& p : *list) {
		if (p.isMarkedForRemoval()) continue; // gone with the next update
		if (!first) oss << ",";
		first = false;
		oss << "{\"id\":" << p.getId()
			<< ",\"name\":\"" << jsonEscape(p.getName()) << "\""
			<< ",\"x\":" << jsonNum(p.getPosition().x)
			<< ",\"y\":" << jsonNum(p.getPosition().y)
			<< ",\"xv\":" << jsonNum(p.getVelocity().x)
			<< ",\"yv\":" << jsonNum(p.getVelocity().y)
			<< ",\"mass\":" << jsonNum(p.getMass())
			<< ",\"type\":\"" << saveTypeName(p.getType()) << "\""
			<< ",\"subtype\":\"" << saveSubTypeName(p.getSubType()) << "\""
			<< ",\"temp\":" << jsonNum(p.getTemp())
			<< ",\"fuel\":" << jsonNum(p.getFuel())
			<< ",\"age\":" << jsonNum(p.getAge())
			<< ",\"life_level\":" << static_cast<int>(p.getLife().getTypeEnum())
			<< ",\"atmo_r\":" << (int)p.atmoColor.r
			<< ",\"atmo_g\":" << (int)p.atmoColor.g
			<< ",\"atmo_b\":" << (int)p.atmoColor.b
			<< ",\"class\":\"" << className(p.getWorldClass()) << "\"";
		for (int i = 0; i < Composition::PARTS; ++i)
			oss << ",\"made_" << Composition::PART_NAMES[i] << "\":" << jsonNum(p.state.made.body[i]);
		if (p.isWorld())
		{
			for (int i = 0; i < Composition::AIRS; ++i)
				oss << ",\"air_" << Composition::AIR_NAMES[i] << "\":" << jsonNum(p.state.made.air[i]); // kPa
			oss << ",\"core\":" << jsonNum(p.state.core);
			for (int i = 0; i < PLACES; ++i)
				oss << ",\"life_" << PlanetRules::PLACE_NAMES[i] << "\":" << jsonNum(p.state.life[i]);
			oss << ",\"life_light\":" << jsonNum(p.state.light)
				<< ",\"luck\":" << jsonNum(p.state.luck)
				<< ",\"warmth\":" << jsonNum(p.warmth)
				<< ",\"starlight\":" << jsonNum(p.starlight)
				<< ",\"life_natural\":" << p.getLife().getNaturalLevel()
				<< ",\"life_settled\":" << jsonNum(p.getLife().getSettled())
				<< ",\"life_timer\":" << p.getLife().getTimer();
		}
		oss << ",\"life_biomass\":" << jsonNum(p.getLife().getBmass())
			<< ",\"civ_id\":" << p.getLife().getId()
			<< ",\"civ_name\":\"" << jsonEscape(p.getLife().getCivName()) << "\""
			<< ",\"civ_desc\":\"" << jsonEscape(p.getLife().getDesc()) << "\""
			<< ",\"civ_r\":" << (int)p.getLife().getCol().r
			<< ",\"civ_g\":" << (int)p.getLife().getCol().g
			<< ",\"civ_b\":" << (int)p.getLife().getCol().b;
		// Only bodies changed by tides
		if (p.tidal_stretch > 0.0)
			oss << ",\"tidal_stretch\":" << jsonNum(p.tidal_stretch) << ",\"tidal_angle\":" << jsonNum(p.tidal_angle);
		if (p.isWorld() && p.seaFloor > PlanetRules::seaLevel(p.getPlanet()))
			oss << ",\"sea_floor\":" << jsonNum(p.seaFloor);
		if (p.isWorld() && p.state.form != CARBON_LIFE && PlanetRules::isAlive(p.state))
			oss << ",\"life_form\":\"" << PlanetRules::FORM_NAMES[p.state.form] << "\"";
		if (p.piece)
			oss << ",\"piece\":1";
		if (p.swelling != 1.0)
			oss << ",\"swelling\":" << jsonNum(p.swelling);
		oss << "}";
	}
	oss << "],\"particles\":" << particles->dumpParticles() << "}";
	return oss.str();
}

// Just after the colon of a key. A text that happens to be the same is not a key.
static size_t jsonValueAt(const std::string& s, const std::string& key, size_t start)
{
	const std::string pat = "\"" + key + "\"";
	for (size_t pos = s.find(pat, start); pos != std::string::npos; pos = s.find(pat, pos + 1))
	{
		const size_t colon = s.find_first_not_of(" \t\r\n", pos + pat.size());
		if (colon != std::string::npos && s[colon] == ':')
			return colon + 1;
	}
	return std::string::npos;
}

// The first of this bracket from start on that is not part of a text.
static size_t jsonBracket(const std::string& s, char bracket, size_t start)
{
	bool inText = false;
	for (size_t pos = start; pos < s.size(); ++pos)
	{
		if (s[pos] == '\\') ++pos;
		else if (s[pos] == '"') inText = !inText;
		else if (s[pos] == bracket && !inText) return pos;
	}
	return std::string::npos;
}

bool jsonBlock(const std::string& s, const std::string& key, size_t& start, size_t& end)
{
	start = jsonValueAt(s, key, 0);
	if (start != std::string::npos) start = s.find_first_not_of(" \t\r\n", start);
	if (start == std::string::npos || s[start] != '{') return false;
	end = jsonBracket(s, '}', start);
	if (end == std::string::npos) return false;
	++end;
	return true;
}

bool replaceFile(const std::filesystem::path& path, const std::string& text, std::ios::openmode mode)
{
	std::filesystem::path unfinished = path;
	unfinished += ".tmp";
	std::ofstream out(unfinished, std::ios::trunc | mode);
	out << text;
	out.close();
	std::error_code ec;
	if (out)
		std::filesystem::rename(unfinished, path, ec);
	if (out && !ec)
		return true;
	std::filesystem::remove(unfinished, ec);
	return false;
}

bool jsonNumberAt(const std::string& s, const std::string& key, size_t start, double& out)
{
	size_t pos = jsonValueAt(s, key, start);
	if (pos == std::string::npos) return false;
	while (pos < s.size() && (s[pos] == ' ' || s[pos] == '\t')) ++pos;
	try {
		size_t used = 0;
		out = std::stod(s.substr(pos), &used);
		return used > 0;
	} catch (...) { return false; }
}

bool jsonStringAt(const std::string& s, const std::string& key, size_t start, std::string& out)
{
	size_t pos = jsonValueAt(s, key, start);
	if (pos == std::string::npos) return false;
	pos = s.find('"', pos);
	if (pos == std::string::npos) return false;
	++pos;
	out.clear();
	while (pos < s.size()) {
		char c = s[pos++];
		if (c == '"') return true;
		if (c == '\\' && pos < s.size()) {
			char e = s[pos++];
			if (e == 'n') out += '\n';
			else if (e == 't') out += '\t';
			else if (e == 'r') out += '\r';
			else if (e == 'u' && pos + 4 <= s.size()) {
				sf::Utf8::encode(std::strtoul(s.substr(pos, 4).c_str(), nullptr, 16), std::back_inserter(out), '?');
				pos += 4;
			}
			else out += e;
		} else out += c;
	}
	return false;
}

void Space::loadOptions()
{
	const std::filesystem::path path = optionsPath();
	std::error_code existsEc;
	const bool existed = std::filesystem::exists(path, existsEc);
	std::ifstream in(path);
	if (!in)
	{
		// Missing file is the normal first run; unreadable existing file warns.
		if (existed && !existsEc)
			diag::warn("Options", "options.json could not be read; using defaults", path.string());
		return;
	}
	const std::string json((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
	if (json.empty())
	{
		diag::warn("Options", "options.json is empty; using defaults", path.string());
		return;
	}

	// Missing, partial or corrupt files simply keep the defaults for fields
	// that cannot be read; out-of-range values are clamped. Warn once on
	// obviously corrupt content (not an object / no key-value separator).
	{
		size_t first = json.find_first_not_of(" \t\r\n");
		bool looksLikeObject = first != std::string::npos && json[first] == '{';
		bool hasColon = json.find(':') != std::string::npos;
		bool emptyObject = json.find_first_not_of(" \t\r\n{}") == std::string::npos;
		if (!looksLikeObject || (!hasColon && !emptyObject))
		{
			diag::warn("Options", "options.json could not be read; using defaults", path.string());
			return;
		}
	}

	double v = 0.0;
	auto readBool = [&](const char* key, bool& out) {
		if (jsonNumberAt(json, key, 0, v) && std::isfinite(v)) out = (v != 0.0);
	};
	readBool("gravity_enabled", config.gravity_enabled);
	readBool("heat_enabled", config.heat_enabled);
	readBool("bloom_enabled", config.bloom_enabled);
	readBool("autobound", config.autobound);
	readBool("layer_gravity", config.layer_gravity);
	readBool("layer_temperature", config.layer_temperature);
	readBool("layer_gravity_vectors", config.layer_gravity_vectors);
	readBool("layer_life", config.layer_life);
	readBool("layer_trails", config.layer_trails);
	readBool("layer_habitability", config.layer_habitability);
	readBool("layer_orbit", config.layer_orbit);
	readBool("layer_roche", config.layer_roche);
	readBool("layer_lagrange", config.layer_lagrange);
	if (jsonNumberAt(json, "fuel_burn_rate", 0, v) && std::isfinite(v))
		config.fuel_burn_rate = std::clamp(v, 0.0, FUEL_BURN_MAX);
	if (jsonNumberAt(json, "life_rate", 0, v) && std::isfinite(v))
		config.life_rate = std::clamp(v, 0.0, LIFE_RATE_MAX);
	if (jsonNumberAt(json, "autobound_size", 0, v) && std::isfinite(v))
		config.autobound_size = autoboundSize(v);
	if (jsonNumberAt(json, "temperature_unit", 0, v) && std::isfinite(v))
		config.temperature_unit = std::clamp(static_cast<int>(std::lround(v)), 0, 2);
	if (jsonNumberAt(json, "viz_density", 0, v) && std::isfinite(v))
		config.viz_density = std::clamp(static_cast<int>(std::lround(v)), VIZ_DENSITY_MIN, VIZ_DENSITY_MAX);
	if (jsonNumberAt(json, "predictor_max_bodies", 0, v) && std::isfinite(v))
		config.predictor_max_bodies = std::clamp(static_cast<int>(std::lround(v)), 1, 100);
	if (jsonNumberAt(json, "predictor_mass_ratio", 0, v) && std::isfinite(v))
		config.predictor_mass_ratio = std::clamp(v, 0.0, 0.5);
	if (jsonNumberAt(json, "predictor_corridor_factor", 0, v) && std::isfinite(v))
		config.predictor_corridor_factor = std::clamp(v, 0.0, 10.0);
	if (jsonNumberAt(json, "max_particles", 0, v) && std::isfinite(v))
		config.max_particles = std::clamp(static_cast<int>(std::lround(v)), MAX_PARTICLES_MIN, MAX_PARTICLES_MAX);
	readBool("show_console", config.show_console);
}

void Space::saveOptions()
{
	if (suppress_option_save) return;
	const SimConfig config = userOptions(); // not what a scenario has set
	const std::filesystem::path path = optionsPath();
	std::ostringstream out;
	out << "{\n";
	out << "  \"gravity_enabled\": " << (config.gravity_enabled ? 1 : 0) << ",\n";
	out << "  \"heat_enabled\": " << (config.heat_enabled ? 1 : 0) << ",\n";
	out << "  \"bloom_enabled\": " << (config.bloom_enabled ? 1 : 0) << ",\n";
	out << "  \"autobound\": " << (config.autobound ? 1 : 0) << ",\n";
	out << "  \"autobound_size\": " << config.autobound_size << ",\n";
	out << "  \"fuel_burn_rate\": " << jsonNum(config.fuel_burn_rate) << ",\n";
	out << "  \"life_rate\": " << jsonNum(config.life_rate) << ",\n";
	out << "  \"temperature_unit\": " << config.temperature_unit << ",\n";
	out << "  \"layer_gravity\": " << (config.layer_gravity ? 1 : 0) << ",\n";
	out << "  \"layer_temperature\": " << (config.layer_temperature ? 1 : 0) << ",\n";
	out << "  \"layer_gravity_vectors\": " << (config.layer_gravity_vectors ? 1 : 0) << ",\n";
	out << "  \"layer_life\": " << (config.layer_life ? 1 : 0) << ",\n";
	out << "  \"layer_trails\": " << (config.layer_trails ? 1 : 0) << ",\n";
	out << "  \"layer_habitability\": " << (config.layer_habitability ? 1 : 0) << ",\n";
	out << "  \"layer_orbit\": " << (config.layer_orbit ? 1 : 0) << ",\n";
	out << "  \"layer_roche\": " << (config.layer_roche ? 1 : 0) << ",\n";
	out << "  \"layer_lagrange\": " << (config.layer_lagrange ? 1 : 0) << ",\n";
	out << "  \"viz_density\": " << config.viz_density << ",\n";
	out << "  \"predictor_max_bodies\": " << config.predictor_max_bodies << ",\n";
	out << "  \"predictor_mass_ratio\": " << jsonNum(config.predictor_mass_ratio) << ",\n";
	out << "  \"predictor_corridor_factor\": " << jsonNum(config.predictor_corridor_factor) << ",\n";
	out << "  \"max_particles\": " << config.max_particles << ",\n";
	out << "  \"show_console\": " << (config.show_console ? 1 : 0) << "\n";
	out << "}\n";
	if (!replaceFile(path, out.str()))
		diag::error("Options", "Could not save options", path.string());
}

static bool parseSaveType(const std::string& name, BodyType& out)
{
	if (name == "ROCKY") { out = ROCKY; return true; }
	if (name == "TERRESTRIAL") { out = TERRESTRIAL; return true; }
	if (name == "GASGIANT") { out = GASGIANT; return true; }
	if (name == "BROWNDWARF") { out = BROWNDWARF; return true; }
	if (name == "STAR") { out = STAR; return true; }
	if (name == "WHITEDWARF") { out = WHITEDWARF; return true; }
	if (name == "NEUTRONSTAR") { out = NEUTRONSTAR; return true; }
	if (name == "BLACKHOLE") { out = BLACKHOLE; return true; }
	return false;
}

static bool parseSaveSubType(const std::string& name, StellarSubType& out)
{
	if (name == "PULSAR") { out = PULSAR; return true; }
	if (name == "MAGNETAR") { out = MAGNETAR; return true; }
	if (name == "NONE") { out = SUBTYPE_NONE; return true; }
	return false;
}

static double savedNumber(const std::string& obj, const std::string& key, double usual)
{
	double v;
	return jsonNumberAt(obj, key, 0, v) && std::isfinite(v) ? std::max(0.0, v) : usual;
}

// What is missing in files from older versions, and in bodies written by hand, is the same on every load.
// Worlds with life or at a mild temperature then get what keeps them alive: iron, a hot core with a trace of
// isotopes, water, and air for the warmth of their place. The rules settle the rest.
static PlanetState savedPlanet(const std::string& obj, const Planet& p, int id, int level, double warmth)
{
	PlanetState planet;
	if (p.isCompactRemnant())
		return planet;
	std::default_random_engine dice(static_cast<uint32_t>(id) * 2654435761u + 7u);
	const double luck = std::uniform_real_distribution<double>(0.0, 1.0)(dice);
	const bool colony = level >= INTELLIGENT_INTERPLANETARY;	// lives anywhere
	const bool alive = level != NONE && p.getType() <= TERRESTRIAL && !(colony && p.getType() == ROCKY);
	const bool mild = alive || (p.getType() == TERRESTRIAL && p.getTemp() >= 250.0 && p.getTemp() <= 350.0);

	const Composition usual = defaultComposition(p.getType(), p.getMass(), p.getTemp(), alive, id);
	auto& made = planet.made;
	for (int i = 0; i < Composition::PARTS; ++i)
		made.body[i] = savedNumber(obj, std::string("made_") + Composition::PART_NAMES[i], 0.0);
	const bool knownBody = made.known();
	if (!knownBody)
		made.body = usual.body;
	made.normalize();
	if (!p.isWorld())
		return planet;

	double v;
	const bool isNew = jsonNumberAt(obj, "core", 0, v);
	constexpr double WARM_CORE = 5500;	// K
	planet.mass = p.getMass();
	planet.surface = p.getTemp();
	if (!isNew && !jsonNumberAt(obj, "made_isotopes", 0, v))	// not known before
	{
		made.body[Composition::ISOTOPES] = mild ? 0.0025 : usual.body[Composition::ISOTOPES];
		made.normalize();
	}
	planet.core = isNew ? savedNumber(obj, "core", 0.0) : mild ? WARM_CORE : chooseCore(made, p.getMass(), p.getTemp(), dice);
	planet.luck = std::min(savedNumber(obj, "luck", luck), 1.0);

	// Air: now kPa of each gas, before that shares of atmo_cur.
	for (int i = 0; i < Composition::AIRS; ++i)
		made.air[i] = savedNumber(obj, std::string("air_") + Composition::AIR_NAMES[i], 0.0);
	const double given = made.pressure(), oldPressure = savedNumber(obj, "atmo_cur", -1.0);
	if (!isNew && p.getType() == GASGIANT)	// the pressure of giants was not kept
		made.air = usual.air;
	else if (oldPressure >= 0.0 && given > 0.0)
		for (double& gas : made.air) gas *= oldPressure / given;
	else if (!isNew && given <= 0.0)
	{
		if (mild)
			made.air = PlanetRules::mildAir(warmth, PlanetRules::coreWarmth(planet), level >= MULTICELL_COMPLEX);
		else if (oldPressure < 0.0)
			made.air = usual.air;
		else if (usual.pressure() > 0.0)
			for (int i = 0; i < Composition::AIRS; ++i) made.air[i] = usual.air[i] / usual.pressure() * oldPressure;
		else
			made.air[Composition::N2] = oldPressure;
	}

	// Life: before it had places, there was one level for the whole planet.
	planet.light = savedNumber(obj, "life_light", 0.0);
	std::string form;
	if (jsonStringAt(obj, "life_form", 0, form))
		for (int i = 0; i < FORMS; ++i)
			if (form == PlanetRules::FORM_NAMES[i]) planet.form = static_cast<Form>(i);
	if (isNew)
		for (int i = 0; i < PLACES; ++i)
			planet.life[i] = std::min(savedNumber(obj, std::string("life_") + PlanetRules::PLACE_NAMES[i], 0.0), 3.0);
	else if (alive && level != COLONY)
	{
		planet.life[OCEAN] = planet.life[LAND] = level == SINGLECELL ? 0.5 : level == MULTICELL_SIMPLE ? 1.5 : 2.5;
		planet.life[GROUND] = 0.5;
	}
	return planet;
}

bool Space::loadState(const std::string& file, sf::View* view, std::string& err)
{
	// The description of a scenario may contain anything; it is only for the menu.
	std::string json = file;
	size_t blockStart, blockEnd;
	if (jsonBlock(json, "scenario", blockStart, blockEnd))
		json.replace(blockStart, blockEnd - blockStart, "0");

	const size_t bodiesPos = json.find("\"bodies\"");
	if (bodiesPos == std::string::npos) { err = "no bodies array"; return false; }

	const size_t bodiesEnd = jsonBracket(json, ']', bodiesPos);
	if (bodiesEnd == std::string::npos) { err = "malformed bodies array"; return false; }

	std::vector<Planet> loaded;
	std::vector<std::string> texts;	// of each body
	std::unordered_set<int> ids;
	int maxId = -1, maxPeopleId = 0;
	size_t pos = bodiesPos;
	while (true) {
		size_t objStart = json.find('{', pos);
		if (objStart == std::string::npos || objStart > bodiesEnd) break;
		size_t objEnd = jsonBracket(json, '}', objStart);
		if (objEnd == std::string::npos) break;
		const std::string obj = json.substr(objStart, objEnd - objStart + 1);
		pos = objEnd + 1;

		double x, y, xv, yv, mass;
		std::string typeName;
		if (!jsonNumberAt(obj, "x", 0, x) || !jsonNumberAt(obj, "y", 0, y) ||
			!jsonNumberAt(obj, "xv", 0, xv) || !jsonNumberAt(obj, "yv", 0, yv) ||
			!jsonNumberAt(obj, "mass", 0, mass) || !jsonStringAt(obj, "type", 0, typeName)) {
			err = "body missing required field"; return false;
		}
		if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(xv) || !std::isfinite(yv) ||
			!std::isfinite(mass) || mass <= 0.0 || mass > 1e12) {
			err = "body has invalid numeric field"; return false;
		}
		BodyType type;
		if (!parseSaveType(typeName, type)) { err = "unknown body type: " + typeName; return false; }

		Planet p(mass, x, y, xv, yv);
		p.setType(type);
		std::string subName = "NONE";
		StellarSubType sub = SUBTYPE_NONE;
		if (jsonStringAt(obj, "subtype", 0, subName)) {
			if (!parseSaveSubType(subName, sub)) { err = "unknown subtype: " + subName; return false; }
		}
		p.setSubType(sub);
		p.updateRadius();
		double v;
		if (jsonNumberAt(obj, "temp", 0, v) && std::isfinite(v)) p.setTemp(v);
		if (jsonNumberAt(obj, "fuel", 0, v) && std::isfinite(v)) p.setFuel(v);
		if (jsonNumberAt(obj, "tidal_stretch", 0, v) && std::isfinite(v)) p.tidal_stretch = std::clamp(v, 0.0, RocheLimit::MAX_STRETCH);
		if (jsonNumberAt(obj, "tidal_angle", 0, v) && std::isfinite(v)) p.tidal_angle = v;
		if (jsonNumberAt(obj, "swelling", 0, v) && std::isfinite(v)) {
			p.swelling = std::clamp(v, 0.1, 10.0);
			p.updateDensity();
			p.updateRadius();
		}
		if (jsonNumberAt(obj, "age", 0, v) && std::isfinite(v)) p.age = v;
		p.piece = savedNumber(obj, "piece", 0.0) > 0.0;
		double ar, ag, ab;
		if (jsonNumberAt(obj, "atmo_r", 0, ar) && jsonNumberAt(obj, "atmo_g", 0, ag) && jsonNumberAt(obj, "atmo_b", 0, ab))
			p.atmoColor = sf::Color(
				static_cast<sf::Uint8>(std::clamp(ar, 0.0, 255.0)),
				static_cast<sf::Uint8>(std::clamp(ag, 0.0, 255.0)),
				static_cast<sf::Uint8>(std::clamp(ab, 0.0, 255.0)));
		if (jsonNumberAt(obj, "life_level", 0, v) && std::isfinite(v)) {
			const int lvl = std::clamp(static_cast<int>(v), 0, 7);
			const double natural = savedNumber(obj, "life_natural", lvl < INTELLIGENT_TRIBAL ? lvl : 0);
			p.life.setLifeLevel(static_cast<lType>(std::clamp(static_cast<int>(natural), 0, 3)));
			if (lvl >= INTELLIGENT_TRIBAL)
				p.life.setLifeLevel(static_cast<lType>(lvl));
			if (jsonNumberAt(obj, "life_biomass", 0, v) && std::isfinite(v)) p.life.setBiomass(v);
			std::string civName, civDesc;
			if (jsonStringAt(obj, "civ_name", 0, civName) && !civName.empty()) p.life.giveCivName(civName);
			if (jsonStringAt(obj, "civ_desc", 0, civDesc) && !civDesc.empty()) p.life.giveDesc(civDesc);
			double cr, cg, cb;
			if (jsonNumberAt(obj, "civ_r", 0, cr) && jsonNumberAt(obj, "civ_g", 0, cg) &&
				jsonNumberAt(obj, "civ_b", 0, cb) && std::isfinite(cr) && std::isfinite(cg) && std::isfinite(cb))
				p.life.giveCol(sf::Color(
					static_cast<sf::Uint8>(std::clamp(static_cast<int>(cr), 0, 255)),
					static_cast<sf::Uint8>(std::clamp(static_cast<int>(cg), 0, 255)),
					static_cast<sf::Uint8>(std::clamp(static_cast<int>(cb), 0, 255))));
		}
		std::string name;
		if (jsonStringAt(obj, "name", 0, name) && !name.empty()) p.setName(name);
		double idv;
		if (jsonNumberAt(obj, "id", 0, idv) && std::isfinite(idv)) {
			const int saved = static_cast<int>(idv);
			p.giveID(saved >= 0 && ids.insert(saved).second ? saved : -1);
			maxId = std::max(maxId, saved);
		}
		double civIdv;
		if (p.life.hasCivilization() && jsonNumberAt(obj, "civ_id", 0, civIdv) && std::isfinite(civIdv)) {
			p.life.giveId(static_cast<int>(civIdv));
			maxPeopleId = std::max(maxPeopleId, static_cast<int>(civIdv));
		}
		p.life.setTimers(savedNumber(obj, "life_settled", 0.0), static_cast<int>(savedNumber(obj, "life_timer", 0.0)));
		std::string savedClass;
		if (jsonStringAt(obj, "class", 0, savedClass)) // near a limit it depends on what it was
			p.worldClass = classFromName(savedClass).value_or(WorldClass::None);
		loaded.push_back(std::move(p));
		texts.push_back(obj);
	}

	// What the planets are like, now that the warmth of every place is known.
	for (size_t i = 0; i < loaded.size(); ++i) {
		Planet& p = loaded[i];
		const std::string& obj = texts[i];
		double v, heat = 0.0;
		for (size_t k = 0; k < loaded.size() && p.isWorld(); ++k)
			if (k != i && loaded[k].emitsHeat())
				heat += loaded[k].giveThermalEnergy(1) / std::max(p.getDist(loaded[k]), 1.0);
		p.setWarmth(savedNumber(obj, "warmth", heat * tempConstTwo / SBconst));
		if (jsonNumberAt(obj, "starlight", 0, v) && std::isfinite(v)) p.setStarlight(v);
		const int id = jsonNumberAt(obj, "id", 0, v) ? p.getId() : static_cast<int>(i);
		p.setPlanet(savedPlanet(obj, p, id, p.getLife().getStoredLevel(), p.getWarmth()));
		p.setSeaFloor(std::clamp(savedNumber(obj, "sea_floor", 0.0), 0.0, 1.0));
	}

	// Bodies without an id of their own get a new one, the same on every load.
	for (Planet& p : loaded)
		if (p.getId() < 0) p.giveID(++maxId);

	// Parse particles into a scratch container first; only committed below.
	std::unique_ptr<IParticleContainer> newParticles;
	const size_t particlesPos = jsonValueAt(json, "particles", 0);
	if (particlesPos != std::string::npos) {
		const size_t arrStart = json.find('[', particlesPos);
		const size_t arrEnd = arrStart == std::string::npos ? arrStart : json.find(']', arrStart);
		if (arrStart == std::string::npos || arrEnd == std::string::npos) {
			err = "malformed particles array"; return false;
		}
		newParticles = std::make_unique<DecimatedLegacyParticleContainer>();
		if (!newParticles->loadParticles(json.substr(arrStart, arrEnd - arrStart + 1), err)) return false;
	}

	// Commit only after every body parsed and validated.
	planets = std::move(loaded);
	pending_planets.clear();
	explosions.clear();
	starshine_fades.clear();
	torn_body_fades.clear();
	missiles.clear();
	if (newParticles) particles = std::move(newParticles);
	else particles->clear();
	life_events.clear();
	sim_events.clear();
	rare_worlds.clear();
	life_snapshots.clear();
	life_event_cooldown.clear();
	life_brought.clear();
	colony_ships.clear();
	colony_launch_cooldown.clear();
	ship.clearLanding(); // its body is gone, also when a new one has the same id
	ship.tug_active = false;
	ship.tug_target_id = -1;
	ship.grapple.flying = false;
	bound.setActiveState(false);
	endScenario();
	++sim_epoch;
	if (maxId + 1 > next_id) next_id = maxId + 1;
	next_people_id = std::max(next_people_id, maxPeopleId + 1);
	for (Planet& planet : planets)	// not before all of them are there; the kind of world also depends on it
	{
		if (planet.isWorld() && !planet.knowsStarlight())
		{
			findStarlight(planet);
			if (planet.state.light == 0.0) planet.state.light = planet.getStarlight();	// of an older file
		}
		if (planet.getLife().hasCivilization() && planet.getLife().getId() < 0) planet.life.giveId(next_people_id++);
		planet.updateDerived();
	}

	double v;
	if (jsonNumberAt(json, "curr_time", 0, v) && std::isfinite(v)) curr_time = v;
	iteration = 0;
	if (jsonNumberAt(json, "iteration", 0, v) && std::isfinite(v)) iteration = static_cast<int>(v);

	// Loading a savestate keeps the current transport settings:
	// paused state and timestep are not overwritten by the file.
	const bool wasPaused = config.paused;
	const float wasTimestep = std::min(config.timestep_slider_value, MAX_TIMESTEP);

	const size_t cfgPos = json.find("\"config\"");
	if (cfgPos != std::string::npos) {
		if (jsonNumberAt(json, "paused", cfgPos, v)) config.paused = v != 0.0;
		if (jsonNumberAt(json, "gravity_enabled", cfgPos, v)) config.gravity_enabled = v != 0.0;
		if (jsonNumberAt(json, "heat_enabled", cfgPos, v)) config.heat_enabled = v != 0.0;
		if (jsonNumberAt(json, "show_gui", cfgPos, v)) config.show_gui = v != 0.0;
		if (jsonNumberAt(json, "bloom_enabled", cfgPos, v)) config.bloom_enabled = v != 0.0;
		if (jsonNumberAt(json, "autobound", cfgPos, v)) config.autobound = v != 0.0;
		// Saves without a size were made with START_RADIUS; it only matters where Auto Bound is on.
		if (jsonNumberAt(json, "autobound_size", cfgPos, v) && std::isfinite(v)) config.autobound_size = autoboundSize(v);
		else if (config.autobound) config.autobound_size = static_cast<int>(START_RADIUS);
		if (jsonNumberAt(json, "layer_gravity", cfgPos, v)) config.layer_gravity = v != 0.0;
		if (jsonNumberAt(json, "layer_temperature", cfgPos, v)) config.layer_temperature = v != 0.0;
		// Legacy saves predate the vector layer: default it off when absent.
		if (jsonNumberAt(json, "layer_gravity_vectors", cfgPos, v)) config.layer_gravity_vectors = v != 0.0;
		else config.layer_gravity_vectors = false;
		// "layer_life" is preferred; fall back to the legacy "render_life_always" field.
		if (jsonNumberAt(json, "layer_life", cfgPos, v)) config.layer_life = v != 0.0;
		else if (jsonNumberAt(json, "render_life_always", cfgPos, v)) config.layer_life = v != 0.0;
		// Older saves lack "viz_density": keep the default/current value; clamp
		// loaded values to the supported slider range.
		if (jsonNumberAt(json, "viz_density", cfgPos, v) && std::isfinite(v))
			config.viz_density = std::clamp(static_cast<int>(std::lround(v)), VIZ_DENSITY_MIN, VIZ_DENSITY_MAX);
		// Trails default off in legacy saves that predate the layer.
		config.layer_trails = false;
		if (jsonNumberAt(json, "layer_trails", cfgPos, v)) config.layer_trails = v != 0.0;
		// Habitability layer defaults off in legacy saves too.
		config.layer_habitability = false;
		if (jsonNumberAt(json, "layer_habitability", cfgPos, v)) config.layer_habitability = v != 0.0;
		config.layer_orbit = false;
		if (jsonNumberAt(json, "layer_orbit", cfgPos, v)) config.layer_orbit = v != 0.0;
		config.layer_roche = true; // older versions always showed the rings
		if (jsonNumberAt(json, "layer_roche", cfgPos, v)) config.layer_roche = v != 0.0;
		config.layer_lagrange = false;
		if (jsonNumberAt(json, "layer_lagrange", cfgPos, v)) config.layer_lagrange = v != 0.0;
		if (jsonNumberAt(json, "timestep", cfgPos, v) && std::isfinite(v)) config.timestep_slider_value = static_cast<float>(v);
		if (jsonNumberAt(json, "fuel_burn_rate", cfgPos, v) && std::isfinite(v)) config.fuel_burn_rate = std::clamp(v, 0.0, FUEL_BURN_MAX);
		// Files without it are older: the normal pace.
		config.life_rate = jsonNumberAt(json, "life_rate", cfgPos, v) && std::isfinite(v) ? std::clamp(v, 0.0, LIFE_RATE_MAX) : 1.0;
		if (jsonNumberAt(json, "rng_seed", cfgPos, v) && std::isfinite(v)) {
			config.rng_seed = static_cast<uint32_t>(v);
			simrng::seed(static_cast<uint32_t>(v));
		}
		if (jsonNumberAt(json, "predictor_max_bodies", cfgPos, v) && std::isfinite(v)) config.predictor_max_bodies = std::clamp(static_cast<int>(std::lround(v)), 1, 100);
		if (jsonNumberAt(json, "predictor_mass_ratio", cfgPos, v) && std::isfinite(v)) config.predictor_mass_ratio = std::clamp(v, 0.0, 0.5);
		if (jsonNumberAt(json, "predictor_corridor", cfgPos, v) && std::isfinite(v)) config.predictor_corridor_factor = std::clamp(v, 0.0, 10.0);
		if (jsonNumberAt(json, "temperature_unit", cfgPos, v) && std::isfinite(v))
			config.temperature_unit = std::clamp(static_cast<int>(std::lround(v)), 0, 2);
		if (jsonNumberAt(json, "max_particles", cfgPos, v) && std::isfinite(v))
			config.max_particles = std::clamp(static_cast<int>(std::lround(v)), MAX_PARTICLES_MIN, MAX_PARTICLES_MAX);
		config.paused = wasPaused;
		config.timestep_slider_value = wasTimestep;
	}

	camera_director.stop();
	if (view) {
		const size_t camPos = json.find("\"camera\"");
		if (camPos != std::string::npos) {
			double cx, cy, w, h;
			if (jsonNumberAt(json, "cx", camPos, cx) && jsonNumberAt(json, "cy", camPos, cy) &&
				jsonNumberAt(json, "w", camPos, w) && jsonNumberAt(json, "h", camPos, h) &&
				std::isfinite(cx) && std::isfinite(cy) && w > 0 && h > 0) {
				view->setCenter(static_cast<float>(cx), static_cast<float>(cy));
				// The saved area always fits, without stretching it in a window of another shape.
				const float factor = std::max(static_cast<float>(w) / view->getSize().x, static_cast<float>(h) / view->getSize().y);
				view->zoom(factor);
				click_and_drag_handler.set_zoom(click_and_drag_handler.get_zoom() * factor);
			}
		}
	}
	syncConfigToWidgets();
	return true;
}

bool Space::saveStateToFile(const std::string& path, const sf::View* view) const
{
	return replaceFile(path, dumpState(view));
}

bool Space::loadStateFromFile(const std::string& path, sf::View* view, std::string& err)
{
	std::ifstream in(path);
	if (!in) { err = "cannot read " + path; return false; }
	const std::string json((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
	return loadState(json, view, err);
}

#include "space.h"

#include <algorithm>
#include <sstream>
#include <iomanip>
#include <random>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <unordered_map>
#include <unordered_set>
#include "particles/particle_container.h"
#include "user_functions.h"
#include "physics_utils.h"
#include "roche_limit.h"
#include "StringConstants.h"
#include "rng.h"
#include "diagnostics.h"
#include "input.h"
#include "console.h"
#include "diagnostics_ui.h"

Space::~Space() = default;

namespace {
// Standardize a bottom-right icon button: 25x25 hitbox and 32x32 source art
// scaled exactly to fill the button (TGUI adds a 1px border inset by default,
// which would shrink the glyph). Chrome stays transparent apart from hover.
void setupBottomRightIconButton(tgui::BitmapButton::Ptr& button, sf::Texture& texture,
	sf::RenderTexture& rt)
{
	rt.display();
	texture = rt.getTexture();

	tgui::Texture image;
	const sf::Image pixels = texture.copyToImage();
	image.loadFromPixelData(pixels.getSize(), pixels.getPixelsPtr());

	button->setSize(25, 25);
	button->setImage(image);
	button->getRenderer()->setBorders(0);
	button->getRenderer()->setBackgroundColor(sf::Color::Transparent);
	button->getRenderer()->setBorderColor(sf::Color::Transparent);
	button->getRenderer()->setBackgroundColorHover(sf::Color(255, 255, 255, 50));
	button->setImageScaling(1.0f);
}

StellarSubType rollNeutronStarSubType()
{
	std::uniform_real_distribution<double> dist(0.0, 1.0);
	double roll = dist(simrng::engine());
	if (roll < 0.20) return MAGNETAR;     // 20%
	if (roll < 0.55) return PULSAR;       // 35%
	return SUBTYPE_NONE;                  // 45%
}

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

std::filesystem::path optionsPath()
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

// Analytic mirror of the main-sequence star model in celestial_body.cpp, used to
// plan a stable system (including in the drag preview) without spawning probes.
struct GeneratedStarModel
{
	double radius;
	double temp;
	double minGoldi;
	double maxGoldi;
	double habitableOrbit;
	double thermalCoeff;
};

GeneratedStarModel generatedStarModel(double mass)
{
	mass = std::clamp(mass, GASGIANTLIMIT, STARLIMIT * 0.9);
	const double t = std::clamp((mass - GASGIANTLIMIT) / (STARLIMIT - GASGIANTLIMIT), 0.0, 1.0);
	const double temp = TEMP_STAR_LOW + t * t * (TEMP_STAR_HIGH - TEMP_STAR_LOW);
	const double density = 0.2 + (0.1 - 0.2) * t;
	const double radius = std::cbrt(mass) / density;
	const double thermalCoeff = tempConstTwo * radius * radius * temp;
	const double habitableBaseTemp = static_cast<double>(LIFE_PREFERRED_TEMP) /
		(1.0 + greenHouseEffectMult * static_cast<double>(LIFE_PREFERRED_ATMO));
	return {
		radius,
		temp,
		thermalCoeff / inner_goldi_temp,
		thermalCoeff / outer_goldi_temp,
		thermalCoeff / habitableBaseTemp,
		thermalCoeff
	};
}
}

Space::Space()
	: particles(std::make_unique<DecimatedLegacyParticleContainer>())
{
	loadOptions();
}

int Space::addPlanet(Planet&& p)
{
	giveId(p);
	const auto id = p.getId();
	
	p.setColor();

	pending_planets.push_back(std::move(p));
	return id;
}

void Space::flushPlanets()
{
	if (pending_planets.empty())
		return;

	for (auto& p : pending_planets)
		planets.push_back(std::move(p));

	pending_planets.clear();
}

void Space::addExplosion(sf::Vector2f p, double s, sf::Vector2f v, int l)
{
	explosions.push_back(Explosion(p, s, 0, v, l));
}

void Space::addStarshineFade(sf::Vector2f p, sf::Vector2f v, sf::Color col, double lr_lum, double sr_lum, int l)
{
	starshine_fades.push_back(StarshineFade(p, v, col, lr_lum, sr_lum, l));
}

void Space::addParticle(sf::Vector2f p,  sf::Vector2f v, double s, double lifespan, double initial_temp)
{
	particles->add_particle(p, v, s, curr_time+lifespan, initial_temp);
}

sf::Vector3f Space::centerOfMass(const std::vector<int> & object_ids)
{
	auto tMass = 0.0;
	auto xCont = 0.0;
	auto yCont = 0.0;
	for (const auto id : object_ids)
	{
		if (Planet* planet = findPlanetPtr(id))
		{
			tMass += planet->getMass();
			xCont += planet->getMass() * planet->getPosition().x;
			yCont += planet->getMass() * planet->getPosition().y;
		}
	}
	return sf::Vector3f(xCont / tMass, yCont / tMass, tMass);
}

sf::Vector2f Space::centerOfMassVelocity(const std::vector<int> & object_ids)
{
	auto tMass = 0.0;
	auto xCont = 0.0;
	auto yCont = 0.0;
	for (const auto id : object_ids)
	{
		if (Planet * planet = findPlanetPtr(id))
		{
			tMass += planet->getMass();
			xCont += planet->getMass()*planet->getVelocity().x;
			yCont += planet->getMass()*planet->getVelocity().y;
		}
	}
	return sf::Vector2f(xCont / tMass, yCont / tMass);
}

void Space::step(int n, float dt)
{
	const float saved = timestep;
	timestep = dt;
	const sf::Clock clock;
	for (int i = 0; i < n; ++i)
		update();
	if (n > 0)
		update_ms = clock.getElapsedTime().asMicroseconds() / 1000.0 / n;
	timestep = saved;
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

static std::string jsonEscape(const std::string& s)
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
	oss << ",\"layer_gravity\":" << (config.layer_gravity ? 1 : 0);
	oss << ",\"layer_temperature\":" << (config.layer_temperature ? 1 : 0);
	oss << ",\"layer_gravity_vectors\":" << (config.layer_gravity_vectors ? 1 : 0);
	oss << ",\"layer_life\":" << (config.layer_life ? 1 : 0);
	oss << ",\"layer_trails\":" << (config.layer_trails ? 1 : 0);
	oss << ",\"layer_habitability\":" << (config.layer_habitability ? 1 : 0);
	// Legacy mirror of layer_life so older builds still load life visuals correctly.
	oss << ",\"render_life_always\":" << (config.layer_life ? 1 : 0);
	oss << ",\"viz_density\":" << config.viz_density;
	oss << ",\"timestep\":" << jsonNum(config.timestep_slider_value);
	oss << ",\"fuel_burn_rate\":" << jsonNum(config.fuel_burn_rate);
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
	for (const auto& p : planets) {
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
			<< ",\"atmo_cur\":" << jsonNum(p.atmoCur)
			<< ",\"atmo_pot\":" << jsonNum(p.atmoPot)
			<< ",\"life_biomass\":" << jsonNum(p.getLife().getBmass())
			<< ",\"civ_id\":" << p.getLife().getId()
			<< ",\"civ_name\":\"" << jsonEscape(p.getLife().getCivName()) << "\""
			<< ",\"civ_desc\":\"" << jsonEscape(p.getLife().getDesc()) << "\""
			<< ",\"civ_r\":" << (int)p.getLife().getCol().r
			<< ",\"civ_g\":" << (int)p.getLife().getCol().g
			<< ",\"civ_b\":" << (int)p.getLife().getCol().b
			<< "}";
	}
	oss << "],\"particles\":" << particles->dumpParticles() << "}";
	return oss.str();
}

static bool jsonNumberAt(const std::string& s, const std::string& key, size_t start, double& out)
{
	const std::string pat = "\"" + key + "\"";
	size_t pos = s.find(pat, start);
	if (pos == std::string::npos) return false;
	pos = s.find(':', pos + pat.size());
	if (pos == std::string::npos) return false;
	++pos;
	while (pos < s.size() && (s[pos] == ' ' || s[pos] == '\t')) ++pos;
	try {
		size_t used = 0;
		out = std::stod(s.substr(pos), &used);
		return used > 0;
	} catch (...) { return false; }
}

static bool jsonStringAt(const std::string& s, const std::string& key, size_t start, std::string& out)
{
	const std::string pat = "\"" + key + "\"";
	size_t pos = s.find(pat, start);
	if (pos == std::string::npos) return false;
	pos = s.find(':', pos + pat.size());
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
	if (jsonNumberAt(json, "fuel_burn_rate", 0, v) && std::isfinite(v))
		config.fuel_burn_rate = std::clamp(v, 0.0, 25.0);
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
	const std::filesystem::path path = optionsPath();
	std::ofstream out(path, std::ios::trunc);
	if (!out)
	{
		diag::error("Options", "Could not save options", path.string());
		return;
	}
	out << "{\n";
	out << "  \"gravity_enabled\": " << (config.gravity_enabled ? 1 : 0) << ",\n";
	out << "  \"heat_enabled\": " << (config.heat_enabled ? 1 : 0) << ",\n";
	out << "  \"bloom_enabled\": " << (config.bloom_enabled ? 1 : 0) << ",\n";
	out << "  \"autobound\": " << (config.autobound ? 1 : 0) << ",\n";
	out << "  \"fuel_burn_rate\": " << jsonNum(config.fuel_burn_rate) << ",\n";
	out << "  \"temperature_unit\": " << config.temperature_unit << ",\n";
	out << "  \"layer_gravity\": " << (config.layer_gravity ? 1 : 0) << ",\n";
	out << "  \"layer_temperature\": " << (config.layer_temperature ? 1 : 0) << ",\n";
	out << "  \"layer_gravity_vectors\": " << (config.layer_gravity_vectors ? 1 : 0) << ",\n";
	out << "  \"layer_life\": " << (config.layer_life ? 1 : 0) << ",\n";
	out << "  \"layer_trails\": " << (config.layer_trails ? 1 : 0) << ",\n";
	out << "  \"layer_habitability\": " << (config.layer_habitability ? 1 : 0) << ",\n";
	out << "  \"viz_density\": " << config.viz_density << ",\n";
	out << "  \"predictor_max_bodies\": " << config.predictor_max_bodies << ",\n";
	out << "  \"predictor_mass_ratio\": " << jsonNum(config.predictor_mass_ratio) << ",\n";
	out << "  \"predictor_corridor_factor\": " << jsonNum(config.predictor_corridor_factor) << ",\n";
	out << "  \"max_particles\": " << config.max_particles << ",\n";
	out << "  \"show_console\": " << (config.show_console ? 1 : 0) << "\n";
	out << "}\n";
	out.flush();
	if (!out)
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

bool Space::loadState(const std::string& json, sf::View* view, std::string& err)
{
	const size_t bodiesPos = json.find("\"bodies\"");
	if (bodiesPos == std::string::npos) { err = "no bodies array"; return false; }

	const size_t bodiesEnd = json.find(']', bodiesPos);
	if (bodiesEnd == std::string::npos) { err = "malformed bodies array"; return false; }

	std::vector<Planet> loaded;
	int maxId = -1;
	size_t pos = bodiesPos;
	while (true) {
		size_t objStart = json.find('{', pos);
		if (objStart == std::string::npos || objStart > bodiesEnd) break;
		size_t objEnd = json.find('}', objStart);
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
		if (jsonNumberAt(obj, "age", 0, v) && std::isfinite(v)) p.age = v;
		if (jsonNumberAt(obj, "atmo_cur", 0, v) && std::isfinite(v)) p.atmoCur = std::max(0.0, v);
		if (jsonNumberAt(obj, "atmo_pot", 0, v) && std::isfinite(v)) p.atmoPot = std::max(0.0, v);
		if (jsonNumberAt(obj, "life_level", 0, v) && std::isfinite(v)) {
			const int lvl = std::clamp(static_cast<int>(v), 0, 7);
			p.setLifeLevel(static_cast<lType>(lvl));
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
			p.giveID(static_cast<int>(idv));
			maxId = std::max(maxId, static_cast<int>(idv));
		}
		// Restore civilization membership after giveID() (which resets the life id
		// to the planet id), so colonies keep their parent civilization link.
		double civIdv;
		if (jsonNumberAt(obj, "civ_id", 0, civIdv) && std::isfinite(civIdv))
			p.life.giveId(static_cast<int>(civIdv));
		p.setColor();
		loaded.push_back(std::move(p));
	}

	// Parse particles into a scratch container first; only committed below.
	std::unique_ptr<IParticleContainer> newParticles;
	const size_t particlesPos = json.find("\"particles\"");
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
	trail.clear();
	missiles.clear();
	if (newParticles) particles = std::move(newParticles);
	else particles->clear();
	life_events.clear();
	sim_events.clear();
	life_snapshots.clear();
	life_event_cooldown.clear();
	colony_ships.clear();
	colony_launch_cooldown.clear();
	bound.setActiveState(false);
	++sim_epoch;
	if (maxId + 1 > next_id) next_id = maxId + 1;

	double v;
	if (jsonNumberAt(json, "curr_time", 0, v) && std::isfinite(v)) curr_time = v;
	iteration = 0;
	if (jsonNumberAt(json, "iteration", 0, v) && std::isfinite(v)) iteration = static_cast<int>(v);

	// Loading a savestate keeps the current transport settings:
	// paused state and timestep are not overwritten by the file.
	const bool wasPaused = config.paused;
	float wasTimestep = timeStepSlider ? static_cast<float>(timeStepSlider->getValue()) : config.timestep_slider_value;
	if (wasTimestep <= 0.0f) wasTimestep = config.timestep_slider_value;

	const size_t cfgPos = json.find("\"config\"");
	if (cfgPos != std::string::npos) {
		if (jsonNumberAt(json, "paused", cfgPos, v)) config.paused = v != 0.0;
		if (jsonNumberAt(json, "gravity_enabled", cfgPos, v)) config.gravity_enabled = v != 0.0;
		if (jsonNumberAt(json, "heat_enabled", cfgPos, v)) config.heat_enabled = v != 0.0;
		if (jsonNumberAt(json, "show_gui", cfgPos, v)) config.show_gui = v != 0.0;
		if (jsonNumberAt(json, "bloom_enabled", cfgPos, v)) config.bloom_enabled = v != 0.0;
		if (jsonNumberAt(json, "autobound", cfgPos, v)) config.autobound = v != 0.0;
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
		if (jsonNumberAt(json, "timestep", cfgPos, v) && std::isfinite(v)) config.timestep_slider_value = static_cast<float>(v);
		if (jsonNumberAt(json, "fuel_burn_rate", cfgPos, v) && std::isfinite(v)) config.fuel_burn_rate = v;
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
				view->setSize(static_cast<float>(w), static_cast<float>(h));
			}
		}
	}
	syncConfigToWidgets();
	return true;
}

std::string Space::lifeEventsText() const
{
	std::string out;
	for (size_t i = 0; i < life_events.size() && i < 10; ++i) {
		if (!out.empty()) out += " | ";
		out += life_events[i].text;
	}
	return out.empty() ? "(none)" : out;
}

bool Space::saveStateToFile(const std::string& path, const sf::View* view) const
{
	std::ofstream out(path, std::ios::trunc);
	if (!out) return false;
	out << dumpState(view);
	return out.good();
}

bool Space::loadStateFromFile(const std::string& path, sf::View* view, std::string& err)
{
	std::ifstream in(path);
	if (!in) { err = "cannot read " + path; return false; }
	const std::string json((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
	return loadState(json, view, err);
}

int Space::get_iteration() const
{
	return iteration;
}

void Space::refreshOptionLabels()
{
	{
		std::stringstream ss;
		ss << std::fixed << std::setprecision(1) << config.fuel_burn_rate;
		fuelBurnLabel->setText("Fuel burn: " + ss.str() + "x");
	}
	{
		std::stringstream ss;
		ss << "Layer density: " << config.viz_density << "%";
		vizDensityLabel->setText(ss.str());
	}
	{
		std::stringstream ss;
		ss << "Predictor bodies: " << config.predictor_max_bodies;
		predBodiesLabel->setText(ss.str());
	}
	{
		std::stringstream ss;
		ss << "Predictor mass ratio: " << static_cast<int>(std::lround(config.predictor_mass_ratio * 100.0)) << "%";
		predMassRatioLabel->setText(ss.str());
	}
	{
		std::stringstream ss;
		ss << std::fixed << std::setprecision(1) << "Predictor corridor: " << config.predictor_corridor_factor << "x";
		predCorridorLabel->setText(ss.str());
	}
	maxParticlesLabel->setText("Max particles: " + std::to_string(config.max_particles));
}

void Space::syncConfigToWidgets()
{
	const bool prev_suppress = suppress_option_save;
	suppress_option_save = true;
	gravityCheckBox->setChecked(config.gravity_enabled);
	heatCheckBox->setChecked(config.heat_enabled);
	bloomCheckBox->setChecked(config.bloom_enabled);
	gravityLayerCheckBox->setChecked(config.layer_gravity);
	temperatureLayerCheckBox->setChecked(config.layer_temperature);
	gravityVectorsLayerCheckBox->setChecked(config.layer_gravity_vectors);
	lifeLayerCheckBox->setChecked(config.layer_life);
	vizDensitySlider->setValue(static_cast<float>(config.viz_density));
	trailsLayerCheckBox->setChecked(config.layer_trails);
	habitabilityLayerCheckBox->setChecked(config.layer_habitability);
	autoBound->setChecked(config.autobound);
	if (!config.autobound) bound.setActiveState(false);
	timeStepSlider->setValue(config.timestep_slider_value);
	fuelBurnSlider->setValue(static_cast<float>(config.fuel_burn_rate * 10.0));
	predBodiesSlider->setValue(static_cast<float>(config.predictor_max_bodies));
	predMassRatioSlider->setValue(static_cast<float>(config.predictor_mass_ratio * 100.0));
	predCorridorSlider->setValue(static_cast<float>(config.predictor_corridor_factor * 10.0));
	maxParticlesSlider->setValue(static_cast<float>(config.max_particles));
	temperatureUnitSelector->select(static_cast<size_t>(std::clamp(config.temperature_unit, 0, 2)));
	refreshOptionLabels();
	system_insight.set_open(config.system_insight);
	suppress_option_save = prev_suppress;
	// Apply the console preference immediately (covers startup, checkbox,
	// UDP SET show_console and loadState sync).
	console::apply(config.show_console);
}

sf::Vector2f Space::centerOfMassAll()
{
	double tMass = 0;
	double xCont = 0;
	double yCont = 0;

	for (const auto& planet : planets)
	{
		if (planet.getMass() != -1)
		{
			double pMass = planet.getMass();

			tMass += pMass;
			xCont += pMass * planet.getPosition().x;
			yCont += pMass * planet.getPosition().y;
		}
	}

	if (tMass == 0) return {0, 0};
	return sf::Vector2f(xCont / tMass, yCont / tMass);
}

bool isIgnoringOtherPlanet(const Planet & thisPlanet, const Planet & otherPlanet)
{
	return (otherPlanet.isMarkedForRemoval() ||
		thisPlanet.getId() == otherPlanet.getId() ||
		thisPlanet.isIgnoring(otherPlanet.getId()));
}

void Space::update()
{
	flushPlanets();
	curr_time += timestep;

	//SETUP & OTHER
	total_mass = 0;

	if (!planets.empty())
		iteration += 1;

	update_spaceship();

	updateColonyShips();

	particles->update(planets, bound, timestep, curr_time, config.gravity_enabled, config.heat_enabled);

	const size_t n_planets = planets.size();
	if (n_planets == 0) return;

	// Prepare Hot Data and Accelerations
	if (hot_planets.size() < n_planets) hot_planets.resize(n_planets);
	if (accelerations.size() < n_planets) accelerations.resize(n_planets);

	for (size_t i = 0; i < n_planets; ++i)
	{
		hot_planets[i].x = planets[i].getPosition().x;
		hot_planets[i].y = planets[i].getPosition().y;
		hot_planets[i].mass = planets[i].getMass();
		hot_planets[i].radius = planets[i].getRadius();
		hot_planets[i].radius_sq = hot_planets[i].radius * hot_planets[i].radius;
		hot_planets[i].g_mass = G * hot_planets[i].mass;
		hot_planets[i].id = planets[i].getId();
		hot_planets[i].type = planets[i].getType();
		hot_planets[i].thermalEnergyOutput = (config.heat_enabled && planets[i].emitsHeat()) ? planets[i].giveThermalEnergy(1) : 0.0;
		hot_planets[i].strongestAttractorMag = 0;
		hot_planets[i].strongestAttractorId = -1;
		hot_planets[i].accumulatedHeat = 0;
		
		accelerations[i] = planets[i].getAcceleration();
	}

	// --- PHASE 1: FIRST KICK + DRIFT ---
	const float half_dt = timestep * 0.5f;
	const float dt = timestep;

	#pragma omp parallel for if(n_planets > 50)
	for (int i = 0; i < static_cast<int>(n_planets); ++i)
	{
		if (planets[i].isMarkedForRemoval()) continue;

		if (config.gravity_enabled)
		{
			sf::Vector2f vel = planets[i].getVelocity();
			vel.x += accelerations[i].x * half_dt;
			vel.y += accelerations[i].y * half_dt;
			planets[i].setVelocity(vel);
		}
		
		sf::Vector2f pos = planets[i].getPosition();
		pos.x += planets[i].getVelocity().x * dt;
		pos.y += planets[i].getVelocity().y * dt;
		planets[i].setPosition(pos);

		hot_planets[i].x = pos.x;
		hot_planets[i].y = pos.y;
	}

	// --- PHASE 2: BIG UNIFIED PASS (Gravity, Heat, Collisions, Roche) ---
	std::vector<CollisionEvent> collision_events;
	std::vector<RocheEvent> roche_events;
	collision_events.reserve(16);
	roche_events.reserve(16);

	#pragma omp parallel if(n_planets > 50)
	{
		#pragma omp for schedule(static)
		for (int i = 0; i < static_cast<int>(n_planets); ++i)
		{
			if (planets[i].isMarkedForRemoval()) continue;

			double ax = 0.0;
			double ay = 0.0;
			double max_force = 0.0;
			int max_id = -1;
			double total_heat = 0.0;

			const float xi = hot_planets[i].x;
			const float yi = hot_planets[i].y;
			const double mi = hot_planets[i].mass;
			const double ri = hot_planets[i].radius;
			const double ri2 = hot_planets[i].radius_sq;
			const int id_i = hot_planets[i].id;
			const bool can_disintegrate_i = planets[i].canDisintegrate(curr_time);
			const bool has_ignores_i = !planets[i].ignore_ids.empty();

			for (size_t j = 0; j < n_planets; ++j)
			{
				if (i == static_cast<int>(j) || planets[j].isMarkedForRemoval()) continue;

				if (has_ignores_i) {
					if (planets[i].isIgnoring(hot_planets[j].id)) continue;
				}

				const double dx = static_cast<double>(hot_planets[j].x) - xi;
				const double dy = static_cast<double>(hot_planets[j].y) - yi;
				const double dist2 = std::max(dx*dx + dy*dy, 0.01);
				const double dist = std::sqrt(dist2);
				const double rad_dist = ri + hot_planets[j].radius;

				// Gravity
				if (config.gravity_enabled) {
					const double g_mj = hot_planets[j].g_mass;
					const double factor = g_mj / (dist2 * dist);
					ax += factor * dx;
					ay += factor * dy;

					const double force_mag = g_mj / dist2;
					if (force_mag > max_force) {
						max_force = force_mag;
						max_id = hot_planets[j].id;
					}
				}

				// Heat
				if (config.heat_enabled && hot_planets[j].thermalEnergyOutput > 0) {
					const auto heat = tempConstTwo * ri2 * hot_planets[j].thermalEnergyOutput / std::max(dist, 1.0);
					total_heat += heat;
				}

				// Roche Limit
				if (can_disintegrate_i &&
					RocheLimit::isBreached(dist, rad_dist, mi, hot_planets[j].mass,
						hot_planets[j].type == BLACKHOLE || hot_planets[j].type == NEUTRONSTAR || hot_planets[j].type == WHITEDWARF,
						planets[j].isMagnetar()))
				{
					#pragma omp critical(events)
					roche_events.push_back({i});
					break; 
				}

				// Collision
				if (dist < rad_dist)
				{
					// Compact remnants always absorb less dense objects
					auto compactness = [](BodyType t) {
						if (t == BLACKHOLE)    return 3;
						if (t == NEUTRONSTAR)  return 2;
						if (t == WHITEDWARF)   return 1;
						return 0;
					};
					const int ci = compactness(hot_planets[i].type);
					const int cj = compactness(hot_planets[j].type);

					if (ci < cj || (ci == cj && mi <= hot_planets[j].mass))
					{
						#pragma omp critical(events)
						collision_events.push_back({i, static_cast<int>(j)});
						break; // Planet i is absorbed
					}
				}
			}

			accelerations[i].x = static_cast<float>(ax);
			accelerations[i].y = static_cast<float>(ay);
			hot_planets[i].strongestAttractorMag = max_force;
			hot_planets[i].strongestAttractorId = max_id;
			hot_planets[i].accumulatedHeat = total_heat;
		}
	}

	// --- PHASE 3: SECOND KICK + SYNC ---
	#pragma omp parallel for if(n_planets > 50)
	for (int i = 0; i < static_cast<int>(n_planets); ++i)
	{
		if (planets[i].isMarkedForRemoval()) continue;
		
		if (config.gravity_enabled) {
			sf::Vector2f vel = planets[i].getVelocity();
			vel.x += accelerations[i].x * half_dt;
			vel.y += accelerations[i].y * half_dt;
			planets[i].setVelocity(vel);
		}
		
		planets[i].setAcceleration(accelerations[i]);
		planets[i].setStrongestAttractorStrength(hot_planets[i].strongestAttractorMag);
		planets[i].setStrongestAttractorIdRef(hot_planets[i].strongestAttractorId);
		
		if (config.heat_enabled) {
			planets[i].absorbHeat(hot_planets[i].accumulatedHeat * timestep, static_cast<int>(timestep));
		}

		if (planets[i].disintegrationGraceTimeOver(curr_time))
			planets[i].clearIgnores();
	}

	// --- PHASE 4: PROCESS EVENTS (Serial) ---
	// The threads above add events in whatever order they finish. Handling them in
	// body order keeps runs repeatable: each event draws random numbers for its debris.
	std::sort(roche_events.begin(), roche_events.end(),
		[](const RocheEvent& a, const RocheEvent& b) { return a.planet_idx < b.planet_idx; });
	std::sort(collision_events.begin(), collision_events.end(),
		[](const CollisionEvent& a, const CollisionEvent& b) { return a.planetA_idx < b.planetA_idx; });

	for (const auto& ev : roche_events) {
		if (ev.planet_idx < (int)planets.size() && !planets[ev.planet_idx].isMarkedForRemoval()) {
			disintegratePlanet(planets[ev.planet_idx]);
		}
	}

	// Resolve collision chains: if A->B and B->C, then A should be absorbed by C
	std::map<int, int> absorbed_by;
	for (const auto& ev : collision_events) {
		absorbed_by[ev.planetA_idx] = ev.planetB_idx;
	}

	// Break cycles: if A->B and B->A, keep the lower index as absorber
	for (auto it = absorbed_by.begin(); it != absorbed_by.end(); ) {
		int a = it->first;
		int b = it->second;
		if (absorbed_by.count(b) && absorbed_by[b] == a) {
			// Mutual absorption — break cycle by removing the higher index from the map
			if (a > b)
				it = absorbed_by.erase(it);
			else {
				absorbed_by.erase(b);
				++it;
			}
		} else {
			++it;
		}
	}

	auto find_ultimate_absorber = [&](int idx) -> int {
		int steps = 0;
		while (absorbed_by.count(idx) && steps++ < 100)
			idx = absorbed_by[idx];
		return idx;
	};

	// Group by ultimate absorber to process all at once
	std::map<int, std::vector<int>> absorption_groups;
	for (const auto& [absorbed_idx, _] : absorbed_by) {
		int ultimate = find_ultimate_absorber(absorbed_idx);
		absorption_groups[ultimate].push_back(absorbed_idx);
	}

	for (const auto& [absorber_idx, absorbed_list] : absorption_groups) {
		if (absorber_idx >= (int)planets.size() || planets[absorber_idx].isMarkedForRemoval())
			continue;

		for (int absorbed_idx : absorbed_list) {
			if (absorbed_idx >= (int)planets.size() || planets[absorbed_idx].isMarkedForRemoval())
				continue;

			Planet& pA = planets[absorbed_idx];
			Planet& pB = planets[absorber_idx];

			const auto collision_pos = pA.getPosition();
			const auto collision_vel = pA.getVelocity();
			const auto collision_radius = static_cast<float>(pA.getRadius());
			const auto collision_temp = pA.getTemp();

			recordEvent("COLLISION", pA, pB.getId());
			pA.becomeAbsorbedBy(pB);

			addExplosion(collision_pos,
						4 * collision_radius,
						sf::Vector2f(collision_vel.x * 0.5f, collision_vel.y * 0.5f),
						static_cast<int>(sqrt(pB.getMass())));

			// Particle generation (capped by the user's max_particles option)
			const size_t particle_cap = static_cast<size_t>(std::clamp(config.max_particles, MAX_PARTICLES_MIN, MAX_PARTICLES_MAX));
			const size_t particle_room = particles->size() < particle_cap ? particle_cap - particles->size() : 0;
			const size_t n_particles_to_add = static_cast<size_t>(20 * collision_radius * std::sqrt(collision_radius));
			const auto n_dust_particles = std::min(particle_room, n_particles_to_add);

			for (size_t k = 0; k < n_dust_particles; k++)
			{
				const auto scatter_pos = collision_pos + random_vector(collision_radius);
				sf::Vector2f rnd_vel = random_vector(30.0);
				rnd_vel *= static_cast<float>(CREATEDUSTSPEEDMULT);
				const auto scatter_vel = collision_vel + rnd_vel;
				const auto lifespan = uniform_random(DUST_LIFESPAN_MIN, DUST_LIFESPAN_MAX);

				double p_temp = collision_temp;
				if (uniform_random(0, 100) < 15) p_temp *= 2.5;

				addParticle(scatter_pos, scatter_vel, 2, lifespan, p_temp);
			}
		}
	}

	std::erase_if(planets, [](const Planet & planet) { return planet.isMarkedForRemoval(); });
	
	// Option slider/fuel/predictor config values are kept in sync by the
	// Options-menu widget callbacks (see initSetup) and persisted on change.

	for (auto & planet : planets)
		planet.update_planet_sim(timestep, config.heat_enabled, config.fuel_burn_rate);

	// Stellar fuel depletion — star dies, leaves remnant
	for (auto& planet : planets)
	{
		if (planet.isFuelDepleted())
		{
			const double mass = planet.getMass();
			const sf::Vector2f pos = planet.getPosition();
			const sf::Vector2f vel = planet.getVelocity();

			// Determine remnant fraction based on original mass
			double remnantFraction;
			BodyType remnantType;
			if (mass < WHITEDWARF_PROGENITOR_LIMIT)
			{
				remnantFraction = 0.6;
				remnantType = WHITEDWARF;
			}
			else if (mass < TOV_LIMIT)
			{
				remnantFraction = 0.2;
				remnantType = NEUTRONSTAR;
			}
			else
			{
				remnantFraction = 0.4;
				remnantType = BLACKHOLE;
			}

			// Explode only the ejected mass, spawn remnant
			Planet ejecta(planet);
			ejecta.setMass(mass * (1.0 - remnantFraction));
			ejecta.updateRadiAndType();

			CelestialBody remnant(mass * remnantFraction, pos.x, pos.y, vel.x, vel.y);
			remnant.planetType = remnantType;
			remnant.updateVisualProperties();
			remnant.updateRadius();
			if (remnantType == WHITEDWARF)
				remnant.setTemp(INITIAL_TEMP_WHITEDWARF);
			else if (remnantType == NEUTRONSTAR)
			{
				remnant.setTemp(INITIAL_TEMP_NEUTRONSTAR);
				remnant.setSubType(rollNeutronStarSubType());
			}

			recordEvent("STAR_DEATH", planet);
			explodePlanet(ejecta, &remnant);
			removePlanet(planet.getId());

			break; // planets vector modified, restart next frame
		}
	}

	checkChandrasekharLimit();

	//COLONIZATION — by colony ship (gravity-flown, may miss), not teleport.
	for (auto& planet : planets)
	{
		if (planet.getLife().willExp())
			launchColonyShip(planet);
	}
	// Global civs (level 5) also attempt launches on a cooldown; a successful
	// arrival upgrades the source to interplanetary (level 6) in updateColonyShips.
	for (auto& planet : planets)
	{
		if (planet.getLife().getTypeEnum() == INTELLIGENT_GLOBAL)
		{
			double& nextLaunch = colony_launch_cooldown[planet.getId()];
			if (curr_time >= nextLaunch)
				nextLaunch = curr_time + (launchColonyShip(planet)
					? global_civ_colony_success_cooldown : global_civ_colony_cooldown);
		}
	}

	// LIFE EVENT TICKER (poll level transitions)
	{
		const sf::Color cGreen(120, 255, 140), cCiv(120, 220, 255), cRed(255, 110, 110), cAmber(255, 200, 110);
		std::unordered_set<int> seen;
		seen.reserve(planets.size());
		for (auto& planet : planets)
		{
			const int pid = planet.getId();
			seen.insert(pid);
			const int cur = static_cast<int>(planet.getLife().getTypeEnum());
			auto snapIt = life_snapshots.find(pid);
			const int prev = snapIt == life_snapshots.end() ? 0 : snapIt->second.level;
			const std::string pname = planet.getName();
			const std::string civ = planet.getLife().getCivName();
			const int maxEver = snapIt == life_snapshots.end() ? 0 : snapIt->second.maxLevel;
			if (cur != prev)
			{
				auto emit = [&](const std::string& text, sf::Color col, bool force = false) {
					auto cd = life_event_cooldown.find(pid);
					if (!force && cd != life_event_cooldown.end() && curr_time - cd->second < 1000.0) return;
					life_event_cooldown[pid] = curr_time;
					life_events.insert(life_events.begin(), LifeEvent{ text, col, 0, pid });
					if (life_events.size() > 12) life_events.pop_back();
				};
				if (cur > prev)
				{
					// Only announce new all-time records: a planet recovering
					// after dying out shouldn't repeat "First life" etc.
					if (cur > maxEver) switch (cur) {
					case 1: emit("First life on " + pname, cGreen); break;
					case 2: emit("Multicellular life on " + pname, cGreen); break;
					case 3: emit("Complex ecosystems on " + pname, cGreen); break;
					case 4: emit("The " + civ + " emerge on " + pname, cCiv); break;
					case 5: emit(civ + " unifies " + pname, cCiv); break;
					case 6: emit(civ + " reaches the stars from " + pname, cCiv); break;
					case 7: emit("Colony of " + civ + " founded on " + pname, cCiv, true); break;
					default: break;
					}
				}
				else
				{
					if (cur == 0)
						emit(prev >= 4 ? "Extinction — " + civ + " falls silent on " + pname : "Life dies out on " + pname,
							prev >= 4 ? cRed : cAmber, prev >= 4);
					else if (prev >= 4 && cur < 4)
						emit(civ + " collapses on " + pname, cRed);
				}
			}
			life_snapshots[pid] = LifeSnapshot{ cur, std::max(maxEver, cur), pname, civ };
		}
		std::vector<int> vanished;
		for (const auto& kv : life_snapshots)
			if (!seen.count(kv.first)) vanished.push_back(kv.first);
		for (int pid : vanished)
		{
			const auto snap = life_snapshots[pid];
			if (snap.level >= 4)
			{
				auto cd = life_event_cooldown.find(pid);
				if (cd == life_event_cooldown.end() || curr_time - cd->second >= 1000.0)
				{
					life_event_cooldown[pid] = curr_time;
					life_events.insert(life_events.begin(),
						LifeEvent{ snap.civName + " lost with " + snap.planetName, cRed, 0, -1 });
					if (life_events.size() > 12) life_events.pop_back();
				}
			}
			life_snapshots.erase(pid);
			life_event_cooldown.erase(pid);
		}
	}
	
	//CHECKING IF ANYTHING IS OUTSIDE BOUNDS
	if (bound.isActive())
	{
		//PLANETS
		for (auto& planet : planets)
		{
			if (bound.isOutside(sf::Vector2f(planet.getPosition().x, planet.getPosition().y)))
				removePlanet(planet.getId());
		}
		
		//SHIP
		if (bound.isOutside(ship.getpos())) ship.destroy();
	}

	//PLACING BOUND AROUND MASS CENTRE IF AUTOBOUND IS ENABLED
	if (autoBound->isChecked() && iteration%BOUND_AUTO_UPDATE_RATE == 0)
	{
		bound.setPos(centerOfMassAll());
		bound.setActiveState(true);
		bound.setRad(START_RADIUS);
	}

	flushPlanets();
	total_mass = std::accumulate(planets.begin(), planets.end(), 0.0, [](auto v, const auto & p) {return v + p.getMass(); });

	// MISSILE LOGIC
	if (ship.isExist())
	{
		for (auto& planet : planets)
		{
			if (planet.getLife().getTypeEnum() >= 6)
			{
				if (uniform_random(0, MISSILE_LAUNCH_COOLDOWN) == 0)
				{
					double dist = std::hypot(planet.getx() - ship.getpos().x, planet.gety() - ship.getpos().y);
					if (dist < MISSILE_DETECTION_RANGE)
					{
						Missile m;
						double angle = atan2(ship.getpos().y - planet.gety(), ship.getpos().x - planet.getx());
						// Spawn at surface
						m.pos = sf::Vector2f(planet.getx() + cos(angle) * (planet.getRadius() + 2),
											 planet.gety() + sin(angle) * (planet.getRadius() + 2));

						m.current_speed = MISSILE_START_SPEED;
						m.vel = sf::Vector2f(static_cast<float>(cos(angle)) * static_cast<float>(m.current_speed), static_cast<float>(sin(angle)) * static_cast<float>(m.current_speed));
						m.life = MISSILE_LIFESPAN;
						m.owner_id = planet.getLife().getId();
						m.color = planet.getLife().getCol();
						missiles.push_back(m);
					}
				}
			}
		}
	}

	for (auto it = missiles.begin(); it != missiles.end(); )
	{
		bool destroyed = false;
		it->life -= static_cast<int>(timestep);
		if (it->life <= 0)
		{
			destroyed = true;
			addExplosion(it->pos, 10, it->vel, 15);
		}

		if (!destroyed)
		{
			// Accelerate
			it->current_speed += MISSILE_ACCELERATION * timestep;
			if (it->current_speed > MISSILE_MAX_SPEED) it->current_speed = MISSILE_MAX_SPEED;

			// Guidance
			if (ship.isExist())
			{
				double target_angle = atan2(ship.getpos().y - it->pos.y, ship.getpos().x - it->pos.x);
				double current_angle = atan2(it->vel.y, it->vel.x);
				double diff = target_angle - current_angle;
				while (diff > PI) diff -= 2 * PI;
				while (diff < -PI) diff += 2 * PI;

				double turn = std::clamp(diff, -MISSILE_TURN_SPEED * timestep, MISSILE_TURN_SPEED * timestep);
				double new_angle = current_angle + turn;
				it->vel = sf::Vector2f(static_cast<float>(cos(new_angle)) * static_cast<float>(it->current_speed), static_cast<float>(sin(new_angle)) * static_cast<float>(it->current_speed));
			}
			else
			{
				// Maintain velocity if ship is gone
				double current_angle = atan2(it->vel.y, it->vel.x);
				it->vel = sf::Vector2f(static_cast<float>(cos(current_angle)) * static_cast<float>(it->current_speed), static_cast<float>(sin(current_angle)) * static_cast<float>(it->current_speed));
			}

			it->pos += it->vel * static_cast<float>(timestep);

			// Collision with planets
			for (auto& planet : planets)
			{
				double dx = static_cast<double>(planet.getx()) - it->pos.x;
				double dy = static_cast<double>(planet.gety()) - it->pos.y;
				if (dx * dx + dy * dy < planet.getRadius() * planet.getRadius())
				{
					destroyed = true;
					addExplosion(it->pos, 15, planet.getVelocity(), 20);
					
					// Heat up the planet (arbitrary but significant energy)
					planet.increaseThermalEnergy(COLLISION_HEAT_MULTIPLIER * 0.1); 
					break;
				}
			}

			// Collision with ship
			if (!destroyed && ship.isExist())
			{
				double dx = static_cast<double>(ship.getpos().x) - it->pos.x;
				double dy = static_cast<double>(ship.getpos().y) - it->pos.y;
				if (dx * dx + dy * dy < 15 * 15) // Rough ship hitbox
				{
					destroyed = true;
					ship.missileHit(*this);
					addExplosion(it->pos, 10, ship.getvel(), 15);
				}
			}

			// Collision with projectiles
			if (!destroyed)
			{
				for (auto const& proj : ship.projectiles)
				{
					double dx = static_cast<double>(proj.pos.x) - it->pos.x;
					double dy = static_cast<double>(proj.pos.y) - it->pos.y;
					if (dx * dx + dy * dy < 10 * 10)
					{
						destroyed = true;
						addExplosion(it->pos, 8, { 0,0 }, 12);
						break;
					}
				}
			}
		}

		if (destroyed) it = missiles.erase(it);
		else ++it;
	}
}

void Space::hotkeys(sf::Event event, sf::View & view, const sf::RenderWindow& window)
{
	if (event.type == sf::Event::KeyReleased && event.key.code == sf::Keyboard::RControl)
	{
		ship.switchTool(*this);
		return;
	}

	if (input::isKeyDown(sf::Keyboard::LControl) || input::isKeyDown(sf::Keyboard::RControl))
	{
		return;
	}

	if (input::isKeyDown(sf::Keyboard::Comma) && timeStepSlider->getValue() > timeStepSlider->getMinimum())
		timeStepSlider->setValue(std::max(timeStepSlider->getValue() - 1, timeStepSlider->getMinimum()));

	if (input::isKeyDown(sf::Keyboard::Period) && timeStepSlider->getValue() < timeStepSlider->getMaximum())
		timeStepSlider->setValue(std::min(timeStepSlider->getValue() + 1, timeStepSlider->getMaximum()));

	setFunctionGUIFromHotkeys(functions);

	if (event.type == sf::Event::KeyReleased)
	{
		switch (event.key.code)
		{
		case sf::Keyboard::P:
			config.paused = !config.paused;
			break;
		case sf::Keyboard::Escape:
			if (quitDialog->isVisible()) {
				diag::flush();
				exit(0);
			}
			else
				quitDialog->setVisible(true);
			break;
		case sf::Keyboard::R:
			full_reset(view, window);
			break;
		case sf::Keyboard::F1:
			config.show_gui = !config.show_gui;
			break;
		case sf::Keyboard::F2:
			config.layer_gravity = !config.layer_gravity;
			syncConfigToWidgets();
			saveOptions();
			break;
		case sf::Keyboard::F3:
			config.layer_temperature = !config.layer_temperature;
			syncConfigToWidgets();
			saveOptions();
			break;
		case sf::Keyboard::F4:
			config.layer_life = !config.layer_life;
			syncConfigToWidgets();
			saveOptions();
			break;
		case sf::Keyboard::F6:
			config.layer_gravity_vectors = !config.layer_gravity_vectors;
			syncConfigToWidgets();
			saveOptions();
			break;
		case sf::Keyboard::F8:
			config.layer_trails = !config.layer_trails;
			syncConfigToWidgets();
			saveOptions();
			break;
		case sf::Keyboard::F9:
			config.system_insight = !config.system_insight;
			syncConfigToWidgets();
			break;
		case sf::Keyboard::F10:
			config.layer_habitability = !config.layer_habitability;
			syncConfigToWidgets();
			saveOptions();
			break;
		case sf::Keyboard::F5:
		{
			const std::string path = saveStatePath().string();
			const bool ok = saveStateToFile(path, &view);
			saveStateInfo->setText(ok ? "State saved" : "Save failed");
			if (ok)
				diag::info("Save", "State saved", path);
			else
				diag::error("Save", "Could not save state", path);
			break;
		}
		case sf::Keyboard::F7:
		{
			std::string err;
			const std::string path = saveStatePath().string();
			const bool ok = loadStateFromFile(path, &view, err);
			saveStateInfo->setText(ok ? "State loaded" : "Load failed");
			if (ok)
				diag::info("Load", "State loaded", path);
			else
				diag::error("Load", "Could not load state", err.empty() ? path : err);
			break;
		}
		}
	}
}

void Space::randomPlanets(int totmass,int antall, double radius, sf::Vector2f pos)
{
	double speedmultRandom = 0.00000070 * uniform_random(120*totmass, 150*totmass);
	double angle = 0;
	double delta_angle = 2*PI / antall;
	double centermass = uniform_random(totmass / 3 , totmass / 2);
	totmass -= centermass;

	Planet centerP(centermass, pos.x, pos.y);

	set_ambient_temperature(centerP);
	addPlanet(std::move(centerP));

	for (int i = 0; i < antall; i++, angle += delta_angle)
	{
		double mass = uniform_random(0.6*totmass /antall, 1.4*totmass /antall);

		radius = std::max(radius, 2 * centerP.getRadius());
		double radius2 = uniform_random(2*centerP.getRadius() , radius);
		double randomelement1 = uniform_random(-speedmultRandom*0.5, speedmultRandom*0.5);
		double randomelement2 = uniform_random(-speedmultRandom*0.5, speedmultRandom*0.5);

		double x = cos(angle) * radius2;
		double y = sin(angle) * radius2;
		double xv = (speedmultRandom*cos(angle + 1.507) + randomelement1);
		double yv = (speedmultRandom*sin(angle + 1.507) + randomelement2);

		auto new_planet = Planet(mass, pos.x + x, pos.y + y, xv, yv);
		set_ambient_temperature(new_planet);
		addPlanet(std::move(new_planet));
	}

}

Space::StableSystemPlan Space::planStableSystem(double starMassHint, int requestedPlanets, double systemRadius)
{
	StableSystemPlan plan;
	const int targetPlanets = std::clamp(requestedPlanets, 0, 6);

	double starMass = std::clamp(starMassHint, GASGIANTLIMIT, STARLIMIT * 0.9);
	GeneratedStarModel star = generatedStarModel(starMass);

	// Shrink the star until the habitable orbit fits comfortably inside the dragged circle.
	const double safeRadius = std::max(systemRadius, 1.0);
	for (int attempt = 0; attempt < 12 && star.habitableOrbit > safeRadius * 0.4; ++attempt)
	{
		const double nextMass = std::max(starMass * 0.7, GASGIANTLIMIT);
		if (nextMass == starMass)
			break;
		starMass = nextMass;
		star = generatedStarModel(starMass);
	}

	plan.starMass = starMass;
	plan.starRadius = star.radius;
	plan.habitableOrbit = star.habitableOrbit;
	plan.thermalCoeff = star.thermalCoeff;
	plan.habitableMassMax = std::clamp(0.035 * starMass, 22.0, 55.0);
	plan.otherMassMax = std::clamp(0.003 * starMass, 1.8, 8.0);
	if (targetPlanets <= 0)
		return plan;

	// Hill-radius based spacing: adjacent orbits stay at least ~4.2 mutual Hill radii
	// apart even for the heaviest planets allowed by their mass ranges.
	const double innerLimit = std::max(2.8 * star.radius, 1.0);
	const double outerLimit = std::max(safeRadius * 1.25, star.habitableOrbit * 1.05);
	constexpr double hillSpacing = 4.2;
	const double habPairCoeff = std::cbrt((plan.habitableMassMax + plan.otherMassMax) / (3.0 * starMass));
	const double otherPairCoeff = std::cbrt((2.0 * plan.otherMassMax) / (3.0 * starMass));
	const auto orbitRatio = [hillSpacing](double coeff)
	{
		const double c = std::min(hillSpacing * coeff * 0.5, 0.92);
		return (1.0 + c) / (1.0 - c);
	};
	const double firstStep = orbitRatio(habPairCoeff);
	const double nextStep = orbitRatio(otherPairCoeff);

	std::vector<double> innerOrbits;
	for (double orbit = star.habitableOrbit; ; )
	{
		orbit /= innerOrbits.empty() ? firstStep : nextStep;
		if (orbit < innerLimit)
			break;
		innerOrbits.push_back(orbit);
	}
	std::vector<double> outerOrbits;
	for (double orbit = star.habitableOrbit; ; )
	{
		orbit *= outerOrbits.empty() ? firstStep : nextStep;
		if (orbit > outerLimit)
			break;
		outerOrbits.push_back(orbit);
	}

	plan.orbits.push_back(star.habitableOrbit);
	size_t innerIndex = 0;
	size_t outerIndex = 0;
	bool takeInner = true;
	while (static_cast<int>(plan.orbits.size()) < targetPlanets &&
		(innerIndex < innerOrbits.size() || outerIndex < outerOrbits.size()))
	{
		if (takeInner && innerIndex < innerOrbits.size())
			plan.orbits.push_back(innerOrbits[innerIndex++]);
		else if (outerIndex < outerOrbits.size())
			plan.orbits.push_back(outerOrbits[outerIndex++]);
		else if (innerIndex < innerOrbits.size())
			plan.orbits.push_back(innerOrbits[innerIndex++]);
		takeInner = !takeInner;
	}

	std::sort(plan.orbits.begin(), plan.orbits.end());
	plan.planetCount = static_cast<int>(plan.orbits.size());
	plan.hasMoon = true;
	plan.hasAsteroidBelt = true;
	return plan;
}

void Space::generateStableSystem(double starMass, int numPlanets, double systemRadius, sf::Vector2f pos)
{
	const StableSystemPlan plan = planStableSystem(starMass, numPlanets, systemRadius);
	const double bestMass = plan.starMass;
	if (bestMass <= 0.0)
		return;

	struct GeneratedPlanet
	{
		double orbit;
		double mass;
		double angle;
		double ux;
		double uy;
		bool habitable;
	};

	// Draw every planet first so the star can recoil against their total momentum.
	std::vector<GeneratedPlanet> planets;
	planets.reserve(plan.planetCount);
	const double baseAngle = uniform_random(0.0, 2.0 * PI);
	const double angleStep = plan.planetCount > 0 ? 2.0 * PI / plan.planetCount : 0.0;
	const double otherMassMin = std::max(0.6, 0.4 * plan.otherMassMax);
	double momentumX = 0.0;
	double momentumY = 0.0;
	double totalMass = bestMass;

	for (int i = 0; i < plan.planetCount; ++i)
	{
		const double orbit = plan.orbits[i];
		const bool habitable = std::abs(orbit - plan.habitableOrbit) <= 1e-6 * std::max(1.0, plan.habitableOrbit);
		const double mass = habitable
			? uniform_random(16.0, plan.habitableMassMax)   // safely TERRESTRIAL
			: uniform_random(otherMassMin, plan.otherMassMax);
		const double angle = baseAngle + i * angleStep + uniform_random(-0.25, 0.25) * angleStep;
		const double speed = std::sqrt(G * (bestMass + mass) / orbit);
		const double ux = -speed * std::sin(angle);
		const double uy = speed * std::cos(angle);
		planets.push_back({ orbit, mass, angle, ux, uy, habitable });
		momentumX += mass * ux;
		momentumY += mass * uy;
		totalMass += mass;
	}

	const double starVx = -momentumX / totalMass;
	const double starVy = -momentumY / totalMass;

	Planet star(bestMass, pos.x, pos.y, starVx, starVy);
	const double starThermalOutput = star.emitsHeat() ? star.giveThermalEnergy(1) : 0.0;
	const double thermalPerUnit = starThermalOutput * tempConstTwo / SBconst;

	addPlanet(std::move(star));

	if (plan.planetCount <= 0)
		return;

	for (const auto& spec : planets)
	{
		const double x = pos.x + spec.orbit * std::cos(spec.angle);
		const double y = pos.y + spec.orbit * std::sin(spec.angle);
		const double vx = starVx + spec.ux;
		const double vy = starVy + spec.uy;
		const double equilibriumTemp = thermalPerUnit / std::max(spec.orbit, 1.0);

		Planet planet(spec.mass, x, y, vx, vy);
		const double parentRadius = planet.getRadius();
		if (spec.habitable)
		{
			// Tune atmosphere and temperature so the planet sits at the life optimum
			// (298 K with the 300-unit atmosphere's greenhouse warming).
			planet.setAtmospherePotensial(LIFE_PREFERRED_ATMO);
			planet.setAtmosphere(LIFE_PREFERRED_ATMO);
			planet.setTemp(LIFE_PREFERRED_TEMP);
		}
		else
		{
			planet.setTemp(equilibriumTemp + planet.fusionEnergy() / (planet.getRadius() * planet.getRadius() * SBconst));
		}
		addPlanet(std::move(planet));

		// Moons: guaranteed for the habitable world, occasional small moons elsewhere.
		bool spawnMoon = false;
		double moonMass = 0.0;
		if (spec.habitable)
		{
			spawnMoon = true;
			moonMass = uniform_random(0.25, 1.2);
		}
		else if (spec.mass >= 1.2 && uniform_random(0.0, 1.0) < 0.55)
		{
			spawnMoon = true;
			moonMass = uniform_random(0.03, std::min(0.8, 0.05 * spec.mass));
		}
		if (!spawnMoon)
			continue;

		const double parentHill = spec.orbit * std::cbrt(spec.mass / (3.0 * bestMass));
		const double moonRadius = std::cbrt(moonMass) / 0.5;
		double moonOrbit = parentHill * uniform_random(0.18, 0.28);
		const double minClearance = 2.8 * (parentRadius + moonRadius);
		if (moonOrbit < minClearance)
			moonOrbit = minClearance * 1.05;
		if (moonOrbit > 0.30 * parentHill)
			continue;

		const double moonAngle = uniform_random(0.0, 2.0 * PI);
		const double moonSpeed = std::sqrt(G * (spec.mass + moonMass) / moonOrbit);
		const double moonX = x + moonOrbit * std::cos(moonAngle);
		const double moonY = y + moonOrbit * std::sin(moonAngle);
		const double moonVx = vx - moonSpeed * std::sin(moonAngle);
		const double moonVy = vy + moonSpeed * std::cos(moonAngle);
		Planet moon(moonMass, moonX, moonY, moonVx, moonVy);
		moon.setTemp(equilibriumTemp);
		addPlanet(std::move(moon));
	}

	// Asteroid belt + dust: placed beyond the outermost planet, avoiding low-order
	// resonances when the outermost planet is massive relative to the star.
	const GeneratedPlanet& outermost = planets.back();
	const double outerHill = outermost.orbit * std::cbrt(outermost.mass / (3.0 * bestMass));
	double beltMin = outermost.orbit + 3.5 * outerHill;
	if (outermost.mass > 0.005 * bestMass)
		beltMin = std::max(beltMin, 2.12 * outermost.orbit);
	else
		beltMin = std::max(beltMin, 1.32 * outermost.orbit);
	const double beltMax = std::max(outermost.orbit * 1.45, beltMin * 1.32);
	const double beltCenter = std::sqrt(beltMin * beltMax);
	const double halfLogWidth = std::min(0.18, 0.42 * std::log(beltMax / beltMin));
	const double beltInner = beltCenter * std::exp(-halfLogWidth);
	const double beltOuter = beltCenter * std::exp(halfLogWidth);

	constexpr int asteroidCount = 24;
	for (int i = 0; i < asteroidCount; ++i)
	{
		const double orbit = uniform_random(beltInner, beltOuter);
		const double angle = uniform_random(0.0, 2.0 * PI);
		const double mass = uniform_random(0.005, 0.03);
		const double speed = std::sqrt(G * (bestMass + mass) / orbit) * uniform_random(0.998, 1.002);
		const double x = pos.x + orbit * std::cos(angle);
		const double y = pos.y + orbit * std::sin(angle);
		const double vx = starVx - speed * std::sin(angle);
		const double vy = starVy + speed * std::cos(angle);
		Planet asteroid(mass, x, y, vx, vy);
		asteroid.setTemp(thermalPerUnit / std::max(orbit, 1.0));
		addPlanet(std::move(asteroid));
	}

	const size_t particle_cap = static_cast<size_t>(std::clamp(config.max_particles, MAX_PARTICLES_MIN, MAX_PARTICLES_MAX));
	const size_t dustRoom = particles->size() < particle_cap
		? particle_cap - particles->size() : 0;
	const int dustCount = static_cast<int>(std::min<size_t>(120, dustRoom));
	for (int i = 0; i < dustCount; ++i)
	{
		const double orbit = uniform_random(beltInner, beltOuter);
		const double angle = uniform_random(0.0, 2.0 * PI);
		const double speed = std::sqrt(G * bestMass / orbit) * uniform_random(0.995, 1.005);
		const sf::Vector2f p(pos.x + orbit * std::cos(angle), pos.y + orbit * std::sin(angle));
		const sf::Vector2f v(starVx - speed * std::sin(angle), starVy + speed * std::cos(angle));
		const double lifespan = uniform_random(DUST_LIFESPAN_MIN, DUST_LIFESPAN_MAX) * 10.0;
		const double size = uniform_random(0.5, 1.0);
		const double temp = thermalPerUnit / std::max(orbit, 1.0) * uniform_random(0.8, 1.2);
		addParticle(p, v, size, lifespan, temp);
	}
}

bool Space::auto_bound_active() const
{
	return config.autobound;
}

void Space::set_ambient_temperature(Planet& planet)
{
	planet.setTemp((planet.fusionEnergy() / (planet.getRadius() * planet.getRadius() * SBconst))
		+ thermalEnergyAtPosition(sf::Vector2f(planet.getPosition().x, planet.getPosition().y)) * tempConstTwo / SBconst);
}

void Space::removePlanet(const int id)
{
	if (Planet *planet = findPlanetPtr(id))
		planet->markForRemoval();
}

void Space::removeTrail(int ind)
{
	if (ind >= static_cast<int>(trail.size()) || ind < 0) return;

	auto it = trail.begin() + ind;
	*it = std::move(trail.back());
	trail.pop_back();

}

void Space::removeExplosion(int ind)
{
	if (ind >= static_cast<int>(explosions.size()) || ind < 0) return;

	auto it = explosions.begin() + ind;
	*it = std::move(explosions.back());
	explosions.pop_back();
}

void Space::removeStarshineFade(int ind)
{
	if (ind >= static_cast<int>(starshine_fades.size()) || ind < 0) return;

	auto it = starshine_fades.begin() + ind;
	*it = std::move(starshine_fades.back());
	starshine_fades.pop_back();
}

void Space::removeSmoke(int ind)
{
	particles->clear();
}

void Space::full_reset(sf::View& view, const sf::RenderWindow& window)
{
	// Full scene cleanup: bodies, effects/particles, all civilization state
	// (colonies, ships, life events/ticker, defensive missiles), selection/trackers
	// and transient spaceship tool state.
	planets.clear();
	pending_planets.clear();
	explosions.clear();
	starshine_fades.clear();
	particles->clear();
	trail.clear();
	missiles.clear();
	life_events.clear();
	sim_events.clear();
	life_snapshots.clear();
	life_event_cooldown.clear();
	colony_ships.clear();
	colony_launch_cooldown.clear();
	hot_planets.clear();
	accelerations.clear();
	bound = Bound();
	total_mass = 0.0;
	hovered_event = -1;
	for (int i = 0; i < 3; ++i)
	{
		event_shown[i].clear();
		if (eventLabels[i])
		{
			eventLabels[i]->setText("");
			eventLabels[i]->setVisible(false);
		}
	}

	view.setCenter(0, 0);
	view.setSize(window.getSize().x, window.getSize().y);
	ship.destroy();
	// SpaceShip::destroy clears alive/landing state; also clear transient tool/
	// projectile/shield state so a fresh scene starts completely clean.
	ship.projectiles.clear();
	ship.tug_active = false;
	ship.tug_target_id = -1;
	ship.grapple.flying = false;
	ship.charge_level = 0.0;
	ship.is_charging = false;
	ship.shoot_cooldown = 0;
	ship.shield_active_timer = 0.0f;
	ship.shield_energy = SHIELD_MAX_ENERGY;
	ship.shield_recovery_pause_timer = 0;
	object_info.deactivate();
	object_tracker.deactivate();
	system_insight.clear_selection();
	iteration = 0;
	curr_time = 0.0;
	++sim_epoch;
	click_and_drag_handler.reset();
	camera_director.reset();
}

std::vector<int> Space::disintegratePlanet(Planet planet)
{
	const auto match = std::find_if(planets.begin(), planets.end(),
		[&planet](const auto& p) { return p.getId() == planet.getId(); });

	if (match == planets.end())
		return {};

	if (planet.isMainSequenceStar())
	{
		sf::Color col = planet.getStarCol();
		const auto long_range_luminosity = 30 * sqrt(planet.fusionEnergy());
		const auto short_range_luminosity = 1.5 * planet.getRadius();
		addStarshineFade(planet.getPosition(), planet.getVelocity(), col, long_range_luminosity, short_range_luminosity, STARSHINE_FADE_LIFETIME);
	}

	if (!RocheLimit::hasMinimumBreakupSize(match->getMass()))
		return {};

	const auto& particles_by_rad = [planet]()
	{
		// Non-linear relationship: fewer particles for small bodies
		// Base count scaled by radius^1.5 or similar
		double rad = planet.getRadius();
		return static_cast<size_t>(25 * rad * std::sqrt(rad));
	};

	const size_t particle_cap = static_cast<size_t>(std::clamp(config.max_particles, MAX_PARTICLES_MIN, MAX_PARTICLES_MAX));
	const size_t particle_room = particles->size() < particle_cap ? particle_cap - particles->size() : 0;
	const auto n_dust_particles = std::min(particle_room, particles_by_rad());
	for (size_t i = 0; i < n_dust_particles; i++)
	{
		const auto scatter_pos = sf::Vector2f(planet.getPosition().x, planet.getPosition().y) + random_vector(planet.getRadius());
		sf::Vector2f rnd_vel = random_vector(20.0);
		rnd_vel *= static_cast<float>(CREATEDUSTSPEEDMULT);
		const auto scatter_vel = sf::Vector2f(planet.getVelocity().x, planet.getVelocity().y) + rnd_vel;
		const auto lifespan = uniform_random(DUST_LIFESPAN_MIN, DUST_LIFESPAN_MAX);

		double p_temp = planet.getTemp();
		if (uniform_random(0, 100) < 15) p_temp *= 2.5; // 15% of particles are much hotter/glowing

		addParticle(scatter_pos, scatter_vel, 2, lifespan, p_temp);
	}

	recordEvent("BREAKUP", planet);
	const auto n_planets{ std::floor(planet.getMass() / RocheLimit::MINIMUM_BREAKUP_SIZE) };
	const auto mass_per_planet = planet.getMass() / n_planets;

	std::vector<int> generated_ids;
	for (int n = 0; n < n_planets; n++)
	{
		Planet p(mass_per_planet, planet.getPosition().x, planet.getPosition().y, 
			planet.getVelocity().x, planet.getVelocity().y);

		const float offset_dist = uniform_random(0.0, planet.getRadius() - p.getRadius());
		const float angle_offset = uniform_random(0.0, 2.0 * PI);

		p.setPosition({ p.getPosition().x + cos(angle_offset) * offset_dist, 
						p.getPosition().y + sin(angle_offset) * offset_dist });
		p.setTemp(uniform_random(3500.,6000.));

		generated_ids.push_back(addPlanet(std::move(p)));
	}

	for (const auto & id : generated_ids)
	{
		if (Planet* p = findPlanetPtr(id))
		{
			for (const auto & id2 : generated_ids)
				p->registerIgnoredId(id2);
			p->setDisintegrationGraceTime(uniform_random(MIN_DT_DISINTEGRATE_GRACE_PERIOD, MAX_DT_DISINTEGRATE_GRACE_PERIOD), curr_time);
		}
	}

	removePlanet(planet.getId());

	return generated_ids;
}

void Space::checkChandrasekharLimit()
{
	for (auto& planet : planets)
	{
		if (planet.planetType != WHITEDWARF || planet.getMass() <= CHANDRASEKHAR_LIMIT)
			continue;

		const double mass = planet.getMass();
		const sf::Vector2f pos = planet.getPosition();
		const sf::Vector2f vel = planet.getVelocity();

		recordEvent("WHITE_DWARF_COLLAPSE", planet);
		if (uniform_random(0, 100) < 90)
		{
			// Type Ia supernova — complete detonation, no remnant
			Planet ejecta(planet);
			ejecta.updateRadiAndType();
			explodePlanet(ejecta);
			removePlanet(planet.getId());
		}
		else
		{
			// Accretion-induced collapse — becomes neutron star
			Planet ejecta(planet);
			ejecta.setMass(mass * 0.8);
			ejecta.updateRadiAndType();

			CelestialBody remnant(mass * 0.2, pos.x, pos.y, vel.x, vel.y);
			remnant.planetType = NEUTRONSTAR;
			remnant.setSubType(rollNeutronStarSubType());
			remnant.setTemp(INITIAL_TEMP_NEUTRONSTAR);
			remnant.updateVisualProperties();
			remnant.updateRadius();

			explodePlanet(ejecta, &remnant);
			removePlanet(planet.getId());
		}

		break; // planets vector modified, restart next frame
	}
}

std::vector<int> Space::explodePlanet(Planet planet, CelestialBody* remnant)
{
	const float original_mass = planet.getMass();

	const sf::Vector2f original_position = { static_cast<float>(planet.getPosition().x),
										static_cast<float>(planet.getPosition().y) };

	const sf::Vector2f original_velocity = { static_cast<float>(planet.getVelocity().x),
										static_cast<float>(planet.getVelocity().y) };

	const auto lifetime = 2.5 * planet.getRadius();
	const auto size = 15.0 * planet.getRadius();

	addExplosion(original_position, size, original_velocity, lifetime);

	if (planet.isMainSequenceStar())
	{
		sf::Color col = planet.getStarCol();
		const auto long_range_luminosity = 30 * sqrt(planet.fusionEnergy());
		const auto short_range_luminosity = 1.5 * planet.getRadius();
		addStarshineFade(planet.getPosition(), planet.getVelocity(), col, long_range_luminosity, short_range_luminosity, STARSHINE_FADE_LIFETIME);
	}

	//Fast fragments
	const size_t particle_cap = static_cast<size_t>(std::clamp(config.max_particles, MAX_PARTICLES_MIN, MAX_PARTICLES_MAX));
	auto particleRoom = [&]() -> int {
		return static_cast<int>(particles->size() < particle_cap ? particle_cap - particles->size() : 0);
	};
	int particle_budget = particleRoom();
	int particle_count = std::min(static_cast<int>(planet.getRadius() * 10.0), particle_budget / 2);
	for (int i = 0; i < particle_count; i++)
	{
		const auto scatter_pos = original_position + random_vector(planet.getRadius());
		const auto scatter_vel = original_velocity + random_vector(1.5);
		const auto lifespan = uniform_random(DUST_LIFESPAN_MIN, DUST_LIFESPAN_MAX);

		// Hot particles
		double p_temp = std::max(planet.getTemp() * 3.0, 20000.0);

		addParticle(scatter_pos, scatter_vel, 2, lifespan, p_temp);
	}

	//Slow fragments
	particle_budget = particleRoom();
	particle_count = std::min(static_cast<int>(planet.getRadius() * 10.0), particle_budget);
	for (int i = 0; i < particle_count; i++)
	{
		const auto scatter_pos = original_position + random_vector(planet.getRadius());
		const auto scatter_vel = original_velocity + random_vector(0.15);
		const auto lifespan = uniform_random(DUST_LIFESPAN_MIN, DUST_LIFESPAN_MAX);

		// Hot particles
		double p_temp = std::max(planet.getTemp() * 3.0, 20000.0);

		addParticle(scatter_pos, scatter_vel, 2, lifespan, p_temp);
	}

	const auto fragment_ids = disintegratePlanet(planet);
	for (auto id : fragment_ids)
	{
		if (auto fragment = findPlanetPtr(id))
		{
			const sf::Vector2f fragment_pos = { static_cast<float>(fragment->getPosition().x),
													static_cast<float>(fragment->getPosition().y) };

			const sf::Vector2f to_fragment = (fragment_pos - original_position);

			const sf::Vector2f escape_speed = EXPLODE_PLANET_SPEEDMULT_OTHER * static_cast<float>(pow(original_mass, 0.3)) * to_fragment / std::max(std::hypot(to_fragment.x, to_fragment.y), 0.1f) *	
												static_cast<float>(uniform_random(0.85, 1.15));

			fragment->setVelocity(fragment->getVelocity() + escape_speed);
		}
	}

	if (remnant)
	{
		int remnantId = addPlanet(std::move(*remnant));
		if (auto* r = findPlanetPtr(remnantId))
		{
			for (int fid : fragment_ids)
			{
				r->registerIgnoredId(fid);
				if (auto* f = findPlanetPtr(fid))
					f->registerIgnoredId(remnantId);
			}
			r->setDisintegrationGraceTime(500, curr_time);
		}
	}

	return fragment_ids;
}

void Space::giveId(Planet &p)
{
	p.giveID(next_id);
	next_id += 1;
}

Planet Space::findPlanet(int id)
{
	for (auto& planet : planets)
	{
		if (planet.getId() == id)
			return planet;
	}
	for (auto& planet : pending_planets)
	{
		if (planet.getId() == id)
			return planet;
	}
	return Planet(-1);
}

Planet* Space::findPlanetPtr(int id)
{
	for (auto & planet : planets)
	{
		if (planet.getId() == id)
			return &planet;
	}
	for (auto& planet : pending_planets)
	{
		if (planet.getId() == id)
			return &planet;
	}
	return nullptr;
}

int Space::findBestPlanetByRef(const Planet& query_planet)
{
	return findBestPlanetByPosition(query_planet.getPosition(), query_planet.getId());
}

int Space::findBestPlanetByPosition(sf::Vector2f queryPos, int queryId)
{
	// Colony target: the CLOSEST colonizable world (rocky or terrestrial,
	// life below civilization level) that no ship is already heading to.
	// Technological colonies can settle any solid world, even ones that
	// cannot naturally support life.
	int ind = -1;
	double nearest = std::numeric_limits<double>::max();

	for (size_t i = 0; i < planets.size(); i++)
	{
		const BodyType type = planets[i].getType();
		if (type == ROCKY || type == TERRESTRIAL)
		{
			const int nr = planets[i].getLife().getTypeEnum();
			if (nr >= 4) continue;
			if (planets[i].getId() == queryId) continue;
			bool alreadyTargeted = false;
			for (const auto& ship : colony_ships)
				if (ship.targetId == planets[i].getId()) { alreadyTargeted = true; break; }
			if (alreadyTargeted) continue;
			const double dx = (double)planets[i].getPosition().x - queryPos.x;
			const double dy = (double)planets[i].getPosition().y - queryPos.y;
			const double dist2 = dx * dx + dy * dy;
			if (dist2 < nearest)
			{
				nearest = dist2;
				ind = i;
			}
		}
	}

	return ind;
}

void Space::addTrail(sf::Vector2f p, int l)
{
	trail.push_back(Trail(p, l));
}

namespace {

// ---- Colony-ship orbital transfer planner -------------------------------
// Ships fly a real gravity trajectory around the dominant primary (usually the
// star, or a shared parent planet for moons).  A 2D Lambert transfer is chosen
// at launch / after leaving the source gravity well, and a gentle receding-
// horizon correction keeps the unpowered conic on target.  This replaces the
// old straight-line lead pursuit, whose heliocentric velocity was unrelated
// to the energy actually needed to reach the target orbit.

constexpr double colonyShipTimeout = 80000.0;
constexpr double colonyGuidanceInterval = 200.0;
constexpr double colonyMaxSteerAccel = 0.00025;
constexpr double colonyTimeCostWeight = 3.0e-6;
constexpr double colonyMinExcessFactor = 0.10; // min v_inf = 0.1 * vEsc
constexpr int colonyPredictMaxSteps = 20000;
constexpr int colonyPredictMaxBodies = 10;
constexpr int colonyScanSamples = 200;

struct ColonyPredictBody
{
	int id;
	double x, y, vx, vy, mass;
};

struct ColonyPredictSample
{
	double t;
	double rx, ry; // target relative to central body
};

struct ColonyTargetTrack
{
	bool valid{false};
	int targetId{-1};
	int centralId{-1};
	double dt{0.0};
	double maxT{0.0};
	std::vector<ColonyPredictSample> samples;
	double centralX{0.0}, centralY{0.0}, centralVx{0.0}, centralVy{0.0};
	double mu{0.0};
	bool ccw{true};
};

struct ColonyLambertResult
{
	bool valid{false};
	double v1x{0.0}, v1y{0.0};
};

struct ColonyPlan
{
	bool valid{false};
	int centralId{-1};
	double tof{0.0};
	double cost{std::numeric_limits<double>::max()};
	sf::Vector2f desiredInertial{0.f, 0.f};
};

int colonyFindPlanetIdx(const std::vector<Planet>& planets, int id)
{
	for (size_t i = 0; i < planets.size(); ++i)
		if (planets[i].getId() == id) return static_cast<int>(i);
	return -1;
}

int colonyDominantAttractor(const std::vector<Planet>& planets, sf::Vector2f pos, int excludeId)
{
	int best = -1;
	double bestAccel = -1.0;
	for (size_t i = 0; i < planets.size(); ++i)
	{
		const Planet& p = planets[i];
		if (p.isMarkedForRemoval() || p.getId() == excludeId || !(p.getMass() > 0.0)) continue;
		const double dx = static_cast<double>(p.getPosition().x) - pos.x;
		const double dy = static_cast<double>(p.getPosition().y) - pos.y;
		const double d2 = std::max(dx * dx + dy * dy, 1e-6);
		const double acc = G * p.getMass() / d2;
		if (acc > bestAccel)
		{
			bestAccel = acc;
			best = static_cast<int>(i);
		}
	}
	return best;
}

void colonyBuildParentChain(const std::vector<Planet>& planets, int startId,
	std::vector<int>& chain, int maxDepth = 8)
{
	chain.clear();
	int cur = startId;
	for (int d = 0; d < maxDepth && cur >= 0; ++d)
	{
		if (std::find(chain.begin(), chain.end(), cur) != chain.end()) break;
		chain.push_back(cur);
		const int idx = colonyFindPlanetIdx(planets, cur);
		if (idx < 0) break;
		const int pidx = colonyDominantAttractor(planets, planets[idx].getPosition(), cur);
		if (pidx < 0) break;
		// A body is only a "parent" if it is actually more massive than the
		// child.  Otherwise the most massive star would get the nearest planet
		// as its parent, creating bogus hierarchy cycles/ties.
		if (planets[pidx].getMass() <= planets[idx].getMass() * 1.05) break;
		cur = planets[pidx].getId();
	}
}

// Lowest common ancestor of the source and target in the gravitational
// hierarchy: a shared parent planet for sibling moons, the star for planets.
int colonyFindCommonCentral(const std::vector<Planet>& planets, int sourceId, int targetId)
{
	std::vector<int> a, b;
	colonyBuildParentChain(planets, sourceId, a);
	colonyBuildParentChain(planets, targetId, b);
	int best = -1;
	int bestScore = std::numeric_limits<int>::max();
	for (size_t i = 0; i < a.size(); ++i)
		for (size_t j = 0; j < b.size(); ++j)
			if (a[i] == b[j])
			{
				const int score = static_cast<int>(i + j);
				if (score < bestScore)
				{
					bestScore = score;
					best = a[i];
				}
			}
	return best;
}

std::vector<int> colonyCollectPredictorIds(const std::vector<Planet>& planets,
	int targetId, int centralId)
{
	std::vector<int> ids;
	auto add = [&](int id) {
		if (id < 0) return;
		const int idx = colonyFindPlanetIdx(planets, id);
		if (idx < 0) return;
		if (planets[idx].isMarkedForRemoval() || !(planets[idx].getMass() > 0.0)) return;
		if (std::find(ids.begin(), ids.end(), id) == ids.end()) ids.push_back(id);
	};
	add(targetId);
	add(centralId);
	std::vector<int> chain;
	colonyBuildParentChain(planets, targetId, chain, 6);
	for (int id : chain) add(id);
	colonyBuildParentChain(planets, centralId, chain, 4);
	for (int id : chain) add(id);

	std::vector<int> order;
	for (size_t i = 0; i < planets.size(); ++i)
	{
		if (planets[i].isMarkedForRemoval() || !(planets[i].getMass() > 0.0)) continue;
		order.push_back(static_cast<int>(i));
	}
	std::sort(order.begin(), order.end(), [&](int ia, int ib) {
		if (planets[ia].getMass() != planets[ib].getMass())
			return planets[ia].getMass() > planets[ib].getMass();
		return planets[ia].getId() < planets[ib].getId();
	});
	for (int idx : order)
	{
		if (static_cast<int>(ids.size()) >= colonyPredictMaxBodies) break;
		add(planets[idx].getId());
	}
	return ids;
}

// Predicts the target's motion relative to the primary for the next maxT time
// units using a small mutual-gravity N-body subset (target, its parent chain,
// central and the heaviest perturbers).  This keeps moon phase and binary
// motion accurate instead of assuming a simple fixed Kepler orbit.
bool colonyBuildTargetTrack(const std::vector<Planet>& planets,
	int targetId, int centralId, double maxT, double timestep,
	ColonyTargetTrack& track)
{
	track = ColonyTargetTrack();
	if (!(maxT > 0.0)) return false;
	const int tIdx = colonyFindPlanetIdx(planets, targetId);
	const int cIdx = colonyFindPlanetIdx(planets, centralId);
	if (tIdx < 0 || cIdx < 0) return false;
	const Planet& target = planets[tIdx];
	const Planet& central = planets[cIdx];
	if (target.isMarkedForRemoval() || central.isMarkedForRemoval()) return false;
	if (!(central.getMass() > 0.0)) return false;

	track.targetId = targetId;
	track.centralId = centralId;
	track.centralX = central.getPosition().x;
	track.centralY = central.getPosition().y;
	track.centralVx = central.getVelocity().x;
	track.centralVy = central.getVelocity().y;
	track.mu = G * central.getMass();

	const double rtx = static_cast<double>(target.getPosition().x) - track.centralX;
	const double rty = static_cast<double>(target.getPosition().y) - track.centralY;
	const double vtx = static_cast<double>(target.getVelocity().x) - track.centralVx;
	const double vty = static_cast<double>(target.getVelocity().y) - track.centralVy;
	const double h = rtx * vty - rty * vtx;
	track.ccw = (std::abs(h) > 1e-12) ? (h >= 0.0) : true;

	const std::vector<int> ids = colonyCollectPredictorIds(planets, targetId, centralId);
	if (ids.size() < 2) return false;
	std::vector<ColonyPredictBody> bodies;
	bodies.reserve(ids.size());
	int tLocal = -1, cLocal = -1;
	for (size_t k = 0; k < ids.size(); ++k)
	{
		const int idx = colonyFindPlanetIdx(planets, ids[k]);
		if (idx < 0) continue;
		const Planet& p = planets[idx];
		bodies.push_back({ p.getId(),
			p.getPosition().x, p.getPosition().y,
			p.getVelocity().x, p.getVelocity().y,
			p.getMass() });
		const int local = static_cast<int>(bodies.size()) - 1;
		if (p.getId() == targetId) tLocal = local;
		if (p.getId() == centralId) cLocal = local;
	}
	if (tLocal < 0 || cLocal < 0) return false;

	const double baseDt = std::max(1e-3, static_cast<double>(timestep));
	const double dt = std::max(baseDt, maxT / static_cast<double>(colonyPredictMaxSteps));
	const int steps = std::max(1, static_cast<int>(std::ceil(maxT / dt)));
	track.dt = dt;
	track.maxT = steps * dt;

	std::vector<double> ax(bodies.size(), 0.0), ay(bodies.size(), 0.0);
	auto computeAccels = [&]() {
		std::fill(ax.begin(), ax.end(), 0.0);
		std::fill(ay.begin(), ay.end(), 0.0);
		for (size_t i = 0; i < bodies.size(); ++i)
		{
			for (size_t j = 0; j < bodies.size(); ++j)
			{
				if (i == j) continue;
				const double dx = bodies[j].x - bodies[i].x;
				const double dy = bodies[j].y - bodies[i].y;
				const double d2 = std::max(dx * dx + dy * dy, 1e-6);
				const double invD3 = 1.0 / (d2 * std::sqrt(d2));
				const double f = G * bodies[j].mass * invD3;
				ax[i] += f * dx;
				ay[i] += f * dy;
			}
		}
	};
	computeAccels();
	track.samples.reserve(static_cast<size_t>(steps) + 1);
	track.samples.push_back({ 0.0, bodies[tLocal].x - bodies[cLocal].x,
		bodies[tLocal].y - bodies[cLocal].y });
	const double halfDt = 0.5 * dt;
	for (int step = 0; step < steps; ++step)
	{
		for (size_t i = 0; i < bodies.size(); ++i)
		{
			bodies[i].vx += ax[i] * halfDt;
			bodies[i].vy += ay[i] * halfDt;
			bodies[i].x += bodies[i].vx * dt;
			bodies[i].y += bodies[i].vy * dt;
		}
		computeAccels();
		for (size_t i = 0; i < bodies.size(); ++i)
		{
			bodies[i].vx += ax[i] * halfDt;
			bodies[i].vy += ay[i] * halfDt;
		}
		const double rx = bodies[tLocal].x - bodies[cLocal].x;
		const double ry = bodies[tLocal].y - bodies[cLocal].y;
		if (!std::isfinite(rx) || !std::isfinite(ry)) return false;
		track.samples.push_back({ (step + 1) * dt, rx, ry });
	}
	track.valid = true;
	return true;
}

bool colonyTrackAt(const ColonyTargetTrack& track, double T, double& rx, double& ry)
{
	if (!track.valid || track.samples.empty() || T < 0.0) return false;
	const double u = T / track.dt;
	int i = static_cast<int>(std::floor(u));
	double frac = u - i;
	if (i < 0) { i = 0; frac = 0.0; }
	if (i >= static_cast<int>(track.samples.size()) - 1)
	{
		i = static_cast<int>(track.samples.size()) - 1;
		frac = 0.0;
	}
	const ColonyPredictSample& a = track.samples[i];
	if (frac <= 0.0 || i + 1 >= static_cast<int>(track.samples.size()))
	{
		rx = a.rx;
		ry = a.ry;
	}
	else
	{
		const ColonyPredictSample& b = track.samples[i + 1];
		rx = a.rx + (b.rx - a.rx) * frac;
		ry = a.ry + (b.ry - a.ry) * frac;
	}
	return std::isfinite(rx) && std::isfinite(ry);
}

double colonyStumpffC(double z)
{
	if (z > 1e-8)
	{
		const double s = std::sqrt(z);
		return (1.0 - std::cos(s)) / z;
	}
	if (z < -1e-8)
	{
		const double s = std::sqrt(-z);
		return (std::cosh(s) - 1.0) / (-z);
	}
	return 0.5 - z / 24.0 + z * z / 720.0;
}

double colonyStumpffS(double z)
{
	if (z > 1e-8)
	{
		const double s = std::sqrt(z);
		return (s - std::sin(s)) / (s * s * s);
	}
	if (z < -1e-8)
	{
		const double s = std::sqrt(-z);
		return (std::sinh(s) - s) / (s * s * s);
	}
	return 1.0 / 6.0 - z / 120.0 + z * z / 5040.0;
}

// Zero-revolution 2D Lambert solver (universal variables).
bool colonyLambert(double r1x, double r1y, double r2x, double r2y,
	double tof, double mu, bool ccw, ColonyLambertResult& out)
{
	out = ColonyLambertResult();
	if (!(tof > 0.0) || !(mu > 0.0)) return false;
	const double r1m = std::hypot(r1x, r1y);
	const double r2m = std::hypot(r2x, r2y);
	if (!(r1m > 1e-9) || !(r2m > 1e-9)) return false;
	double cosd = (r1x * r2x + r1y * r2y) / (r1m * r2m);
	cosd = std::clamp(cosd, -1.0, 1.0);
	const double cross = r1x * r2y - r1y * r2x;
	double dtheta = std::acos(cosd);
	if ((ccw && cross < 0.0) || (!ccw && cross > 0.0)) dtheta = 2.0 * PI - dtheta;
	const double sinD = std::sin(dtheta);
	if (std::abs(sinD) < 1e-7 || std::abs(1.0 - cosd) < 1e-12) return false;
	const double A = sinD * std::sqrt(r1m * r2m / (1.0 - cosd));

	auto tofAt = [&](double z, double& tOut) -> bool {
		const double c = colonyStumpffC(z);
		const double s = colonyStumpffS(z);
		if (!(c > 1e-14) || !std::isfinite(c) || !(s > 0.0) || !std::isfinite(s)) return false;
		const double y = r1m + r2m + A * (z * s - 1.0) / std::sqrt(c);
		if (!(y > 0.0) || !std::isfinite(y)) return false;
		const double x = std::sqrt(y / c);
		tOut = (x * x * x * s + A * std::sqrt(y)) / std::sqrt(mu);
		return std::isfinite(tOut);
	};

	double t0 = 0.0;
	if (!tofAt(0.0, t0)) return false;

	double zlo = 0.0, zhi = 0.0;
	bool negativeBranch = tof < t0;
	if (negativeBranch)
	{
		double z = 0.0;
		double step = 0.25;
		bool found = false;
		for (int it = 0; it < 80; ++it)
		{
			const double zc = z - step;
			if (zc < -1e6) break;
			double tc = 0.0;
			const bool ok = tofAt(zc, tc);
			if (!ok || tc <= tof)
			{
				zlo = zc;
				zhi = z;
				found = true;
				break;
			}
			z = zc;
			step *= 1.35;
		}
		if (!found) return false;
	}
	else
	{
		const double zmax = 4.0 * PI * PI - 1e-7;
		double z = 0.0;
		double step = 0.25;
		bool found = false;
		for (int it = 0; it < 120; ++it)
		{
			const double zn = std::min(zmax, z + step);
			double tn = 0.0;
			const bool ok = tofAt(zn, tn);
			if (ok && tn >= tof)
			{
				zlo = z;
				zhi = zn;
				found = true;
				break;
			}
			z = zn;
			step *= 1.2;
			if (z >= zmax - 1e-9) break;
		}
		if (!found) return false;
	}

	// Bisection on z (invalid y is treated as T=0 on the hyperbolic branch).
	for (int it = 0; it < 90; ++it)
	{
		const double zm = 0.5 * (zlo + zhi);
		double tm = 0.0;
		const bool ok = tofAt(zm, tm);
		if (!ok)
		{
			if (negativeBranch) zlo = zm;
			else zhi = zm;
			continue;
		}
		if (tm < tof) zlo = zm;
		else zhi = zm;
		if (std::abs(tm - tof) <= 1e-8 * std::max(1.0, tof)) break;
	}
	const double z = 0.5 * (zlo + zhi);
	const double c = colonyStumpffC(z);
	const double s = colonyStumpffS(z);
	if (!(c > 1e-14)) return false;
	const double y = r1m + r2m + A * (z * s - 1.0) / std::sqrt(c);
	if (!(y > 0.0) || !std::isfinite(y)) return false;
	const double f = 1.0 - y / r1m;
	const double g = A * std::sqrt(y / mu);
	if (!std::isfinite(f) || !std::isfinite(g) || std::abs(g) < 1e-12) return false;
	out.v1x = (r2x - f * r1x) / g;
	out.v1y = (r2y - f * r1y) / g;
	if (!std::isfinite(out.v1x) || !std::isfinite(out.v1y)) return false;
	out.valid = true;
	return true;
}

// Reject transfer conics whose periapsis dives into the primary (or straight
// through it), so ships no longer launch onto star-impacting orbits.
bool colonyOrbitClearsPrimary(double r1x, double r1y, double v1x, double v1y,
	double mu, double primaryRadius)
{
	const double r = std::hypot(r1x, r1y);
	const double v2 = v1x * v1x + v1y * v1y;
	if (!(r > 1e-9) || !std::isfinite(v2)) return false;
	const double energy = 0.5 * v2 - mu / r;
	const double h = r1x * v1y - r1y * v1x;
	const double e2 = 1.0 + 2.0 * energy * h * h / (mu * mu);
	const double e = std::sqrt(std::max(0.0, e2));
	const double p = h * h / mu;
	const double rp = p / (1.0 + e);
	return std::isfinite(rp) && rp > primaryRadius * 1.15;
}

struct ColonyScanParams
{
	double maxT{colonyShipTimeout};
	double minT{0.0};
	double timeWeight{colonyTimeCostWeight};
	sf::Vector2f refVel{0.f, 0.f}; // source vel (launch cost) or ship vel (correction cost)
};

ColonyPlan colonyScanTransfer(const std::vector<Planet>& planets,
	const ColonyTargetTrack& track, sf::Vector2f r1, const ColonyScanParams& params)
{
	ColonyPlan best;
	if (!track.valid) return best;
	const int cIdx = colonyFindPlanetIdx(planets, track.centralId);
	if (cIdx < 0) return best;
	const double primaryRadius = planets[cIdx].getRadius();
	const double maxT = std::min(params.maxT, track.maxT);
	if (!(maxT > 0.0)) return best;
	const double minT = std::max(1.0, std::min(
		params.minT > 0.0 ? params.minT : 40.0, maxT * 0.5));
	const int n = colonyScanSamples;
	if (!(maxT > minT)) return best;
	const double ratio = std::pow(maxT / minT, 1.0 / static_cast<double>(n - 1));

	for (int k = 0; k < n; ++k)
	{
		const double T = (k == n - 1) ? maxT : minT * std::pow(ratio, k);
		double r2x = 0.0, r2y = 0.0;
		if (!colonyTrackAt(track, T, r2x, r2y)) continue;
		if (std::hypot(r2x, r2y) < 1e-6) continue;
		ColonyLambertResult lam;
		if (!colonyLambert(r1.x, r1.y, r2x, r2y, T, track.mu, track.ccw, lam)) continue;
		if (!colonyOrbitClearsPrimary(r1.x, r1.y, lam.v1x, lam.v1y, track.mu, primaryRadius))
			continue;
		const double speedRelCentral = std::hypot(lam.v1x, lam.v1y);
		if (!std::isfinite(speedRelCentral) || speedRelCentral > 50.0) continue;
		const sf::Vector2f desired(
			static_cast<float>(track.centralVx + lam.v1x),
			static_cast<float>(track.centralVy + lam.v1y));
		const double dvx = static_cast<double>(desired.x) - params.refVel.x;
		const double dvy = static_cast<double>(desired.y) - params.refVel.y;
		const double cost = std::hypot(dvx, dvy) + params.timeWeight * T;
		if (cost < best.cost)
		{
			best.valid = true;
			best.centralId = track.centralId;
			best.tof = T;
			best.cost = cost;
			best.desiredInertial = desired;
		}
	}
	return best;
}

// Integrates the target track and solves a fixed time-of-flight Lambert
// correction from the ship's current state (receding-horizon guidance).
bool colonyGuidanceVelocity(const std::vector<Planet>& planets,
	int targetId, int centralId, sf::Vector2f shipPos, double tof, double timestep,
	sf::Vector2f& desiredInertial)
{
	if (!(tof > 1e-3)) return false;
	ColonyTargetTrack track;
	if (!colonyBuildTargetTrack(planets, targetId, centralId, tof, timestep, track))
		return false;
	double r2x = 0.0, r2y = 0.0;
	if (!colonyTrackAt(track, tof, r2x, r2y)) return false;
	const double r1x = static_cast<double>(shipPos.x) - track.centralX;
	const double r1y = static_cast<double>(shipPos.y) - track.centralY;
	ColonyLambertResult lam;
	if (!colonyLambert(r1x, r1y, r2x, r2y, tof, track.mu, track.ccw, lam))
		return false;
	const int cIdx = colonyFindPlanetIdx(planets, centralId);
	if (cIdx < 0) return false;
	if (!colonyOrbitClearsPrimary(r1x, r1y, lam.v1x, lam.v1y, track.mu, planets[cIdx].getRadius()))
		return false;
	desiredInertial = sf::Vector2f(
		static_cast<float>(track.centralVx + lam.v1x),
		static_cast<float>(track.centralVy + lam.v1y));
	return true;
}

void colonySetSteeringToward(sf::Vector2f shipVel, sf::Vector2f desiredInertial,
	double horizon, sf::Vector2f& steerAccelOut)
{
	sf::Vector2f dv = desiredInertial - shipVel;
	horizon = std::max(horizon, 1.0);
	sf::Vector2f accel(dv.x / static_cast<float>(horizon), dv.y / static_cast<float>(horizon));
	const double mag = std::hypot(accel.x, accel.y);
	if (mag > colonyMaxSteerAccel && mag > 0.0)
	{
		const float scale = static_cast<float>(colonyMaxSteerAccel / mag);
		accel.x *= scale;
		accel.y *= scale;
	}
	if (!std::isfinite(accel.x) || !std::isfinite(accel.y)) accel = { 0.f, 0.f };
	steerAccelOut = accel;
}

} // namespace

bool Space::launchColonyShip(Planet& source)
{
	if (colony_ships.size() >= 16) return false;
	const int idx = findBestPlanetByRef(source);
	if (idx < 0) return false;

	const Planet& target = planets[idx];
	const sf::Vector2f srcPos = source.getPosition();
	const sf::Vector2f srcVel = source.getVelocity();
	const sf::Vector2f tgtPos = target.getPosition();
	const sf::Vector2f tgtVel = target.getVelocity();

	sf::Vector2f toTgt = tgtPos - srcPos;
	const double toLen = std::hypot(toTgt.x, toTgt.y);
	if (toLen < 1e-6) return false;
	toTgt = sf::Vector2f(toTgt.x / static_cast<float>(toLen),
		toTgt.y / static_cast<float>(toLen));
	const double launchR = std::max(source.getRadius() * 3.0, 0.01);
	const double vEsc = std::sqrt(2.0 * G * source.getMass() / launchR);

	ColonyShip ship;
	ship.pos = srcPos + toTgt * static_cast<float>(launchR);
	ship.vel = srcVel;

	ship.civId = source.getLife().getId();
	ship.sourceId = source.getId();
	ship.targetId = target.getId();
	ship.civName = source.getLife().getCivName();
	ship.civDesc = source.getLife().getDesc();
	ship.color = source.getLife().getCol();
	ship.launchedAt = curr_time;
	ship.guiding = false;
	ship.needsPlan = false;
	ship.directMode = false;
	ship.centralId = -1;
	ship.arrivalTime = 0.0;
	ship.nextGuidanceTime = 0.0;
	ship.steerAccel = { 0.f, 0.f };

	const int centralId = colonyFindCommonCentral(planets, source.getId(), target.getId());
	bool planned = false;
	if (centralId >= 0 && centralId != target.getId())
	{
		ColonyTargetTrack track;
		if (colonyBuildTargetTrack(planets, target.getId(), centralId,
			std::max(1.0, colonyShipTimeout - 8000.0), timestep, track))
		{
			const bool localPrimary = (centralId == source.getId());
			sf::Vector2f launchPos = ship.pos;
			sf::Vector2f launchDir = toTgt;
			ColonyPlan plan;
			if (localPrimary)
			{
				ColonyScanParams params;
				params.maxT = colonyShipTimeout - 8000.0;
				params.minT = 20.0;
				params.refVel = srcVel;
				const sf::Vector2f r1 = launchPos - sf::Vector2f(
					static_cast<float>(track.centralX), static_cast<float>(track.centralY));
				plan = colonyScanTransfer(planets, track, r1, params);
				if (plan.valid)
				{
					ship.pos = launchPos;
					ship.vel = plan.desiredInertial;
					ship.centralId = centralId;
					ship.arrivalTime = curr_time + plan.tof;
					ship.guiding = true;
					ship.nextGuidanceTime = curr_time;
					planned = true;
				}
			}
			else
			{
				// Iterate launch-point direction so the radial hyperbolic
				// escape direction matches the transfer's v_inf vector.
				launchDir = toTgt;
				for (int iter = 0; iter < 4; ++iter)
				{
					launchPos = srcPos + launchDir * static_cast<float>(launchR);
					ColonyScanParams params;
					params.maxT = colonyShipTimeout - 8000.0;
					params.minT = 40.0;
					params.refVel = srcVel;
					const sf::Vector2f r1 = launchPos - sf::Vector2f(
						static_cast<float>(track.centralX), static_cast<float>(track.centralY));
					plan = colonyScanTransfer(planets, track, r1, params);
					if (!plan.valid) break;
					const sf::Vector2f vInf = plan.desiredInertial - srcVel;
					const double vm = std::hypot(vInf.x, vInf.y);
					if (vm < 1e-9) break;
					const sf::Vector2f newDir(vInf.x / static_cast<float>(vm),
						vInf.y / static_cast<float>(vm));
					const float dot = newDir.x * launchDir.x + newDir.y * launchDir.y;
					launchDir = newDir;
					if (dot > 0.99995f) break;
				}
				if (plan.valid)
				{
					launchPos = srcPos + launchDir * static_cast<float>(launchR);
					const sf::Vector2f r1 = launchPos - sf::Vector2f(
						static_cast<float>(track.centralX), static_cast<float>(track.centralY));
					ColonyScanParams params;
					params.maxT = colonyShipTimeout - 8000.0;
					params.minT = 40.0;
					params.refVel = srcVel;
					plan = colonyScanTransfer(planets, track, r1, params);
				}
				if (plan.valid)
				{
					const sf::Vector2f vInf = plan.desiredInertial - srcVel;
					const double vInfMag = std::hypot(vInf.x, vInf.y);
					const double vInfEff = std::max(vInfMag, colonyMinExcessFactor * vEsc);
					const double launchRelSpeed = std::sqrt(vEsc * vEsc + vInfEff * vInfEff);
					ship.pos = launchPos;
					ship.vel = srcVel + launchDir * static_cast<float>(launchRelSpeed);
					ship.centralId = centralId;
					ship.arrivalTime = curr_time + plan.tof;
					ship.guiding = false;
					ship.nextGuidanceTime = 0.0;
					planned = true;
				}
			}
		}
	}

	if (!planned)
	{
		// Fallback: closest approach straight burn (old behavior), with the
		// direct pursuit guidance below.  Used only when no common primary or
		// Lambert planning is impossible (e.g. satellite of the target).
		const double dist0 = toLen;
		double speed = std::clamp(dist0 / 3000.0, 0.15, 8.0) * 0.5;
		speed = std::max(speed, 1.05 * vEsc);
		ship.pos = srcPos + toTgt * static_cast<float>(launchR);
		ship.vel = srcVel + toTgt * static_cast<float>(speed);
		ship.centralId = -1;
		ship.arrivalTime = 0.0;
		ship.guiding = true;
		ship.directMode = true;
		ship.nextGuidanceTime = curr_time;
	}

	colony_ships.push_back(ship);
	return true;
}

void Space::updateColonyShips()
{
	const double dt = timestep;
	for (size_t i = 0; i < colony_ships.size(); )
	{
		ColonyShip& ship = colony_ships[i];

		// Retarget if the destination vanished or developed its own civilization.
		{
			Planet* currentTarget = findPlanetPtr(ship.targetId);
			if (!currentTarget || static_cast<int>(currentTarget->getLife().getTypeEnum()) >= 4)
			{
				const int newIdx = findBestPlanetByPosition(ship.pos, -1);
				if (newIdx >= 0 && planets[newIdx].getId() != ship.targetId)
				{
					ship.targetId = planets[newIdx].getId();
					ship.centralId = -1;
					ship.arrivalTime = 0.0;
					ship.nextGuidanceTime = 0.0;
					ship.steerAccel = { 0.f, 0.f };
					ship.directMode = false;
					ship.guiding = true;
					ship.needsPlan = true;
				}
			}
		}

		Planet* target = findPlanetPtr(ship.targetId);
		if (target)
		{
			// Mid-flight replan (retarget or failed/expired transfer).
			if (ship.needsPlan && !ship.directMode)
			{
				ship.needsPlan = false;
				ship.guiding = true;
				const double remaining = colonyShipTimeout - (curr_time - ship.launchedAt) - 2000.0;
				int centralId = colonyFindCommonCentral(planets, ship.sourceId, ship.targetId);
				if (centralId < 0) centralId = ship.centralId;
				bool planned = false;
				if (centralId >= 0 && centralId != ship.targetId && remaining > 50.0)
				{
					ColonyTargetTrack track;
					if (colonyBuildTargetTrack(planets, ship.targetId, centralId,
						remaining, timestep, track))
					{
						ColonyScanParams params;
						params.maxT = remaining;
						params.minT = 20.0;
						params.refVel = ship.vel;
						const sf::Vector2f r1 = ship.pos - sf::Vector2f(
							static_cast<float>(track.centralX), static_cast<float>(track.centralY));
						ColonyPlan plan = colonyScanTransfer(planets, track, r1, params);
						if (plan.valid)
						{
							ship.centralId = centralId;
							ship.arrivalTime = curr_time + plan.tof;
							ship.nextGuidanceTime = curr_time;
							colonySetSteeringToward(ship.vel, plan.desiredInertial, colonyGuidanceInterval, ship.steerAccel);
							planned = true;
						}
					}
				}
				if (!planned)
				{
					ship.directMode = true;
					ship.centralId = -1;
				}
			}

			// Stay unpowered inside the source gravity well; once clear, re-plan
			// from the real post-escape state so any departure slop is removed.
			if (!ship.guiding && !ship.directMode)
			{
				bool clear = true;
				if (const Planet* src = findPlanetPtr(ship.sourceId))
				{
					if (ship.centralId != src->getId())
					{
						const double dSrc = std::hypot(
							ship.pos.x - src->getPosition().x,
							ship.pos.y - src->getPosition().y);
						double clearDist = src->getRadius() * 12.0;
						if (const Planet* cen = findPlanetPtr(ship.centralId))
						{
							const double rSc = std::hypot(
								src->getPosition().x - cen->getPosition().x,
								src->getPosition().y - cen->getPosition().y);
							if (rSc > 1e-3 && cen->getMass() > 0.0 && src->getMass() > 0.0)
							{
								const double ratioDist = rSc * std::sqrt(
									src->getMass() / (0.35 * cen->getMass()));
								clearDist = std::max(clearDist, ratioDist);
							}
						}
						clear = dSrc > clearDist;
					}
				}
				if (clear)
				{
					ship.guiding = true;
					ship.needsPlan = true;
				}
			}

			if (ship.directMode)
			{
				// Fallback direct pursuit: lead the target and close in.
				const sf::Vector2f tpos = target->getPosition();
				const sf::Vector2f tvel = target->getVelocity();
				double relSpeed = std::hypot(ship.vel.x - tvel.x, ship.vel.y - tvel.y);
				if (relSpeed < 0.05) relSpeed = 0.05;
				sf::Vector2f aim = tpos;
				for (int it = 0; it < 2; ++it)
				{
					const double tt = std::hypot(aim.x - ship.pos.x, aim.y - ship.pos.y) / relSpeed;
					aim = sf::Vector2f(tpos.x + tvel.x * static_cast<float>(tt),
						tpos.y + tvel.y * static_cast<float>(tt));
				}
				sf::Vector2f dir = aim - ship.pos;
				const double dLen = std::hypot(dir.x, dir.y);
				if (dLen > 1e-6)
				{
					dir = sf::Vector2f(dir.x / static_cast<float>(dLen),
						dir.y / static_cast<float>(dLen));
					const sf::Vector2f desired = tvel + dir * static_cast<float>(relSpeed);
					colonySetSteeringToward(ship.vel, desired, colonyGuidanceInterval, ship.steerAccel);
				}
			}
			else if (ship.guiding)
			{
				if (curr_time >= ship.nextGuidanceTime)
				{
					const double remaining = ship.arrivalTime - curr_time;
					bool guided = false;
					if (remaining > 30.0 && ship.centralId >= 0)
					{
						sf::Vector2f desired;
						if (colonyGuidanceVelocity(planets, ship.targetId, ship.centralId,
							ship.pos, remaining, timestep, desired))
						{
							ship.nextGuidanceTime = curr_time + colonyGuidanceInterval;
							colonySetSteeringToward(ship.vel, desired, colonyGuidanceInterval, ship.steerAccel);
							guided = true;
						}
					}
					if (!guided)
					{
						// Transfer expired or guidance failed: replan from the
						// current state (bounded by the ship's remaining time).
						const double timeLeft = colonyShipTimeout - (curr_time - ship.launchedAt) - 2000.0;
						if (timeLeft > 50.0 && ship.centralId >= 0)
						{
							ColonyTargetTrack track;
							if (colonyBuildTargetTrack(planets, ship.targetId, ship.centralId,
								timeLeft, timestep, track))
							{
								ColonyScanParams params;
								params.maxT = timeLeft;
								params.minT = 20.0;
								params.refVel = ship.vel;
								const sf::Vector2f r1 = ship.pos - sf::Vector2f(
									static_cast<float>(track.centralX), static_cast<float>(track.centralY));
								ColonyPlan plan = colonyScanTransfer(planets, track, r1, params);
								if (plan.valid)
								{
									ship.arrivalTime = curr_time + plan.tof;
									ship.nextGuidanceTime = curr_time + colonyGuidanceInterval;
									colonySetSteeringToward(ship.vel, plan.desiredInertial, colonyGuidanceInterval, ship.steerAccel);
									guided = true;
								}
							}
						}
						if (!guided)
						{
							ship.directMode = true;
							ship.centralId = -1;
							ship.nextGuidanceTime = curr_time;
						}
					}
				}
			}
		}

		// Apply gentle steering thrust (can change energy, unlike the old
		// speed-preserving turn), then gravity from all planets.
		if (ship.guiding || ship.directMode)
		{
			ship.vel.x += ship.steerAccel.x * dt;
			ship.vel.y += ship.steerAccel.y * dt;
		}
		const sf::Vector2f prevPos = ship.pos;
		for (const auto& planet : planets)
		{
			const double dx = (double)planet.getPosition().x - ship.pos.x;
			const double dy = (double)planet.getPosition().y - ship.pos.y;
			const double dist2 = std::max(dx * dx + dy * dy, 0.01);
			const double dist = std::sqrt(dist2);
			const double factor = G * planet.getMass() / (dist2 * dist);
			ship.vel.x += (float)(dx * factor * dt);
			ship.vel.y += (float)(dy * factor * dt);
		}
		ship.pos.x += ship.vel.x * (float)dt;
		ship.pos.y += ship.vel.y * (float)dt;

		if (iteration % 3 == 0)
			addParticle(ship.pos, ship.vel * 0.1f, 1.0, 250.0, 900.0);

		bool done = false;
		const bool departed = (curr_time - ship.launchedAt) > 500.0;
		const double segX = ship.pos.x - prevPos.x;
		const double segY = ship.pos.y - prevPos.y;
		const double segLen2 = segX * segX + segY * segY;
		for (auto& planet : planets)
		{
			const double px = planet.getPosition().x;
			const double py = planet.getPosition().y;
			const double hitR = planet.getRadius() + 2.0;
			// Swept point-to-segment check so high timesteps cannot tunnel
			// through small targets.
			double tSeg = 0.0;
			if (segLen2 > 1e-12)
			{
				tSeg = ((px - prevPos.x) * segX + (py - prevPos.y) * segY) / segLen2;
				tSeg = std::clamp(tSeg, 0.0, 1.0);
			}
			const double cx = prevPos.x + segX * tSeg;
			const double cy = prevPos.y + segY * tSeg;
			const double dx = px - cx;
			const double dy = py - cy;
			if (dx * dx + dy * dy >= hitR * hitR) continue;
			if (!departed && planet.getId() == ship.sourceId) continue;

			const BodyType planetType = planet.getType();
			const bool colonizable =
				(planetType == ROCKY || planetType == TERRESTRIAL) &&
				static_cast<int>(planet.getLife().getTypeEnum()) < 4;
			if (colonizable)
			{
				planet.colonize(ship.civId, ship.color, ship.civDesc, ship.civName);
				// A global civ that reaches another world becomes interplanetary.
				if (Planet* src = findPlanetPtr(ship.sourceId))
				{
					if (src->getLife().getTypeEnum() == INTELLIGENT_GLOBAL)
						src->setLifeLevel(INTELLIGENT_INTERPLANETARY);
				}
			}
			else
			{
				addExplosion(ship.pos, 12, ship.vel, 16);
			}
			done = true;
			break;
		}

		// Ships that reach nothing within the extended transfer window explode.
		if (!done && curr_time - ship.launchedAt > colonyShipTimeout)
		{
			addExplosion(ship.pos, 8, ship.vel, 12);
			done = true;
		}
		if (!done && bound.isActive() && bound.isOutside(ship.pos)) done = true;

		if (done)
		{
			colony_ships[i] = std::move(colony_ships.back());
			colony_ships.pop_back();
		}
		else
		{
			++i;
		}
	}
}

void Space::drawColonyShips(sf::RenderTarget& window)
{
	const float zoom = click_and_drag_handler.get_zoom();
	for (const auto& ship : colony_ships)
	{
		const float len = std::max(1.2f, 3.0f * zoom);
		const float wid = len * 0.4f;
		sf::ConvexShape hull(3);
		hull.setPoint(0, sf::Vector2f(len, 0));
		hull.setPoint(1, sf::Vector2f(-len * 0.6f, -wid));
		hull.setPoint(2, sf::Vector2f(-len * 0.6f, wid));
		hull.setPosition(ship.pos);
		hull.setRotation((float)(std::atan2(ship.vel.y, ship.vel.x) * 57.29578));
		hull.setFillColor(ship.color);
		window.draw(hull);
	}
}

void Space::drawEventLink(sf::RenderWindow& window, const sf::View& worldView)
{
	if (hovered_event < 0 || static_cast<size_t>(hovered_event) >= life_events.size())
		return;

	const LifeEvent& ev = life_events[hovered_event];
	if (ev.target_id < 0)
		return;
	const Planet* planet = findPlanetPtr(ev.target_id);
	if (!planet)
		return;

	const auto label = eventLabels[hovered_event];
	const sf::Vector2f labelPos = label->getAbsolutePosition();
	const sf::Vector2f labelSize = label->getSize();

	const sf::Vector2i planetPx = window.mapCoordsToPixel(sf::Vector2f(planet->getx(), planet->gety()), worldView);
	const sf::Vector2f planetScreen(static_cast<float>(planetPx.x), static_cast<float>(planetPx.y));

	// Anchor the line on the nearest point of the label's border.
	const sf::Vector2f anchor(
		std::clamp(planetScreen.x, labelPos.x, labelPos.x + labelSize.x),
		std::clamp(planetScreen.y, labelPos.y, labelPos.y + labelSize.y));

	sf::Color col = ev.color;
	col.a = ev.frames < 1500 ? 255 : static_cast<sf::Uint8>(std::max(0, 255 - (ev.frames - 1500) * 255 / 900));

	sf::VertexArray line(sf::PrimitiveType::Lines, 2);
	line[0] = sf::Vertex(anchor, col);
	line[1] = sf::Vertex(planetScreen, col);

	const sf::View previousView = window.getView();
	window.setView(window.getDefaultView());
	window.draw(line);
	window.setView(previousView);
}

void Space::giveRings(const Planet & planet, int inner, int outer)
{
	const int particle_count = 0.05*outer*outer;
	const double delta_angle = 2.0 * PI / particle_count;
	double angle = 0;

	for (int i = 0; i < particle_count; i++)
	{
		const double rad = static_cast<double>(uniform_random(inner*1000, outer*1000))/1000;
		const double speed = sqrt(G*planet.getMass() / rad);

		const auto pos = sf::Vector2f(planet.getPosition().x + cos(angle) * rad, planet.getPosition().y + sin(angle) * rad);
		const auto vel = sf::Vector2f(speed * cos(angle + PI / 2.0) + planet.getVelocity().x, speed * sin(angle + PI / 2.0) + planet.getVelocity().y);
		
		particles->add_particle(pos, vel, 1, curr_time+2000000, 500.0, true);

		angle += delta_angle;
	}
}

std::string Space::temperature_info_string(double temperature_kelvin, TemperatureUnit unit)
{
	switch (unit)
	{
	case TemperatureUnit::KELVIN:
		return std::to_string(static_cast<int>(temperature_kelvin)) + "K";
	case TemperatureUnit::CELSIUS:
		return std::to_string(static_cast<int>(temperature_kelvin - 273.15)) + "°C";
	case TemperatureUnit::FAHRENHEIT:
		return std::to_string(static_cast<int>((temperature_kelvin - 273.15) * 1.8 + 32.0)) + "°F";
	default:
		return "-";
	}
}

void Space::update_spaceship()
{
	int mode = ship.move(timestep);
	if (mode == 1)
	{
        // ... (Smoke generation logic handled in move or here?) 
        // Wait, move() returns mode but doesn't spawn smoke. 
        // The original code spawned smoke here based on mode.
        // I need to keep the smoke spawning but update it to match new ship if needed.
        // For now, just removing the isLanded check.
        
		sf::Vector2f v;
		double angl = static_cast<double>(uniform_random(-50, 50)) / 150 + 2 * PI*ship.getAngle() / 360;

		sf::Vector2f p;
		p.x = ship.getpos().x - 7 * cos(angl); // Adjusted for new ship length
		p.y = ship.getpos().y - 7 * sin(angl);

		v.x = ship.getvel().x - cos(angl)*SHIP_GAS_EJECT_SPEED;
		v.y = ship.getvel().y - sin(angl)*SHIP_GAS_EJECT_SPEED;
		addParticle(p, v, uniform_random(1.3, 1.5), uniform_random(300.0, 500.0));

        // Extra smoke
		angl = static_cast<double>(uniform_random(-50, 50)) / 150 + 2 * PI*ship.getAngle() / 360;
		v.x = ship.getvel().x - cos(angl)*SHIP_GAS_EJECT_SPEED;
		v.y = ship.getvel().y - sin(angl)*SHIP_GAS_EJECT_SPEED;
		addParticle(p, v, uniform_random(1.3, 1.5), uniform_random(150.0, 250.0));
	}
	else if (mode == -1)
	{
        // Reverse thrust smoke
		sf::Vector2f v;
		double angl = static_cast<double>(uniform_random(-50, 50)) / 150 + 2 * PI*ship.getAngle() / 360;

		sf::Vector2f p;
		p.x = ship.getpos().x + 5 * cos(angl);
		p.y = ship.getpos().y + 5 * sin(angl);

		v.x = ship.getvel().x + cos(angl)*SHIP_GAS_EJECT_SPEED;
		v.y = ship.getvel().y + sin(angl)*SHIP_GAS_EJECT_SPEED;
		addParticle(p, v, uniform_random(1.3, 1.5), uniform_random(300.0, 500.0));
	}

	for (const auto & planet : planets)
	{
		if (ship.isExist() && !ship.pullofGravity(planet, ship, timestep, config.gravity_enabled))
			addExplosion(ship.getpos(), 10, sf::Vector2f(0, 0), 10);
	}

    if (ship.isExist())
    {
        ship.handleInput(*this, timestep);

        ship.updateProjectiles(timestep, *this);
        ship.checkProjectileCollisions(*this, timestep);
        ship.updateGrapple(timestep, *this);
        ship.updateTug(*this, timestep);
        ship.checkShield(*this, timestep);
        ship.updateTrajectory(*this);
    }
}

void Space::updateInfoBox()
{
	std::ostringstream zoomStr;
	zoomStr << std::fixed << std::setprecision(1) << (1.0 / click_and_drag_handler.get_zoom());

	simInfo->setText("Frame rate: " + std::to_string(fps) +
		"\nTotal mass: " + std::to_string(static_cast<int>(total_mass)) +
		"\nObjects: " + std::to_string(planets.size()) +
		"\nParticles: " + std::to_string(particles->size()) +
		"\nZoom: " + zoomStr.str());

	pausedInfo->setVisible(config.paused);

	// Event ticker: age events, fade out over ~30s, show newest 3.
	for (auto& e : life_events) ++e.frames;
	while (!life_events.empty() && life_events.back().frames > 2400) life_events.pop_back();
	for (int i = 0; i < 3; ++i) {
		auto& lbl = eventLabels[i];
		if (static_cast<size_t>(i) < life_events.size()) {
			const auto& ev = life_events[i];
			if (event_shown[i] != ev.text) {
				event_shown[i] = ev.text;
				lbl->setText(ev.text);
			}
			const int alpha = ev.frames < 1500 ? 255
				: std::max(0, 255 - (ev.frames - 1500) * 255 / 900);
			lbl->getRenderer()->setTextColor(sf::Color(ev.color.r, ev.color.g, ev.color.b,
				static_cast<sf::Uint8>(alpha)));
			lbl->setVisible(true);
		} else {
			if (!event_shown[i].empty()) {
				event_shown[i].clear();
				lbl->setText("");
			}
			lbl->setVisible(false);
		}
	}

	if (ship.isExist())
	{
		toolInfo->setVisible(true);
		toolInfo->setText("Tool: " + ship.getToolName() + " (R-Ctrl to switch)");
	}
	else
	{
		toolInfo->setVisible(false);
	}
}

void Space::initSetup()
{
	simInfo->getVerticalScrollbar()->setPolicy(tgui::Scrollbar::Policy::Never);
	simInfo->setSize(140, 60);
	simInfo->setPosition(5, 5);
	simInfo->setTextSize(13);

	// Bottom-center ship tool description (keeps it clear of the bottom-left event ticker).
	toolInfo->setOrigin({ 0.5f, 1.0f });
	toolInfo->setPosition("50%", "100% - 10");
	toolInfo->setTextSize(18);
	toolInfo->getRenderer()->setTextColor(sf::Color::White);
	toolInfo->setText("Tool: Energy cannon (R-Ctrl to switch)");

	saveStateInfo->setPosition("100% - 101", "100% - 56");
	saveStateInfo->setSize(130, 18);
	saveStateInfo->setTextSize(12);
	saveStateInfo->getRenderer()->setTextColor(sf::Color::Red);
	saveStateInfo->setText("");

	pausedInfo->setSize(70, 18);
	pausedInfo->setTextSize(12);
	pausedInfo->getRenderer()->setTextColor(sf::Color::Red);
	pausedInfo->setText("PAUSED");
	pausedInfo->setVisible(false);

	for (int i = 0; i < 3; ++i) {
		auto& lbl = eventLabels[i];
		if (i == 0) lbl->setPosition(5, "100% - 28");
		else if (i == 1) lbl->setPosition(5, "100% - 46");
		else lbl->setPosition(5, "100% - 64");
		lbl->setSize(460, 18);
		lbl->setTextSize(13);
		lbl->getRenderer()->setBackgroundColor(sf::Color(0, 0, 0, 110));
		lbl->setText("");
	}

	functions->setItemHeight(14);
	functions->getScrollbar()->setPolicy(tgui::Scrollbar::Policy::Never);
	functions->setTextSize(13);
	functions->setPosition(5, tgui::bindBottom(simInfo) + 2 * UI_SEPERATION_DISTANCE);

	fillFunctionGUIDropdown(functions);
	
	functions->setSize(140, functions->getItemCount()*functions->getItemHeight()+5);

	// Procedurally generate a pencil icon for edit button. Shared 32x32 art
	// canvas: every icon spans a centered ~24x24 ink box ([4,28] on both axes)
	// so all three buttons read as the same visual size after 32 -> 25 scaling.
	{
		sf::RenderTexture ert;
		ert.create(32, 32);
		ert.clear(sf::Color::Transparent);

		// Solid diagonal pencil (body + tip) centered on (16,16). Rotated -45
		// degrees, its axis-aligned bounding box is ~24x24, matching the cog
		// and table icons.
		sf::ConvexShape pencil;
		pencil.setPointCount(5);
		constexpr float halfLen = 14.75f;
		constexpr float halfW = 4.5f;
		constexpr float tipLen = 8.0f;
		pencil.setPoint(0, { -halfLen, -halfW });
		pencil.setPoint(1, { halfLen - tipLen, -halfW });
		pencil.setPoint(2, { halfLen, 0.0f });
		pencil.setPoint(3, { halfLen - tipLen, halfW });
		pencil.setPoint(4, { -halfLen, halfW });
		// The pointed tip has no width, so the rotated bounding box is offset
		// from the shape origin; nudge it so the ~24x24 ink box stays centered
		// on (16,16) like the cog and table icons.
		constexpr float kR = 0.70710678f;
		pencil.setPosition(16.0f + halfW * 0.5f * kR, 16.0f - halfW * 0.5f * kR);
		pencil.setRotation(-45);
		pencil.setFillColor(sf::Color(200, 200, 200));
		ert.draw(pencil);

		setupBottomRightIconButton(editObjectButton, editButtonTexture, ert);
		editObjectButton->setPosition("100% - 68", "100% - 33");
		editObjectButton->setVisible(false);
		editObjectButton->onPress([this]() { editPanelOpen = !editPanelOpen; });
	}

	newPlanetInfo->getVerticalScrollbar()->setPolicy(tgui::Scrollbar::Policy::Never);
	newPlanetInfo->setSize(140, 32);
	newPlanetInfo->setPosition(5, tgui::bindBottom(functions) + 2 * UI_SEPERATION_DISTANCE);
	newPlanetInfo->setTextSize(14);

	objectTypeSelector->addItem(StringConstants::PLANET_ROCKY);
	objectTypeSelector->addItem(StringConstants::PLANET_TERRESTRIAL);
	objectTypeSelector->addItem(StringConstants::PLANET_GAS_GIANT);
	objectTypeSelector->addItem(StringConstants::PLANET_BROWN_DWARF);
	objectTypeSelector->addItem(StringConstants::PLANET_STAR);
	objectTypeSelector->setSelectedItem(StringConstants::PLANET_ROCKY);
	objectTypeSelector->setPosition(5, tgui::bindBottom(newPlanetInfo) + UI_SEPERATION_DISTANCE);
	objectTypeSelector->setSize(140, 20);
	objectTypeSelector->setVisible(true);

	objectTypeSelector->onItemSelect([this](const tgui::String& item) {
		if (item == "Rocky") {
			massSlider->setMinimum(1);
			massSlider->setMaximum(ROCKYLIMIT - 1);
		}
		else if (item == "Terrestrial") {
			massSlider->setMinimum(ROCKYLIMIT);
			massSlider->setMaximum(TERRESTRIALLIMIT - 1);
		}
		else if (item == "Gas Giant") {
			massSlider->setMinimum(TERRESTRIALLIMIT);
			massSlider->setMaximum(BROWNDWARFLIMIT - 1);
		}
		else if (item == "Brown Dwarf") {
			massSlider->setMinimum(BROWNDWARFLIMIT);
			massSlider->setMaximum(GASGIANTLIMIT - 1);
		}
		else if (item == "Star") {
			massSlider->setMinimum(GASGIANTLIMIT);
			massSlider->setMaximum(STARLIMIT - 1);
		}
		massSlider->setValue(massSlider->getMinimum());
	});


	massSlider->setPosition(5, tgui::bindBottom(objectTypeSelector) + UI_SEPERATION_DISTANCE);
	massSlider->setSize(140, 10);
	massSlider->setValue(1);
	massSlider->setMinimum(1);
	massSlider->setMaximum(ROCKYLIMIT - 1);


	timeStepLabel->setText("Timestep");
	timeStepLabel->setTextSize(14);
	timeStepLabel->getRenderer()->setTextColor(sf::Color::White);
	timeStepLabel->setPosition("100% - 250", 5);

	timeStepSlider->setPosition(tgui::bindRight(timeStepLabel) + 10, 8);
	timeStepSlider->setSize(160, 10);
	timeStepSlider->setValue(TIMESTEP_VALUE_START);
	timeStepSlider->setMinimum(0);
	timeStepSlider->setMaximum(MAX_TIMESTEP);

	// Keep the PAUSED indicator beside the timestep controls (left of the "Timestep" label).
	pausedInfo->setPosition(tgui::bindLeft(timeStepLabel) - 80, 5);

	temperatureUnitSelector->add("K");
	temperatureUnitSelector->add("°C");
	temperatureUnitSelector->add("°F");
	temperatureUnitSelector->select(static_cast<size_t>(std::clamp(config.temperature_unit, 0, 2)));
	temperatureUnitSelector->onTabSelect([this](const tgui::String&) {
		config.temperature_unit = std::clamp(temperatureUnitSelector->getSelectedIndex(), 0, 2);
		saveOptions();
	});
	temperatureUnitSelector->setTextSize(10);
	temperatureUnitSelector->setTabHeight(12);

	// Procedurally generate a cog icon centered on (16,16) with outer radius
	// ~12 px (teeth reach [4,28] on both axes, matching the other icons).
	{
		sf::RenderTexture rt;
		rt.create(32, 32);
		rt.clear(sf::Color::Transparent);

		sf::CircleShape body(8.5f);
		body.setOrigin(8.5f, 8.5f);
		body.setPosition(16, 16);
		body.setFillColor(sf::Color(200, 200, 200));
		rt.draw(body);

		sf::RectangleShape tooth(sf::Vector2f(4.5f, 4.5f));
		tooth.setOrigin(2.25f, 11.8f);
		tooth.setPosition(16, 16);
		tooth.setFillColor(sf::Color(200, 200, 200));

		for (int i = 0; i < 8; ++i)
		{
			tooth.setRotation(i * 45.0f);
			rt.draw(tooth);
		}

		sf::CircleShape hole(3.2f);
		hole.setOrigin(3.2f, 3.2f);
		hole.setPosition(16, 16);
		hole.setFillColor(sf::Color::Transparent);
		// Use blend mode to cut a hole
		rt.draw(hole, sf::BlendNone);

		setupBottomRightIconButton(optionsButton, optionsButtonTexture, rt);
		optionsButton->setPosition("100% - 35", "100% - 33");
		optionsButton->onPress([this]() { optionsMenu->setVisible(!optionsMenu->isVisible()); });
	}

	// Procedurally generate a table/list icon for the System Insight toggle.
	// Rows span x 4..28 and y 4..28, centered on (16,16) like the other icons.
	{
		sf::RenderTexture irt;
		irt.create(32, 32);
		irt.clear(sf::Color::Transparent);
		for (int row = 0; row < 3; ++row)
		{
			const float y = 4.0f + row * 9.5f;
			sf::RectangleShape dot(sf::Vector2f(5, 5));
			dot.setPosition(4, y);
			dot.setFillColor(sf::Color(200, 200, 200));
			irt.draw(dot);

			sf::RectangleShape bar(sf::Vector2f(16, 5));
			bar.setPosition(12, y);
			bar.setFillColor(sf::Color(200, 200, 200));
			irt.draw(bar);
		}
		setupBottomRightIconButton(insightButton, insightButtonTexture, irt);
		// Edit button starts hidden, so default to the compact 3-icon layout
		// (clear, insight, options); runsim regroups when the edit pencil appears.
		insightButton->setPosition("100% - 68", "100% - 33");
		insightButton->onPress([this]() {
			config.system_insight = !config.system_insight;
			syncConfigToWidgets();
		});
	}

	// Procedurally generate a trash-can icon for the clear-scene/reset button.
	// Same 32x32 canvas / ~24x24 centered ink box as the other bottom-right icons.
	{
		sf::RenderTexture crt;
		crt.create(32, 32);
		crt.clear(sf::Color::Transparent);
		const sf::Color iconCol(200, 200, 200);

		sf::RectangleShape handle(sf::Vector2f(6.0f, 2.5f));
		handle.setPosition(13.0f, 4.5f);
		handle.setFillColor(iconCol);
		crt.draw(handle);

		sf::RectangleShape lid(sf::Vector2f(20.0f, 3.0f));
		lid.setPosition(6.0f, 7.0f);
		lid.setFillColor(iconCol);
		crt.draw(lid);

		sf::RectangleShape body(sf::Vector2f(14.0f, 16.5f));
		body.setPosition(9.0f, 11.5f);
		body.setFillColor(iconCol);
		crt.draw(body);

		for (int i = 0; i < 3; ++i)
		{
			sf::RectangleShape slot(sf::Vector2f(2.0f, 11.0f));
			slot.setPosition(11.5f + i * 3.5f, 14.0f);
			slot.setFillColor(sf::Color::Transparent);
			crt.draw(slot, sf::BlendNone);
		}

		setupBottomRightIconButton(clearButton, clearButtonTexture, crt);
		clearButton->setPosition("100% - 101", "100% - 33");
		clearButton->onPress([this]() { resetRequested = true; });
	}

	// Two-column options menu: simulation settings on the left, overlay layers,
	// visualization density and predictor tuning on the right.
	constexpr float kMenuW = 380.0f;
	constexpr float kMenuH = 360.0f;
	constexpr float kLeftX = 12.0f;
	constexpr float kRightX = 196.0f;
	constexpr float kControlW = 160.0f;

	optionsMenu->setSize(kMenuW, kMenuH);
	optionsMenu->setPosition("50% - 190", "50% - 180");
	optionsMenu->setVisible(false);
	optionsMenu->setCloseBehavior(tgui::ChildWindow::CloseBehavior::Hide);

	gravityCheckBox->setPosition(kLeftX, 8);
	gravityCheckBox->setChecked(config.gravity_enabled);
	gravityCheckBox->onChange([this](bool checked) { config.gravity_enabled = checked; saveOptions(); });
	optionsMenu->add(gravityCheckBox);

	heatCheckBox->setPosition(kLeftX, 34);
	heatCheckBox->setChecked(config.heat_enabled);
	heatCheckBox->onChange([this](bool checked) { config.heat_enabled = checked; saveOptions(); });
	optionsMenu->add(heatCheckBox);

	bloomCheckBox->setPosition(kLeftX, 60);
	bloomCheckBox->setChecked(config.bloom_enabled);
	bloomCheckBox->onChange([this](bool checked) { config.bloom_enabled = checked; saveOptions(); });
	bloomCheckBox->getRenderer()->setTextColor(sf::Color::Black);
	optionsMenu->add(bloomCheckBox);

	autoBound->setPosition(kLeftX, 86);
	autoBound->setChecked(config.autobound);
	autoBound->onCheck([this]() { config.autobound = true; saveOptions(); });
	autoBound->onUncheck([this]() { config.autobound = false; bound.setActiveState(false); saveOptions(); });
	autoBound->getRenderer()->setTextColor(sf::Color::Black);
	optionsMenu->add(autoBound);

	fuelBurnLabel->setPosition(kLeftX, 116);
	fuelBurnLabel->setTextSize(12);
	fuelBurnLabel->getRenderer()->setTextColor(sf::Color::Black);
	optionsMenu->add(fuelBurnLabel);

	fuelBurnSlider->setPosition(kLeftX, 134);
	fuelBurnSlider->setSize(kControlW, 16);
	fuelBurnSlider->setMinimum(0);
	fuelBurnSlider->setMaximum(250);
	fuelBurnSlider->setValue(static_cast<float>(config.fuel_burn_rate * 10.0));
	fuelBurnSlider->onValueChange([this](float value) {
		config.fuel_burn_rate = value / 10.0;
		refreshOptionLabels();
		saveOptions();
	});
	optionsMenu->add(fuelBurnSlider);

	temperatureUnitLabel->setText("Temperature unit:");
	temperatureUnitLabel->setPosition(kLeftX, 158);
	temperatureUnitLabel->setTextSize(12);
	temperatureUnitLabel->getRenderer()->setTextColor(sf::Color::Black);
	optionsMenu->add(temperatureUnitLabel);

	temperatureUnitSelector->setPosition(kLeftX, 176);
	optionsMenu->add(temperatureUnitSelector);

	maxParticlesLabel->setPosition(kLeftX, 204);
	maxParticlesLabel->setTextSize(12);
	maxParticlesLabel->getRenderer()->setTextColor(sf::Color::Black);
	optionsMenu->add(maxParticlesLabel);

	maxParticlesSlider->setPosition(kLeftX, 222);
	maxParticlesSlider->setSize(kControlW, 16);
	maxParticlesSlider->setMinimum(MAX_PARTICLES_MIN);
	maxParticlesSlider->setMaximum(MAX_PARTICLES_MAX);
	maxParticlesSlider->setValue(static_cast<float>(config.max_particles));
	maxParticlesSlider->onValueChange([this](float value) {
		config.max_particles = std::clamp(static_cast<int>(std::lround(value)),
			MAX_PARTICLES_MIN, MAX_PARTICLES_MAX);
		refreshOptionLabels();
		saveOptions();
	});
	optionsMenu->add(maxParticlesSlider);

	// Opens the Diagnostics log window (the "Show console window" toggle lives
	// inside that window rather than in the Options menu).
	diagnosticsButton->setPosition(kLeftX, 252);
	diagnosticsButton->setSize(kControlW, 24);
	diagnosticsButton->setTextSize(12);
	diagnosticsButton->onPress([this]() {
		if (diagnostics_ui)
			diagnostics_ui->openWindow();
	});
	optionsMenu->add(diagnosticsButton);

	// Visualization layers (see visualization.h). F2/F3/F4/F6/F8/F10 toggle them too.
	gravityLayerCheckBox->setPosition(kRightX, 8);
	gravityLayerCheckBox->setChecked(config.layer_gravity);
	gravityLayerCheckBox->onChange([this](bool checked) { config.layer_gravity = checked; saveOptions(); });
	gravityLayerCheckBox->getRenderer()->setTextColor(sf::Color::Black);
	optionsMenu->add(gravityLayerCheckBox);

	temperatureLayerCheckBox->setPosition(kRightX, 34);
	temperatureLayerCheckBox->setChecked(config.layer_temperature);
	temperatureLayerCheckBox->onChange([this](bool checked) { config.layer_temperature = checked; saveOptions(); });
	temperatureLayerCheckBox->getRenderer()->setTextColor(sf::Color::Black);
	optionsMenu->add(temperatureLayerCheckBox);

	gravityVectorsLayerCheckBox->setPosition(kRightX, 60);
	gravityVectorsLayerCheckBox->setChecked(config.layer_gravity_vectors);
	gravityVectorsLayerCheckBox->onChange([this](bool checked) { config.layer_gravity_vectors = checked; saveOptions(); });
	gravityVectorsLayerCheckBox->getRenderer()->setTextColor(sf::Color::Black);
	optionsMenu->add(gravityVectorsLayerCheckBox);

	lifeLayerCheckBox->setPosition(kRightX, 86);
	lifeLayerCheckBox->setChecked(config.layer_life);
	lifeLayerCheckBox->onChange([this](bool checked) { config.layer_life = checked; saveOptions(); });
	lifeLayerCheckBox->getRenderer()->setTextColor(sf::Color::Black);
	optionsMenu->add(lifeLayerCheckBox);

	trailsLayerCheckBox->setPosition(kRightX, 112);
	trailsLayerCheckBox->setChecked(config.layer_trails);
	trailsLayerCheckBox->onChange([this](bool checked) { config.layer_trails = checked; saveOptions(); });
	trailsLayerCheckBox->getRenderer()->setTextColor(sf::Color::Black);
	optionsMenu->add(trailsLayerCheckBox);

	habitabilityLayerCheckBox->setPosition(kRightX, 138);
	habitabilityLayerCheckBox->setChecked(config.layer_habitability);
	habitabilityLayerCheckBox->onChange([this](bool checked) { config.layer_habitability = checked; saveOptions(); });
	habitabilityLayerCheckBox->getRenderer()->setTextColor(sf::Color::Black);
	optionsMenu->add(habitabilityLayerCheckBox);

	// Shared sampling density for spatial visualization layers (heatmaps etc.).
	vizDensityLabel->setPosition(kRightX, 165);
	vizDensityLabel->setTextSize(12);
	vizDensityLabel->getRenderer()->setTextColor(sf::Color::Black);
	optionsMenu->add(vizDensityLabel);

	vizDensitySlider->setPosition(kRightX, 182);
	vizDensitySlider->setSize(kControlW, 16);
	vizDensitySlider->setMinimum(VIZ_DENSITY_MIN);
	vizDensitySlider->setMaximum(VIZ_DENSITY_MAX);
	vizDensitySlider->setValue(static_cast<float>(config.viz_density));
	vizDensitySlider->onValueChange([this](float value) {
		config.viz_density = std::clamp(static_cast<int>(std::lround(value)),
			VIZ_DENSITY_MIN, VIZ_DENSITY_MAX);
		refreshOptionLabels();
		saveOptions();
	});
	optionsMenu->add(vizDensitySlider);

	predBodiesLabel->setPosition(kRightX, 208);
	predBodiesLabel->setTextSize(12);
	predBodiesLabel->getRenderer()->setTextColor(sf::Color::Black);
	optionsMenu->add(predBodiesLabel);

	predBodiesSlider->setPosition(kRightX, 225);
	predBodiesSlider->setSize(kControlW, 16);
	predBodiesSlider->setMinimum(1);
	predBodiesSlider->setMaximum(100);
	predBodiesSlider->setValue(static_cast<float>(config.predictor_max_bodies));
	predBodiesSlider->onValueChange([this](float value) {
		config.predictor_max_bodies = std::clamp(static_cast<int>(std::lround(value)), 1, 100);
		refreshOptionLabels();
		saveOptions();
	});
	optionsMenu->add(predBodiesSlider);

	predMassRatioLabel->setPosition(kRightX, 250);
	predMassRatioLabel->setTextSize(12);
	predMassRatioLabel->getRenderer()->setTextColor(sf::Color::Black);
	optionsMenu->add(predMassRatioLabel);

	predMassRatioSlider->setPosition(kRightX, 267);
	predMassRatioSlider->setSize(kControlW, 16);
	predMassRatioSlider->setMinimum(0);
	predMassRatioSlider->setMaximum(50);
	predMassRatioSlider->setValue(static_cast<float>(config.predictor_mass_ratio * 100.0));
	predMassRatioSlider->onValueChange([this](float value) {
		config.predictor_mass_ratio = std::clamp(static_cast<double>(value) / 100.0, 0.0, 0.5);
		refreshOptionLabels();
		saveOptions();
	});
	optionsMenu->add(predMassRatioSlider);

	predCorridorLabel->setPosition(kRightX, 292);
	predCorridorLabel->setTextSize(12);
	predCorridorLabel->getRenderer()->setTextColor(sf::Color::Black);
	optionsMenu->add(predCorridorLabel);

	predCorridorSlider->setPosition(kRightX, 309);
	predCorridorSlider->setSize(kControlW, 16);
	predCorridorSlider->setMinimum(0);
	predCorridorSlider->setMaximum(100);
	predCorridorSlider->setValue(static_cast<float>(config.predictor_corridor_factor * 10.0));
	predCorridorSlider->onValueChange([this](float value) {
		config.predictor_corridor_factor = std::clamp(static_cast<double>(value) / 10.0, 0.0, 10.0);
		refreshOptionLabels();
		saveOptions();
	});
	optionsMenu->add(predCorridorSlider);

	optionsMenu->setPosition("50% - 190", "50% - 180");
	optionsMenu->setSize(kMenuW, kMenuH);

	// Apply loaded/current config to every option widget (also refreshes labels).
	syncConfigToWidgets();

	// Quit confirmation dialog
	quitDialog->setSize(200, 80);
	quitDialog->setPosition("50% - 100", "50% - 40");
	quitDialog->setVisible(false);
	quitDialog->setCloseBehavior(tgui::ChildWindow::CloseBehavior::Hide);

	auto quitButton = tgui::Button::create("Quit");
	quitButton->setPosition(15, 10);
	quitButton->setSize(75, 30);
	quitButton->onPress([]() { diag::flush(); exit(0); });
	quitDialog->add(quitButton);

	auto cancelButton = tgui::Button::create("Cancel");
	cancelButton->setPosition(110, 10);
	cancelButton->setSize(75, 30);
	cancelButton->onPress([this]() { quitDialog->setVisible(false); });
	quitDialog->add(cancelButton);
}

template<typename T>
T generate_uniform(T min, T max) {
	if constexpr (std::is_integral_v<T>) {
		std::uniform_int_distribution<T> uniform(min, max);
		return uniform(simrng::engine());
	}
	else if constexpr (std::is_floating_point_v<T>) {
		std::uniform_real_distribution<T> uniform(min, max);
		return uniform(simrng::engine());
	}
}


int Space::uniform_random(int min, int max)
{
	return generate_uniform<int>(min, max);
}

double Space::uniform_random(double min, double max)
{
	return generate_uniform<double>(min, max);
}

sf::Vector2f Space::random_vector(double magn)
{
	const auto angle = generate_uniform<double>(0.0, 2.0*PI);
	const auto magnitude = generate_uniform<double>(0.0, magn);
	return sf::Vector2f
	{
		static_cast<float>(cos(angle) * magnitude),
		static_cast<float>(sin(angle) * magnitude)
	};
}

double Space::convertStringToDouble(std::string string)
{
	double result = 0.0;

	std::stringstream convert;

	convert << string;

	convert >> result;

	return result;
}

void Space::renderMST(sf::RenderTarget& window, const std::vector<size_t>& members)
{
	if (members.size() < 2u) return;

	// Prim's algorithm for MST
	std::vector<bool> inMST(members.size(), false);
	std::vector<double> minEdge(members.size(), std::numeric_limits<double>::max());
	std::vector<int> parent(members.size(), -1);

	minEdge[0] = 0;
	for (size_t count = 0; count < members.size(); ++count)
	{
		int u = -1;
		for (size_t i = 0; i < members.size(); ++i)
		{
			if (!inMST[i] && (u == -1 || minEdge[i] < minEdge[u]))
				u = i;
		}

		if (u == -1 || minEdge[u] == std::numeric_limits<double>::max()) break;

		inMST[u] = true;
		if (parent[u] != -1)
		{
			const auto& p1 = planets[members[u]];
			const auto& p2 = planets[members[parent[u]]];
			sf::Vertex q[] =
			{
				sf::Vertex(sf::Vector2f(p1.getx(), p1.gety()), p1.getLife().getCol()),
				sf::Vertex(sf::Vector2f(p2.getx(), p2.gety()), p1.getLife().getCol())
			};
			window.draw(q, 2, sf::Lines);
		}

		for (size_t v = 0; v < members.size(); ++v)
		{
			if (!inMST[v])
			{
				double dist = planets[members[u]].getDist(planets[members[v]]);
				if (dist < minEdge[v])
				{
					minEdge[v] = dist;
					parent[v] = u;
				}
			}
		}
	}
}

void Space::drawBlackHoleDiscs(sf::RenderTarget &window)
{
	for (const auto& planet : planets)
		planet.render_blackhole_disc(window);
}

void Space::drawPlanets(sf::RenderTarget &window)
{
	//DRAWING PLANETS
	// Life rings and civilization connections are drawn by the Life Drawing
	// visualization layer (visualization.cpp), not here.
	for (auto& planet : planets)
	{
		planet.render(window);
	}
}

void Space::drawLifeVisuals(sf::RenderTarget& window, const Planet& p)
{
	lType lt = p.getLife().getTypeEnum();
	if (lt < 1) return;

	sf::Vector2f pos(p.getx(), p.gety());
	float zoom = click_and_drag_handler.get_zoom();

	float indicatorRad = p.getRadius() + 5.0f;

	sf::CircleShape indicator(indicatorRad);
	indicator.setPosition(pos);
	indicator.setOrigin(indicatorRad, indicatorRad);
	indicator.setFillColor(sf::Color(0, 0, 0, 0));
	// Civ identity color only from global civilization on; tribal/earlier
	// life uses a neutral warm ring.
	indicator.setOutlineColor(lt >= 5 ? p.getLife().getCol() : sf::Color(240, 230, 200));

	float thickness = 1.0f;
	if (lt >= 4) thickness = 2.0f;
	if (lt >= 6) thickness = 3.0f;

	indicator.setOutlineThickness(thickness * zoom);
	window.draw(indicator);
}

void Space::drawCivConnections(sf::RenderTarget& window, const Planet& p, bool drawIndicatorsOnColonies)
{
	if (p.getLife().getTypeEnum() < 6) return;

	std::vector<size_t> members;
	for (const auto& planet : planets)
	{
		if (planet.getLife().getId() == p.getLife().getId())
		{
			members.push_back(&planet - &planets[0]);
		}
	}

	renderMST(window, members);

	if (drawIndicatorsOnColonies)
	{
		for (size_t idx : members)
		{
			if (&planets[idx] != &p)
				drawLifeVisuals(window, planets[idx]);
		}
	}
}

void Space::drawEffects(sf::RenderTarget &window)
{

	//EXPLOSIONS
	int inc = 1;
	if (timestep == 0) inc = 0;

	for(size_t i = 0; i < explosions.size(); )
	{
		explosions[i].move(timestep);

		if (explosions[i].getAge(inc) < explosions[i].maxLifeTime()) 
		{
			explosions[i].render(window);
			i++;
		}
		else
		{
			removeExplosion(i);
		}
	}

	//STARSHINE FADES
	for (size_t i = 0; i < starshine_fades.size(); )
	{
		starshine_fades[i].move(timestep);
		if (starshine_fades[i].getAge(inc) < starshine_fades[i].maxLifeTime())
		{
			starshine_fades[i].render(window);
			i++;
		}
		else
		{
			removeStarshineFade(i);
		}
	}
	
	//DUST (Moved to drawDust)
	//particles->render_all(window);

	//TRAILS
	for(size_t i = 0; i < trail.size(); )
	{
		trail[i].move(timestep);
		if (trail[i].getAge(inc) < trail[i].maxLifeTime() && !trail[i].killMe())
		{
			trail[i].render(window, click_and_drag_handler.get_zoom());
			i++;
		}
		else
		{
			removeTrail(i);
		}
	}

	drawMissiles(window);

    if (ship.isExist())
    {
        ship.renderProjectiles(window);
        ship.renderTug(window, *this);
        ship.renderCharge(window);
        ship.renderTrajectory(window, click_and_drag_handler.get_zoom());
    }

}

void Space::drawDust(sf::RenderTarget &window)
{
    particles->render_all(window);
}

void Space::drawMissiles(sf::RenderTarget& window)
{
	for (const auto& m : missiles)
	{
		sf::CircleShape shape(2.0f);
		shape.setOrigin(2.0f, 2.0f);
		shape.setPosition(m.pos);
		shape.setFillColor(m.color);
		window.draw(shape);

		// Small glow/trail
		render_shine(window, m.pos, m.color, 6.0f);
		
		// Add some smoke trail occasionally
		if (iteration % 5 == 0)
		{
			// Need non-const access or just use addSmoke which is non-const
		}
	}
}

double Space::thermalEnergyAtPosition(sf::Vector2f pos)
{
	if (!config.heat_enabled) return 0.0;

	double tEnergyFromOutside = 0;

	for (const auto& planet : planets)
	{
		if (planet.emitsHeat())
		{
			double dist = sqrt((planet.getPosition().x - pos.x)*(planet.getPosition().x - pos.x) + (planet.getPosition().y - pos.y) * (planet.getPosition().y - pos.y));
			tEnergyFromOutside += planet.giveThermalEnergy(1)/ std::max(dist, 1.0);
		}
	}

	return tEnergyFromOutside;
}

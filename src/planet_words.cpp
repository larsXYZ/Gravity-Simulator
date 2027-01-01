#include "planet_words.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <numeric>

#include "composition.h"

// Kept close to Planet-Lab's words.js, also in order and names: a word changed there can be found here.
namespace PlanetWords
{
namespace
{
using C = Composition;

constexpr const char* PART_WORDS[C::PARTS] = { "rock", "iron", "water", "carbon", "gas", "gold", "gems", "isotopes", "methane", "sulphur" };
constexpr const char* GAS_WORDS[C::AIRS] = { "nitrogen", "carbon dioxide", "oxygen", "methane", "hydrogen" };
constexpr const char* LEVEL_WORDS[] = { "", "Single celled", "Multicellular", "Large multicellular" };
constexpr const char* PLACE_WORDS[PLACES] = { "in the ground", "in the ocean", "under the ice", "on land", "in the atmosphere" };
constexpr const char* FORM_WORDS[FORMS] = { "Carbon-based", "Methane-based", "Sulphur-based", "Exotic" };
constexpr Place PLACE_ORDER[PLACES] = { LAND, OCEAN, UNDER_ICE, SKY, GROUND }; // among equals

// Where people of each form live as they like, compared with a middle temperature (K): from so much colder it is
// cold for them, from the next two hot and too hot. air: kPa they need outside, below 0 for none.
struct Comfort { double middle, cold, warm, hot, air; };
constexpr Comfort COMFORT[FORMS] = { { 273.15, 28, 45, 67, 3 }, { 95, 15, 17, 27, 3 }, { 400, 45, 80, 130, 0.05 }, { 400, 260, 200, 380, -1 } };

// How many of the limits the value has passed. A limit passed before must be left by 10% to count as not passed.
int level(std::optional<int>& memory, double value, std::initializer_list<double> limits)
{
	int n = 0, i = 0;
	for (const double limit : limits)
	{
		if (value > limit * (!memory ? 1.0 : *memory > i ? 0.9 : 1.1))
			n = i + 1;
		++i;
	}
	memory = n;
	return n;
}

// Largest first; two swap places only when the later one is 10% larger
template <size_t N>
const std::vector<int>& ordered(std::vector<int>& order, const std::array<double, N>& values)
{
	if (order.empty())
	{
		order.resize(N);
		std::iota(order.begin(), order.end(), 0);
		std::stable_sort(order.begin(), order.end(), [&values](int a, int b) { return values[a] > values[b]; });
	}
	for (size_t pass = 0; pass < N; ++pass)
		for (size_t k = 1; k < N; ++k)
			if (values[order[k]] > 1.1 * values[order[k - 1]])
				std::swap(order[k], order[k - 1]);
	return order;
}

// The number to show: stays until the true one is more than "by" away
double held(std::optional<Held>& memory, double value, double by, double (*rounded)(double))
{
	if (!memory || std::abs(value - memory->value) > by)
		memory = Held{ value, rounded(value) };
	return memory->shown;
}

// As Math.round: halves go up
double whole(double v) { return std::floor(v + 0.5); }

std::string fixed(double v, int decimals)
{
	char text[32];
	std::snprintf(text, sizeof text, "%.*f", decimals, v);
	return text;
}

std::string capital(std::string text)
{
	if (!text.empty() && text[0] >= 'a' && text[0] <= 'z')
		text[0] = static_cast<char>(text[0] - 'a' + 'A');
	return text;
}

std::string joined(const std::vector<std::string>& list, const std::string& between)
{
	std::string out;
	for (size_t i = 0; i < list.size(); ++i)
		out += (i ? between : "") + list[i];
	return out;
}

std::string oceanWords(const PlanetState& p, double warmth, Memory& memory, const std::string& surface)
{
	const PlanetRules::ShownSea sea = PlanetRules::shownSea(p);
	if (sea.form == PlanetRules::SeaForm::None)
		return "";
	const std::string name = PlanetRules::SEA_NAMES[sea.sea];
	if (sea.form == PlanetRules::SeaForm::Vapour)
	{
		if (sea.sea == SEA_WATER)
			return warmth > 120 ? "Evaporating" : "Evaporated";
		return "Evaporated " + name;
	}
	if (sea.form == PlanetRules::SeaForm::Frozen)
		return "Frozen " + name;
	if (sea.sea == SEA_ROCK && surface == "Molten")
		return "";											// the line above has said it
	const PlanetRules::SeaState s = PlanetRules::seaState(p, sea.sea);
	const double cover = held(memory.cover[sea.sea], 100 * s.cover * s.open, 4, [](double v) { return 5 * whole(v / 5); });
	const std::string what = sea.sea >= SEA_SULPHUR ? "Molten " + name : capital(name);
	return what + (cover < 5 ? std::string(", small lakes") : ", covers " + fixed(cover, 0) + "%");
}

std::string surfaceWords(const PlanetState& p, Memory& memory)
{
	if (PlanetRules::isGasWorld(p))
		return "";
	const PlanetRules::SeaState rock = PlanetRules::seaState(p, SEA_ROCK), water = PlanetRules::seaState(p, SEA_WATER);
	if (const int melt = level(memory.melt, rock.open + rock.vapour, { 0.05, 0.9 }))
		return melt == 2 ? "Molten" : "Partly molten";
	const bool cold = !level(memory.warm, p.surface, { 253 });
	const int poles = level(memory.poles, water.cover * (1 - water.vapour) > 0.1 ? water.frozen / std::max(1e-6, 1 - water.vapour) : 0, { 0.04, 0.5 });
	const double wet = water.cover * (1 - water.vapour);
	const bool drowned = level(memory.drowned, wet / (1 - wet + 1e-6), { 99 }) > 0;	// compared with the land: too little is left for life on it
	constexpr const char* ICE[] = { "", ", ice at the poles", ", sea mostly frozen" };
	std::string text = level(memory.glowing, p.surface, { 900 }) ? "Solid, glowing" : cold ? "Frozen" : std::string(drowned ? "Under water" : "Solid") + ICE[poles];
	if (level(memory.cracks, PlanetRules::cracksOf(p), { 0.15 }))
		text += ", glowing cracks";
	return text;
}
}

std::string amount(double v) { return v < 0.1 ? fixed(v, 2) : v < 10 ? fixed(v, 1) : fixed(whole(v), 0); }

const char* partWord(Composition::Part part) { return PART_WORDS[part]; }

// "Rock and iron, a little water": at most four ingredients; gold, gems and isotopes also as traces
std::string madeOf(const PlanetState& p, Memory& memory)
{
	struct Found { int part, n; bool rare, kept; };
	std::vector<Found> found;
	for (const int i : ordered(memory.partOrder, p.made.body))
	{
		const bool rare = i == C::GOLD || i == C::GEMS || i == C::ISOTOPES;
		const double trace = i == C::ISOTOPES ? 0.005 : 0.001;
		// 0 nothing, 1 a trace, 2 a little, 3 some, 4 one of the main things
		const int n = level(memory.part[i], p.made.body[i], { rare ? trace : 0.01, 0.01, 0.08, 0.15 });
		if (n)
			found.push_back({ i, n, rare, false });
	}
	int kept = 0;
	for (Found& f : found)
		if (f.rare && kept < 2) f.kept = true, ++kept;
	for (Found& f : found)
		if (!f.rare && kept < 4) f.kept = true, ++kept;
	std::vector<std::string> main, rest;
	bool isotopes = false;
	for (const Found& f : found)
	{
		if (!f.kept)
			continue;
		if (f.part == C::ISOTOPES && f.n >= 2 && f.n < 4)
			isotopes = true;
		if (f.n == 4)
		{
			main.push_back(PART_WORDS[f.part]);
			continue;
		}
		if (f.part == C::ISOTOPES && f.n >= 2)
			continue;
		rest.push_back(std::string(f.n == 1 ? "a trace of " : f.n == 3 ? "some " : f.part == C::GEMS ? "a few " : "a little ") + PART_WORDS[f.part]);
	}
	if (isotopes)
		rest.push_back("rich in isotopes");
	if (!main.empty())
	{
		std::string first = main.back();
		if (main.size() > 1)
			first = joined({ main.begin(), main.end() - 1 }, ", ") + " and " + first;
		rest.insert(rest.begin(), first);
	}
	return capital(joined(rest, ", "));
}

// "Mostly nitrogen, some oxygen (101 kPa)"
std::string airWords(const PlanetState& p, Memory& memory)
{
	const double total = p.made.pressure();
	if (!level(memory.anyAir, total, { 0.1 }))
		return "";
	std::array<double, C::AIRS> shares{};
	for (int i = 0; i < C::AIRS; ++i)
		shares[i] = p.made.air[i] / total;
	const auto& order = ordered(memory.airOrder, shares);
	const int first = order[0], second = order[1];
	const int top = level(memory.airTop, shares[first], { 0.5, 0.9 }), next = level(memory.airNext, shares[second], { 0.1 });
	std::string text = GAS_WORDS[first];
	if (top == 1)
		text = "mostly " + text + (next ? std::string(", some ") + GAS_WORDS[second] : "");
	else if (top == 0)
		text += std::string(" and ") + GAS_WORDS[second];
	const double kPa = held(memory.pressure, total, total < 10 ? 0.15 : 0.02 * total,
		[](double v) { return v < 10 ? whole(v * 10) / 10 : whole(v); });
	// A space that does not break (UTF-8) keeps the number and its unit together.
	return capital(text) + " (" + fixed(kPa, kPa < 10 ? 1 : 0) + "\xc2\xa0kPa)";
}

std::vector<LifeLine> lifeWords(const PlanetState& p, double warmth, Memory& memory)
{
	const auto limits = PlanetRules::lifeLimits(p, warmth);
	std::vector<LifeLine> found;
	for (const Place i : PLACE_ORDER)
	{
		const int n = level(memory.life[i], p.life[i], { PlanetRules::SINGLE, PlanetRules::MULTI, PlanetRules::LARGE });
		// Clearly losing life: the place can hold less than 60% of what is there
		const bool dying = level(memory.dying[i], n ? 1 - limits[i] / std::max(p.life[i], 1e-6) : 0, { 0.4 }) > 0;
		const bool dormant = dying && i == GROUND && PlanetRules::canSleep(p);
		if (p.mass < ASTEROID_LIMIT)
		{
			if (n && i == GROUND)	// what else a file or the editor put there soon withers
				found.push_back({ i, n, false, true, std::string("Dormant life, ") + PLACE_WORDS[i] });
		}
		else if (n)
			found.push_back({ i, n, dying && !dormant, dormant, std::string(LEVEL_WORDS[n]) + ", " + PLACE_WORDS[i] + (dormant ? ", dormant" : dying ? ", dying out" : "") });
	}
	std::stable_sort(found.begin(), found.end(), [](const LifeLine& a, const LifeLine& b) { return a.level > b.level; });
	return found;
}

std::string lifeText(const std::vector<LifeLine>& lines, lType stage)
{
	std::vector<std::string> text;
	switch (stage)
	{
	case INTELLIGENT_TRIBAL: text.push_back("Tribal communities, on land"); break;
	case INTELLIGENT_GLOBAL: text.push_back("Global civilization, on land"); break;
	case INTELLIGENT_INTERPLANETARY: text.push_back("Interplanetary civilization"); break;
	case COLONY: text.push_back("Colony"); break;
	default: break;
	}
	const bool people = !text.empty();
	for (const LifeLine& line : lines)
		if (!people || line.place != LAND)
			text.push_back(line.text);
	return joined(text, "\n");
}

std::string lifeIs(const PlanetState& p, const std::vector<LifeLine>& lines, double warmth, Memory& memory)
{
	if (lines.empty() || lines.front().dormant)
		return "";
	const Place place = lines.front().place;
	if (memory.judged != place)
	{
		memory.judged = place;
		memory.losing = memory.room = memory.living = std::nullopt;
	}
	const double here = std::max(p.life[place], 1e-6), limit = PlanetRules::lifeLimits(p, warmth)[place];
	// More than the place can hold any longer: what is left counts. Else: what it can hold.
	const bool losing = level(memory.losing, 1 - limit / here, { 0.2 }) > 0;
	const bool room = level(memory.room, 1 - here / std::max(limit, 1e-6), { 0.3 }) > 0;
	const int living = level(memory.living, (losing ? here : limit) / PlanetRules::lifeMost(p.form, place), { 0.15, 0.4, 0.75 });
	if (losing)
		return living ? "struggling" : "barely hanging on";
	if (room)
		return "growing";
	constexpr const char* WORDS[] = { "barely hanging on", "struggling", "doing well", "flourishing" };
	return WORDS[living];
}

std::string peoplePlace(const PlanetState& p, double warmth, lType stage, Memory& memory)
{
	if (PlanetRules::isGasWorld(p))
		return "in shelters floating among the clouds";
	// Where the land lives they are its people, with the same sea and the same weather to like.
	const Form form = p.life[LAND] >= PlanetRules::SINGLE ? p.form : CARBON_LIFE;
	const Comfort& likes = COMFORT[form];
	const PlanetRules::SeaState water = PlanetRules::seaState(p, PlanetRules::seaOf(form) < 0 ? SEA_WATER : PlanetRules::seaOf(form));
	const double warmer = p.surface - likes.middle, wet = water.cover * (1 - water.vapour);
	const bool lava = level(memory.lava, PlanetRules::seaState(p, SEA_ROCK).open, { 0.05 }) > 0;
	const int heat = level(memory.heat, warmer, { likes.warm, likes.hot });
	const bool cold = level(memory.cold, -warmer, { likes.cold }) > 0;
	const int air = level(memory.air, p.made.pressure(), { likes.air, 250 });	// kPa
	const bool ice = level(memory.ice, water.vapour < 1 ? water.frozen / (1 - water.vapour) : 0, { 0.5 }) > 0;
	const int sea = level(memory.sea, wet / (1 - wet + 1e-6), { 0.05, 0.5, 3, 32 });	// compared with the land; at the last no island is left

	const bool outside = !lava && heat < 2 && !cold && air > 0 && !(sea == 4 && ice);
	if (!outside && stage == INTELLIGENT_TRIBAL)
		return "hiding in caves";
	if (lava) return "in sealed shelters above the lava";
	if (heat == 2) return "deep underground, away from the heat";
	if (air == 0) return "in sealed shelters with hardly any air outside";
	if (!outside) return sea >= 2 ? "in heated shelters on the ice" : "in heated shelters on frozen ground";
	if (sea == 4) return "in floating towns on a sea without land";
	if (!(warmth > 0)) return "under a sky that is always dark";
	if (air == 2) return "under a thick, heavy sky";
	if (ice && sea > 0) return "near the ice";
	if (heat == 1) return "in shady places on hot ground";
	constexpr const char* LAND_AND_SEA[] = { "on dry plains", "on wide plains between small seas", "by the shore", "on islands in a wide sea" };
	return LAND_AND_SEA[sea];
}

Info info(const PlanetState& p, WorldClass kind, Memory& memory, double warmth, lType stage)
{
	Info out;
	out.about = shownText(kind, p.mass);
	out.celsius = held(memory.celsius, p.surface - 273.15, 1, whole);
	const std::string surface = surfaceWords(p, memory);
	const double field = PlanetRules::fieldOf(p);
	out.top = { { "Type", shownName(kind, p.mass, p.made) }, { "Radius", amount(PlanetRules::radiusOf(p)) }, { "Mass", amount(p.mass) },
		{ "Temperature", fixed(out.celsius, 0) + "°C" }, { "Made of", madeOf(p, memory) } };
	const auto add = [&out](const char* label, std::string value) {
		if (!value.empty())
			out.bottom.push_back({ label, std::move(value) });
	};
	add("Surface", surface);
	add("Ocean", oceanWords(p, warmth, memory, surface));
	constexpr const char* CORE[] = { "Solid", "Partly molten", "Molten" };
	const int core = level(memory.core, PlanetRules::coreMolten(p), { 0.15, 0.8 });
	const bool lava = !surface.empty() && memory.melt.value_or(0) > 0;	// rock melts long before a core does
	if (!isGasCloud(p.mass, p.made)) // a cloud has none
		add("Core", core == 0 && lava ? "Solid, not hot enough to melt" : CORE[core]);
	constexpr const char* FIELD[] = { "None", "Weak", "Strong" };
	add("Magnetic field", FIELD[level(memory.field, field, { PlanetRules::FIELD_WEAK, PlanetRules::FIELD_STRONG })]);
	add("Air", airWords(p, memory));
	constexpr const char* CLOUDS[] = { "", "A few", "Many", "Hardly a gap" };
	add("Clouds", CLOUDS[level(memory.clouds, PlanetRules::cloudsOf(p).cover, { 0.05, 0.4, 0.85 })]);
	const std::vector<LifeLine> life = lifeWords(p, warmth, memory);
	add("Life", lifeText(life, stage));
	add("Kind of life", life.empty() ? "" : FORM_WORDS[p.form]);
	// Beside people it is read as how life on their land gets on, so it is about that or left out.
	std::vector<LifeLine> told = life;
	if (stage >= INTELLIGENT_TRIBAL)
		std::erase_if(told, [](const LifeLine& line) { return line.place != LAND; });
	add("Life is", lifeIs(p, told, warmth, memory));
	return out;
}
}

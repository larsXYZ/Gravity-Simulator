#include "composition.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <initializer_list>
#include <numeric>

namespace
{
	using C = Composition;

	constexpr double RECIPE_VARIATION = 0.2;	// each share is up to this part larger or smaller

	// Body: rock, iron, water, carbon, gas, gold, gems, isotopes, methane, sulphur, in percent.
	// Air: N2, CO2, O2, CH4, H2 in percent of a pressure between least and most (kPa), which chance (0 to 1)
	// of these worlds have.
	struct Recipe
	{
		std::array<double, C::PARTS> body;
		std::array<double, C::AIRS> air;
		double least = 0.0, most = 0.0, chance = 0.0;
	};

	// Whatever is rolled from these must stay in its class: see the limits in PlanetRules::kindOf().
	constexpr Recipe EARTH_LIKE	= { { 64.5, 30, 5, 0.1, 0, 0, 0, 0.25, 0, 0.2 }, { 60, 40, 0, 0, 0 }, 40, 250, 1 };	// before life made oxygen
	constexpr Recipe OCEAN		= { { 40, 14.75, 45, 0, 0, 0, 0, 0.25 }, { 70, 30, 0, 0, 0 }, 40, 250, 1 };
	constexpr Recipe ICE		= { { 40, 15, 45 },					{ 92, 0, 0, 8, 0 }, 1, 140, 0.4 };
	constexpr Recipe DESERT		= { { 75.3, 24, 0.5, 0, 0, 0, 0, 0, 0, 0.2 }, { 10, 90, 0, 0, 0 }, 1, 120, 1 };
	constexpr Recipe GREENHOUSE	= { { 68, 32 },						{ 4, 96, 0, 0, 0 }, 300, 500, 1 };
	constexpr Recipe ROCK		= { { 74.8, 25, 0, 0, 0, 0, 0, 0, 0, 0.2 }, { 70, 30, 0, 0, 0 }, 1, 60, 0.3 };
	constexpr Recipe IRON		= { { 30, 70 },						{ 50, 50, 0, 0, 0 }, 1, 60, 0.3 };
	constexpr Recipe CARBON		= { { 35, 15, 10, 40 },				{ 30, 45, 0, 25, 0 }, 1, 120, 0.6 };
	constexpr Recipe DIAMOND	= { { 10, 5, 0, 85 },				{ 30, 45, 0, 25, 0 }, 1, 60, 0.6 };
	constexpr Recipe GOLD		= { { 35, 25, 0, 0, 0, 40 },		{ 70, 30, 0, 0, 0 }, 1, 60, 0.6 };
	constexpr Recipe RUBY		= { { 40, 20, 0, 0, 0, 0, 40 },		{ 70, 30, 0, 0, 0 }, 1, 60, 0.6 };
	constexpr Recipe METHANE	= { { 47, 8, 35, 4, 0, 0, 0, 0, 6 },	{ 95, 0, 0, 5, 0 }, 60, 180, 1 };
	constexpr Recipe SULPHUR	= { { 61.5, 23, 0, 0, 0, 0, 0, 0.5, 0, 15 }, { 30, 70, 0, 0, 0 }, 0.1, 5, 0.6 };
	constexpr Recipe RADIOACTIVE = { { 71, 20, 7, 0, 0, 0, 0, 2 },	{ 85, 15, 0, 0, 0 }, 20, 90, 1 };
	constexpr Recipe GAS_GIANT	= { { 4, 2, 4, 0, 90 },				{ 0, 0, 0, 0.5, 99.5 }, 200, 200, 1 };
	constexpr Recipe ICE_GIANT	= { { 15, 5, 55, 0, 25 },			{ 0, 0, 0, 2, 98 }, 200, 200, 1 };
	constexpr Recipe GAS_DWARF	= { { 35, 15, 10, 0, 40 },			{ 0, 0, 0, 2, 98 }, 200, 200, 1 };
	constexpr Recipe CLOUD		= { { 15, 4, 6, 0, 75 },			{ 0, 0, 0, 0, 0 } };
	constexpr Recipe PROTO_CLOUD = { { 52, 20, 10, 0, 18 },		{ 0, 0, 0, 0, 0 } };
	constexpr Recipe STONY		= { { 80, 20 },						{ 0, 0, 0, 0, 0 } };
	constexpr Recipe METAL		= { { 15, 85 },						{ 0, 0, 0, 0, 0 } };
	constexpr Recipe ICY		= { { 25, 5, 60, 10 },				{ 0, 0, 0, 0, 0 } };	// like a comet
	constexpr Recipe DARK		= { { 40, 10, 10, 40 },				{ 0, 0, 0, 0, 0 } };
	constexpr Recipe STAR_GAS	= { { 0, 0, 0, 0, 100 },			{ 0, 0, 0, 0, 0 } };
	constexpr Recipe STAR_ASH	= { { 45, 30, 10, 14.5, 0, 0, 0, 0.5 }, { 0, 0, 0, 0, 0 } };

	// Share of isotopes where the recipe has none of its own: a trace, in some worlds much more.
	constexpr double ISOTOPES_LEAST = 0.0002, ISOTOPES_MOST = 0.0025;
	constexpr double RICH_CHANCE = 0.03, RICH_LEAST = 0.01, RICH_MOST = 0.04;
	constexpr double CORE_LEAST = 800, CORE_MOST = 7000;	// K, of a new world

	struct Chance { double weight; const Recipe* recipe; };
	using Table = std::initializer_list<Chance>;

	enum Zone { HOT, MILD, COLD, FROZEN };	// methane is liquid or frozen in the last

	// Chances in percent, by zone.
	const Table HEAVY_WORLDS[] = {	// terrestrial
		{ { 55, &DESERT }, { 30, &IRON }, { 10, &CARBON }, { 5, &SULPHUR } },
		{ { 45, &EARTH_LIKE }, { 25, &OCEAN }, { 20, &DESERT }, { 5, &IRON }, { 5, &CARBON } },
		{ { 65, &ICE }, { 15, &ROCK }, { 10, &CARBON }, { 5, &IRON }, { 5, &SULPHUR } },
		{ { 50, &ICE }, { 15, &METHANE }, { 15, &ROCK }, { 10, &CARBON }, { 5, &IRON }, { 5, &SULPHUR } } };
	const Table LIGHT_WORLDS[] = {	// rocky
		{ { 57, &ROCK }, { 30, &IRON }, { 8, &CARBON }, { 5, &SULPHUR } },
		{ { 60, &ROCK }, { 20, &OCEAN }, { 10, &IRON }, { 5, &CARBON }, { 5, &SULPHUR } },
		{ { 65, &ICE }, { 15, &ROCK }, { 10, &CARBON }, { 5, &IRON }, { 5, &SULPHUR } },
		{ { 50, &ICE }, { 15, &METHANE }, { 15, &ROCK }, { 10, &CARBON }, { 5, &IRON }, { 5, &SULPHUR } } };
	const Table WARM_ASTEROIDS = { { 70, &STONY }, { 22, &METAL }, { 8, &DARK } };
	const Table COLD_ASTEROIDS = { { 55, &ICY }, { 25, &STONY }, { 12, &DARK }, { 8, &METAL } };
	const Table LIGHT_GIANTS = { { 70, &ICE_GIANT }, { 30, &GAS_GIANT } };
	const Table HEAVY_GIANTS = { { 10, &ICE_GIANT }, { 90, &GAS_GIANT } };
	constexpr double LIGHT_GIANT_LIMIT = 198.0;

	constexpr double OCEAN_CHANCE = 0.12;	// of a habitable world: without land
	constexpr double DIAMOND_CHANCE = 1.0 / 600.0;
	constexpr double RUBY_CHANCE = 1.0 / 800.0;
	constexpr double GOLD_CHANCE = 1.0 / 1000.0;
	constexpr double RARE_ASTEROID_FACTOR = 0.1;
	constexpr double GOLD_ASH_CHANCE = 1.0 / 3000.0;

	// How dense each ingredient is, compared with rock. Water is the same as ice, sea and steam, so heat alone never
	// changes the size of a world, and isotopes decay to rock. Gas is as dense as Earth's mix (which has none), so
	// that it makes no body larger or smaller: neither gas dwarfs nor the pieces of torn giants and stars.
	constexpr std::array<double, C::PARTS> DENSITIES{ 1, 2.7, 0.65, 0.8, 0 /* see volumeOf */, 3, 1, 1, 0.5, 0.7 };

	// Of everything but gas
	constexpr double solidVolume(const std::array<double, C::PARTS>& shares)
	{
		double volume = 0.0;
		for (size_t i = 0; i < shares.size(); ++i)
			if (i != C::GAS) volume += shares[i] / DENSITIES[i];
		return volume;
	}

	// Sliders of the object editor: amount = RECIPE_MUCH x position ^ RECIPE_CURVE. An unchanged world has amounts of
	// 1 together, so much of one thing is 80% or more of it. The curve gives traces and lakes as much room as whole
	// oceans. Isotopes do all they can as a few percent.
	constexpr double RECIPE_CURVE = 4.0;
	constexpr std::array<double, C::PARTS> RECIPE_MUCH{ 4, 4, 4, 4, 4, 4, 4, 0.1, 4, 4 };
	constexpr double SAME_MIX = 0.002;	// all differences together

	constexpr double earthVolume()
	{
		double total = 0.0;
		for (const double share : EARTH_LIKE.body) total += share;
		return solidVolume(EARTH_LIKE.body) / total;
	}
	constexpr double EARTH_VOLUME = earthVolume();

	double roll(std::default_random_engine& dice, double min = 0.0, double max = 1.0)
	{
		return std::uniform_real_distribution<double>(min, max)(dice);
	}

	template <size_t N>
	double sum(const std::array<double, N>& shares)
	{
		return std::accumulate(shares.begin(), shares.end(), 0.0);
	}

	template <size_t N>
	void toShares(std::array<double, N>& amounts)
	{
		const double total = sum(amounts);
		if (total > 0.0 && std::abs(total - 1.0) > 1e-9) // a saved composition comes back unchanged
			for (double& amount : amounts) amount /= total;
	}

	// Even on a logarithmic scale
	double spread(std::default_random_engine& dice, double least, double most)
	{
		return least * std::pow(most / least, roll(dice));
	}

	C varied(const Recipe& recipe, std::default_random_engine& dice)
	{
		C made{ recipe.body, recipe.air };
		for (double& share : made.body) share *= roll(dice, 1.0 - RECIPE_VARIATION, 1.0 + RECIPE_VARIATION);
		for (double& share : made.air) share *= roll(dice, 1.0 - RECIPE_VARIATION, 1.0 + RECIPE_VARIATION);
		const double isotopes = roll(dice) < RICH_CHANCE ? spread(dice, RICH_LEAST, RICH_MOST) : spread(dice, ISOTOPES_LEAST, ISOTOPES_MOST);
		if (made.body[C::ISOTOPES] == 0.0 && recipe.body[C::GAS] < 100.0)
			made.body[C::ISOTOPES] = isotopes * sum(made.body);
		made.normalize();

		const double shares = sum(made.air), pressure = roll(dice) < recipe.chance ? spread(dice, recipe.least, recipe.most) : 0.0;
		for (double& gas : made.air) gas = shares > 0.0 ? gas / shares * pressure : 0.0;
		return made;
	}

	const Recipe& pick(const Table& table, std::default_random_engine& dice)
	{
		double left = roll(dice, 0.0, 100.0);
		for (const Chance& chance : table)
			if ((left -= chance.weight) < 0.0)
				return *chance.recipe;
		return *std::prev(table.end())->recipe;
	}

	Zone zoneOf(double temp, std::default_random_engine& dice)
	{
		if (temp < 20.0)
			return static_cast<Zone>(std::min(2, static_cast<int>(roll(dice, 0.0, 3.0))));
		return temp > 330.0 ? HOT : temp > 190.0 ? MILD : temp > 115.0 ? COLD : FROZEN;
	}

	struct ClassInfo { const char* name; const char* text; const Recipe* typical; };

	constexpr ClassInfo CLASSES[] = {
		{ "", "", nullptr },
		{ "Asteroid", "A small lump of rock.", &STONY },
		{ "Metal asteroid", "A small lump of metal.", &METAL },
		{ "Icy asteroid", "A small body rich in water.", &ICY },
		{ "Dark asteroid", "A small body rich in carbon.", &DARK },
		{ "Rock world", "Bare ground with almost no air or water.", &ROCK },
		{ "Desert world", "A world with air, but little water.", &DESERT },
		{ "Earth-like", "A world with water, air and the light of a star.", &EARTH_LIKE },
		{ "Super-Earth", "A heavy world with water, air and the light of a star.", &EARTH_LIKE },
		{ "Ocean world", "A world of deep water, without any land.", &OCEAN },
		{ "Ice world", "A world too cold or too dark to keep all its seas open.", &ICE },
		{ "Steam world", "A world whose seas turn to steam.", &OCEAN },
		{ "Iron world", "A dense world made mostly of metal.", &IRON },
		{ "Lava world", "A world hot enough to melt rock.", &ROCK },
		{ "Greenhouse world", "A hot world under a thick blanket of air.", &GREENHOUSE },
		{ "Carbon world", "A world rich in carbon.", &CARBON },
		{ "Methane world", "A freezing world rich in methane.", &METHANE },
		{ "Sulphur world", "A world rich in sulphur.", &SULPHUR },
		{ "Radioactive world", "A world warmed more by its core than by any star.", &RADIOACTIVE },
		{ "Mega-Earth", "A world as heavy as a giant, but not made of gas.", &EARTH_LIKE },
		{ "Gas dwarf", "A world wrapped in a deep layer of gas.", &GAS_DWARF },
		{ "Neptune-like", "A giant with a deep layer of water under its gas.", &ICE_GIANT },
		{ "Jupiter-like", "A giant ball of gas without solid ground.", &GAS_GIANT },
		{ "Hot giant", "A giant heated until its clouds glow.", &GAS_GIANT },
		{ "Super-Jupiter", "A giant much heavier than most.", &GAS_GIANT },
		{ "Diamond world", "A world made mostly of diamond.", &DIAMOND },
		{ "Gold world", "A world rich in gold.", &GOLD },
		{ "Ruby world", "A world rich in rubies.", &RUBY },
	};
	static_assert(std::size(CLASSES) == static_cast<size_t>(WorldClass::Count));

	// Kinds that bodies below ASTEROID_LIMIT can have as well: those are no worlds.
	struct SmallInfo { WorldClass kind; const char* name; const char* text; };
	constexpr SmallInfo SMALL[] = {
		{ WorldClass::Lava, "Molten asteroid", "A small lump hot enough to melt rock." },
		{ WorldClass::GasDwarf, "Gas cloud", "A thin cloud, too light to pull itself together." },
		{ WorldClass::Diamond, "Diamond asteroid", "A small lump of diamond." },
		{ WorldClass::Gold, "Gold asteroid", "A small body rich in gold." },
		{ WorldClass::Ruby, "Ruby asteroid", "A small body rich in rubies." },
	};

	const SmallInfo* smallInfo(WorldClass kind, double mass)
	{
		const auto found = std::find_if(std::begin(SMALL), std::end(SMALL), [kind](const SmallInfo& small) { return small.kind == kind; });
		return mass < ASTEROID_LIMIT && found != std::end(SMALL) ? found : nullptr;
	}

	C typical(const Recipe& recipe)
	{
		C made{ recipe.body, recipe.air };
		if (made.body[C::ISOTOPES] == 0.0 && made.body[C::GAS] < 100.0)
			made.body[C::ISOTOPES] = 0.25;
		made.normalize();
		for (double& gas : made.air) gas *= std::sqrt(recipe.least * recipe.most) / 100.0;
		return made;
	}

	const ClassInfo& info(WorldClass worldClass)
	{
		return CLASSES[static_cast<size_t>(worldClass)];
	}
}

bool Composition::known() const noexcept
{
	return std::any_of(body.begin(), body.end(), [](double share) { return share > 0.0; });
}

void Composition::normalize() noexcept
{
	toShares(body);
}

Composition chooseComposition(BodyType type, double mass, double placeTemp, std::default_random_engine& dice, bool rareAllowed)
{
	switch (type)
	{
	case BROWNDWARF: case STAR:
		return typical(STAR_GAS);
	case WHITEDWARF: case NEUTRONSTAR: case BLACKHOLE:
		return {};
	case GASGIANT:
		return varied(pick(mass < LIGHT_GIANT_LIMIT ? LIGHT_GIANTS : HEAVY_GIANTS, dice), dice);
	default:
		break;
	}

	const bool asteroid = mass < ASTEROID_LIMIT;
	if (rareAllowed)
	{
		double left = roll(dice) / (asteroid ? RARE_ASTEROID_FACTOR : 1.0);
		if ((left -= DIAMOND_CHANCE) < 0.0) return varied(DIAMOND, dice);
		if ((left -= RUBY_CHANCE) < 0.0) return varied(RUBY, dice);
		if ((left -= GOLD_CHANCE) < 0.0) return varied(GOLD, dice);
	}
	const Zone zone = zoneOf(placeTemp, dice);
	if (asteroid)
		return varied(pick(zone >= COLD ? COLD_ASTEROIDS : WARM_ASTEROIDS, dice), dice);
	return varied(pick((type == TERRESTRIAL ? HEAVY_WORLDS : LIGHT_WORLDS)[zone], dice), dice);
}

Composition chooseHabitableComposition(std::default_random_engine& dice)
{
	return varied(roll(dice) < OCEAN_CHANCE ? OCEAN : EARTH_LIKE, dice);
}

Composition defaultComposition(BodyType type, double mass, double temp, bool alive, int id)
{
	std::default_random_engine dice(static_cast<uint32_t>(id) * 2654435761u + 1u);
	if ((type == TERRESTRIAL && temp >= 250.0 && temp <= 350.0) || alive)
		return varied(EARTH_LIKE, dice);
	return chooseComposition(type, mass, temp, dice, false);
}

Composition starAsh(std::default_random_engine& dice)
{
	return varied(roll(dice) < GOLD_ASH_CHANCE ? GOLD : STAR_ASH, dice);
}

Composition cloudComposition()
{
	return typical(CLOUD);
}

Composition protoCloudComposition()
{
	return typical(PROTO_CLOUD);
}

Composition typicalComposition(WorldClass worldClass)
{
	return worldClass == WorldClass::None ? Composition{} : typical(*info(worldClass).typical);
}

std::optional<WorldClass> madeOfKind(const Composition& made, WorldClass kind)
{
	for (const WorldClass listed : MADE_OF_KINDS)
	{
		const Composition like = typicalComposition(listed);
		double difference = 0.0;
		for (size_t i = 0; i < made.body.size(); ++i)
			difference += std::abs(made.body[i] - like.body[i]);
		if (difference < SAME_MIX)
			return listed;
	}
	if (kind == WorldClass::SuperEarth)
		return WorldClass::EarthLike;
	if (std::find(MADE_OF_KINDS.begin(), MADE_OF_KINDS.end(), kind) != MADE_OF_KINDS.end())
		return kind;
	return std::nullopt;
}

double recipeAmount(Composition::Part part, double position) noexcept
{
	return RECIPE_MUCH[part] * std::pow(std::clamp(position, 0.0, 1.0), RECIPE_CURVE);
}

double recipePosition(Composition::Part part, double amount) noexcept
{
	return std::min(1.0, std::pow(std::max(amount, 0.0) / RECIPE_MUCH[part], 1.0 / RECIPE_CURVE));
}

void setRecipeAmount(Composition& made, double& total, Composition::Part part, double amount) noexcept
{
	auto amounts = made.body;
	for (double& other : amounts) other *= total;
	amounts[part] = amount;
	total = sum(amounts);
	if (total > 0.0)
		for (size_t i = 0; i < amounts.size(); ++i) made.body[i] = amounts[i] / total;
}

double chooseCore(const Composition& made, double mass, double placeTemp, std::default_random_engine& dice)
{
	const double heat = spread(dice, CORE_LEAST, CORE_MOST);
	return mass < ASTEROID_LIMIT ? placeTemp : made.body[C::GAS] >= GAS_WORLD ? CORE_MOST : std::max(heat, placeTemp);
}

Composition mixed(const Composition& a, double massA, const Composition& b, double massB)
{
	if (!b.known()) return a;
	if (!a.known()) return b;

	Composition result = a;
	for (size_t i = 0; i < result.body.size(); ++i)
		result.body[i] = (a.body[i] * massA + b.body[i] * massB) / (massA + massB);
	return result;
}

Composition takeOuter(Composition& from, double mass, double taken)
{
	Composition part = from;
	part.air = {};
	if (taken >= mass)
		return part;

	double left = taken;
	std::array<double, C::PARTS> amounts{};	// taken
	for (const auto layer : { C::GAS, C::METHANE, C::WATER })
	{
		amounts[layer] = std::min(left, from.body[layer] * mass);
		left -= amounts[layer];
	}
	const auto solids = { C::ROCK, C::IRON, C::CARBON, C::GOLD, C::GEMS, C::ISOTOPES, C::SULPHUR };
	double rest = 0.0;
	for (const auto solid : solids)
		rest += from.body[solid] * mass;
	if (left > 0.0 && rest > 0.0)
		for (const auto solid : solids)
			amounts[solid] = from.body[solid] * mass * std::min(left / rest, 1.0);

	for (size_t i = 0; i < amounts.size(); ++i)
	{
		from.body[i] = std::max(0.0, from.body[i] * mass - amounts[i]) / (mass - taken);
		part.body[i] = amounts[i] / taken;
	}
	return part;
}

Composition piece(const Composition& whole, int index, int count)
{
	const auto layers = { C::IRON, C::ROCK, C::WATER, C::METHANE, C::GAS };
	double layered = 0.0;
	for (const auto layer : layers)
		layered += whole.body[layer];

	Composition result = whole;
	result.air = {};
	const double from = layered * index / count, to = layered * (index + 1) / count;
	double start = 0.0;
	for (const auto layer : layers)
	{
		const double end = start + whole.body[layer];
		const double inside = std::max(0.0, std::min(to, end) - std::max(from, start));
		result.body[layer] = 0.5 * whole.body[layer] + 0.5 * inside * count;
		start = end;
	}
	return result;
}

double volumeOf(const Composition& made) noexcept
{
	return solidVolume(made.body) + made.body[C::GAS] * EARTH_VOLUME;
}

double worldDensity(const Composition& made) noexcept
{
	const double volume = volumeOf(made);
	return volume > 0.0 ? EARTH_DENSITY * std::cbrt(EARTH_VOLUME / volume) : EARTH_DENSITY;
}

double smallDensity(double mass, const Composition& made) noexcept
{
	return isGasCloud(mass, made) ? EARTH_DENSITY / CLOUD_SIZE : worldDensity(made);
}

bool isGasRich(double mass, const Composition& made) noexcept
{
	return made.known() ? made.body[C::GAS] >= GAS_WORLD : mass >= TERRESTRIALLIMIT;
}

bool isGasCloud(double mass, const Composition& made) noexcept
{
	return mass < ASTEROID_LIMIT && isGasRich(mass, made);
}

BodyType typeOf(double mass, const Composition& made, BodyType before, bool fuelLeft, bool shedding) noexcept
{
	const bool gas = isGasRich(mass, made);
	if (gas || before == STAR || (before == BROWNDWARF && fuelLeft)) // what burns goes on burning
	{
		if (mass >= GASGIANTLIMIT) return STAR;
		if (mass >= BROWNDWARFLIMIT && fuelLeft) return BROWNDWARF;
	}
	// What was a giant or more stays a giant until tides strip it; the pieces of a torn one are none.
	const bool wasGiant = before == GASGIANT || before == BROWNDWARF || before == STAR;
	if (gas && (mass >= TERRESTRIALLIMIT || (wasGiant && mass >= ASTEROID_LIMIT && !shedding))) return GASGIANT;
	if (mass >= GASGIANTLIMIT) return WHITEDWARF;
	return mass < ROCKYLIMIT ? ROCKY : TERRESTRIAL;
}

const char* className(WorldClass worldClass)
{
	return info(worldClass).name;
}

const char* classText(WorldClass worldClass)
{
	return info(worldClass).text;
}

const char* shownName(WorldClass worldClass, double mass, const Composition& made)
{
	const SmallInfo* small = smallInfo(worldClass, mass);
	if (!small)
		return className(worldClass);
	// A cloud is named by what most of it is.
	return worldClass == WorldClass::GasDwarf && made.body[Composition::GAS] < GAS_CLOUD_GAS ? "Dust cloud" : small->name;
}

const char* shownText(WorldClass worldClass, double mass)
{
	const SmallInfo* small = smallInfo(worldClass, mass);
	return small ? small->text : classText(worldClass);
}

std::optional<WorldClass> classFromName(const std::string& name)
{
	const auto same = [](char a, char b) {
		return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
	};
	for (size_t i = 1; i < std::size(CLASSES); ++i)
	{
		const std::string other = CLASSES[i].name;
		if (std::equal(name.begin(), name.end(), other.begin(), other.end(), same))
			return static_cast<WorldClass>(i);
	}
	return std::nullopt;
}

bool isSuperRare(WorldClass worldClass)
{
	return worldClass == WorldClass::Diamond || worldClass == WorldClass::Gold || worldClass == WorldClass::Ruby;
}

sf::Color compositionColor(const Composition& composition, double temp)
{
	struct Rgb { double r, g, b; };
	const auto blend = [](Rgb a, Rgb b, double t) {
		return Rgb{ a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t };
	};
	const auto ramp = [](double from, double to, double value) {
		const double t = std::clamp((value - from) / (to - from), 0.0, 1.0);
		return t * t * (3.0 - 2.0 * t);
	};
	const auto& body = composition.body;

	// Ground. Treasure shows more than its share.
	const Rgb carbonColor = blend({ 84, 78, 92 }, { 200, 240, 255 }, ramp(0.55, 0.65, body[C::CARBON]));
	constexpr double TREASURE = 5.0;
	const std::pair<double, Rgb> grounds[] = {
		{ body[C::ROCK], { 130, 108, 95 } }, { body[C::IRON], { 112, 98, 104 } }, { body[C::CARBON], carbonColor },
		{ TREASURE * body[C::SULPHUR], { 228, 205, 84 } }, { TREASURE * body[C::GOLD], { 255, 200, 60 } }, { TREASURE * body[C::GEMS], { 200, 40, 80 } } };
	Rgb color{ 130, 108, 95 };
	double total = 0.0;
	for (const auto& [weight, ground] : grounds)
		if (weight > 0.0)
		{
			total += weight;
			color = blend(color, ground, weight / total);
		}

	// Water lies on top, so a little covers a lot. The same for gas.
	const double water = body[C::WATER], gas = body[C::GAS];
	const Rgb sea = blend(blend({ 205, 225, 240 }, { 48, 105, 175 }, ramp(258, 288, temp)), { 225, 228, 230 }, ramp(358, 388, temp));
	color = blend(color, sea, water / (water + 0.06));
	const double methane = body[C::METHANE];
	color = blend(color, blend({ 196, 226, 216 }, { 52, 158, 152 }, ramp(85, 102, temp)), (1.0 - ramp(107, 117, temp)) * methane / (methane + 0.06));
	if (gas > 0.0)
		color = blend(color, blend({ 200, 170, 130 }, { 110, 185, 195 }, ramp(0.3, 0.7, water / (water + gas))), gas / (gas + 0.05));

	const auto channel = [](double v) { return static_cast<sf::Uint8>(std::clamp(std::lround(v), 0L, 255L)); };
	return { channel(color.r), channel(color.g), channel(color.b) };
}

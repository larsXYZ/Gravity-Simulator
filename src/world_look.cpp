#include "world_look.h"

#include <algorithm>
#include <cmath>
#include "HeatSim.h"
#include "shape_batch.h"
#include "test_mode.h"

namespace
{
	using C = Composition;
	using PlanetRules::SeaState;

	// Colours are mixed many times for every world in every picture, so only the results are rounded.
	struct Rgb
	{
		float r, g, b;
		constexpr Rgb(float r, float g, float b) : r(r), g(g), b(b) {}
		Rgb(sf::Color c) : r(c.r), g(c.g), b(c.b) {}
		operator sf::Color() const
		{
			const auto channel = [](float v) { return static_cast<sf::Uint8>(std::clamp(v, 0.0f, 255.0f) + 0.5f); };
			return { channel(r), channel(g), channel(b) };
		}
	};
	Rgb mix(Rgb a, Rgb b, double amount)
	{
		const auto t = static_cast<float>(amount);
		return { a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t };
	}
	Rgb scaled(Rgb c, double factor, double add = 0.0)
	{
		const auto f = static_cast<float>(factor), a = static_cast<float>(add);
		return { c.r * f + a, c.g * f + a, c.b * f + a };
	}

	constexpr Rgb ROCK(130, 108, 95), IRON(112, 98, 104), SOOT(84, 78, 92), DIAMOND(200, 240, 255), GOLD(255, 200, 60), GEMS(200, 40, 80);
	constexpr Rgb DUSTY(186, 116, 76);
	constexpr Rgb GAS(200, 170, 130), WET_GAS(110, 185, 195);
	constexpr Rgb SAND(218, 188, 140);
	constexpr Rgb WATER(44, 104, 178), METHANE(52, 158, 152), SULPHUR(226, 122, 30), GOLD_SEA(255, 204, 64), IRON_SEA(250, 184, 133);
	constexpr Rgb WATER_ICE(214, 230, 242), SOOTY_ICE(196, 148, 98), METHANE_ICE(196, 226, 216), SULPHUR_ICE(226, 208, 112);
	constexpr Rgb AIR_COLORS[C::AIRS] = { { 120, 165, 235 }, { 226, 186, 110 }, { 90, 170, 255 }, { 232, 142, 58 }, { 205, 195, 175 } };
	constexpr double AIR_WEIGHTS[C::AIRS] = { 1.0, 1.0, 1.6, 9.0, 0.7 }; // coloured gases show more
	constexpr Rgb STEAM(235, 238, 242);
	constexpr double MELTING = 1200.0;	// K, below this no rock or metal is liquid

	// The colour of life on land by the light in which it grew up, up to this temperature of the star.
	struct LandColor { double upTo; Rgb color; };
	constexpr LandColor LAND_COLORS[] = {
		{ 1000.0, { 180, 190, 160 } },	// no star
		{ 2900.0, { 120, 48, 150 } },	// red dwarf
		{ 3400.0, { 150, 150, 20 } },	// warmer red dwarf
		{ 6500.0, { 52, 150, 62 } },	// orange and yellow
		{ 1e300, { 250, 52, 65 } } };	// blue-white
	// Other forms of life than carbon-based have one colour each, whatever the light.
	constexpr Rgb FORM_COLORS[FORMS] = { { 0, 0, 0 }, { 240, 140, 50 }, { 235, 100, 175 }, { 20, 195, 170 } };
	constexpr double LAND_BLEND = 300.0;	// K, from one colour to the next

	constexpr double MATTE = 0.77;	// brighter colours would glow, see bright_extract.frag
	constexpr double FLOOR_HIDDEN = 0.03, FLOOR_SHOWN = 0.1;	// part of the disc: no sand at the shore of a sea that rises and falls a little
	constexpr double FLOOR_SAND = 0.35, FLOOR_OWN = 0.6;	// this much of the ground's colour not from rock: still sand, its own shade
	constexpr double FLOOR_PALER = 0.3, FLOOR_DARKER = 0.65, FLOOR_APART = 90.0;	// the last: of red, green and blue together
	constexpr double ALL_SEA = 0.97;	// from this cover no island is left

	constexpr double CLOUDS_FROM = 0.02, CLOUDS_FULL = 0.06;	// of the sky: no lonely dots
	constexpr double CLOUDS_MOST = 0.86;	// of the disc: a few gaps stay, or a closed sky looks like bare grey ground
	constexpr double CLOUD_OPACITY = 0.8;	// coasts and the colour of life show through
	constexpr double CLOUD_TINT = 0.5;		// how much of the colour of their gas they have, if not of water
	constexpr double CLOUD_TURN_TIME = 210 * PlanetRules::SECOND;	// once around the pole
	constexpr int CLOUD_WAVES = 4;	// fewer than the seas: cheaper to draw
	constexpr double CLOUD_FINE = 2.6, CLOUD_STRETCH = 3.4;	// as in body.frag: finer than the seas, and longer along the wind than wide

	constexpr double BAND_UNEVEN = 0.6;	// how much the widths of the bands of a giant differ
	constexpr double BAND_TURN_TIME = 120 * PlanetRules::SECOND;	// once around the pole

	constexpr double LUMPY_FULL = 0.3;		// mass; heavier bodies are rounder, up to ASTEROID_LIMIT
	constexpr double LUMPY_FROM_PX = 2.0, LUMPY_FULL_PX = 5.0;	// radius on the screen
	constexpr double WAVE_HEIGHTS[Outline::WAVES] = { 0.13, 0.065, 0.045, 0.03 };	// two waves around: longer than wide
	constexpr double TURN_TIME = 60 * PlanetRules::SECOND;	// for one turn at the fastest, up to twice that; half of them turn the other way
	constexpr double SPECKS_FROM_PX = 5.0, SPECKS_FULL_PX = 7.0;
	constexpr double SPECK_TINT = 0.4;	// a tint of the ground, to be found at a second look
	constexpr double SPECKS_ICE_SOME = 0.3, SPECKS_ICE_MUCH = 0.7;	// part of the disc under ice: from here fainter, and none

	Rgb landColor(Form form, double light)
	{
		if (form != CARBON_LIFE)
			return FORM_COLORS[form];
		for (std::size_t i = 0; i + 1 < std::size(LAND_COLORS); ++i)
		{
			const double t = (light - LAND_COLORS[i].upTo) / LAND_BLEND + 0.5;
			if (t < 1.0)
				return mix(LAND_COLORS[i].color, LAND_COLORS[i + 1].color, std::max(t, 0.0));
		}
		return std::end(LAND_COLORS)[-1].color;
	}

	// From -pi to pi
	float turnAfter(const CelestialBody& body, uint64_t start, double turnTime)
	{
		const double turns = numberOf(body, start) + body.getAge() / turnTime;
		return static_cast<float>(2 * PI * (turns - std::floor(turns) - 0.5));
	}

	int patternNumber(const CelestialBody& body)
	{
		return std::min(static_cast<int>(numberOf(body, 990000) * WorldPatterns::COUNT), WorldPatterns::COUNT - 1);
	}

	void addBands(WorldLook& look, const CelestialBody& body)
	{
		look.pattern = patternNumber(body);
		look.cloudTurn = turnAfter(body, 990020, BAND_TURN_TIME);
		look.bandCount = body.getBandCount() - 1;
		double total = 0.0;
		for (int i = 0; i < look.bandCount; ++i)
		{
			look.bands[i] = { static_cast<float>(total), body.getBandBrightness(i) };
			total += 1.0 + BAND_UNEVEN * (2.0 * numberOf(body, 990030 + i) - 1.0);
		}
		for (int i = 0; i < look.bandCount; ++i)
			look.bands[i].from = static_cast<float>(2.0 * look.bands[i].from / total - 1.0);
	}

	// Only what is hot may glow.
	Rgb matte(Rgb color)
	{
		const float luminance = 0.2126f * color.r + 0.7152f * color.g + 0.0722f * color.b;
		const double brightness = (luminance + std::max({ color.r, color.g, color.b })) / (2 * 255.0);
		return brightness > MATTE ? scaled(color, MATTE / brightness) : color;
	}

	uint64_t hash(uint64_t x)
	{
		x += 0x9e3779b97f4a7c15ULL;
		x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
		x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
		return x ^ (x >> 31);
	}

	double number(uint64_t x) { return (hash(x) >> 11) * (1.0 / 9007199254740992.0); }

	// --- Patterns. The same numbers as in body.frag. ---

	constexpr double WAVE_RANGE = 3.2;	// of the directions, whose length is the frequency
	constexpr double TILT = 0.42;		// the north pole leans towards us

	struct Point { double x, y, z; };

	// x, y: on the disc, y up
	Point placeOnBall(double x, double y)
	{
		const double z = std::sqrt(std::max(0.0, 1.0 - x * x - y * y));
		static const double c = std::cos(TILT), s = std::sin(TILT);
		return { x, y * c + z * s, z * c - y * s };
	}

	// Places spread evenly over the disc.
	Point placeOnDisc(int index, int count)
	{
		const double r = std::sqrt((index + 0.5) / count), angle = index * 2.399963;
		return placeOnBall(r * std::cos(angle), r * std::sin(angle));
	}

	struct Pattern
	{
		static constexpr int LEVELS = 128;
		std::array<float, LEVELS + 1> levels{};	// the height below which 0, 1/128, ... of the disc lies
		bool ready = false;

		float levelFor(double cover) const
		{
			const double at = std::clamp(cover / ALL_SEA, 0.0, 1.0) * LEVELS;
			const int i = std::min(static_cast<int>(at), LEVELS - 1);
			return static_cast<float>(levels[i] + (levels[i + 1] - levels[i]) * (at - i));
		}
	};

	double heightAt(int pattern, const Point& p, int waves = WorldPatterns::WAVES)
	{
		const sf::Uint8* wave = &WorldPatterns::texels()[pattern * WorldPatterns::WAVES * 4];
		double sum = 0.0;
		for (int i = 0; i < waves; ++i, wave += 4)
		{
			const auto part = [&](int k) { return (wave[k] / 255.0 * 2.0 - 1.0) * WAVE_RANGE; };
			sum += std::pow(1.0 + i, -0.7) * std::sin(part(0) * p.x + part(1) * p.y + part(2) * p.z + wave[3] / 255.0 * 2 * PI);
		}
		return sum;
	}

	template <typename PlaceOf>	// of a number and how many there are
	void findLevels(Pattern& pattern, int index, int waves, PlaceOf placeOf)
	{
		std::array<double, 8 * Pattern::LEVELS> heights;
		const int count = static_cast<int>(heights.size());
		for (int i = 0; i < count; ++i)
			heights[i] = heightAt(index, placeOf(i, count), waves);
		std::sort(heights.begin(), heights.end());
		for (int i = 1; i < Pattern::LEVELS; ++i)
			pattern.levels[i] = static_cast<float>(heights[i * 8]);
		pattern.levels.front() = static_cast<float>(heights.front() - 0.05);
		pattern.levels.back() = static_cast<float>(heights.back() + 0.05);
		pattern.ready = true;
	}

	const Pattern& patternOf(int index)
	{
		static std::array<Pattern, WorldPatterns::COUNT> patterns;
		if (!patterns[index].ready)
			findLevels(patterns[index], index, WorldPatterns::WAVES, placeOnDisc);
		return patterns[index];
	}

	// Of the clouds, over a whole turn: what part of the sky they cover does not depend on where they have drifted.
	const Pattern& cloudPatternOf(int index)
	{
		static std::array<Pattern, WorldPatterns::COUNT> patterns;
		if (!patterns[index].ready)
			findLevels(patterns[index], index, CLOUD_WAVES, [](int i, int count)
			{
				const Point p = placeOnDisc(i, count);
				const double turn = i * 2.399963 * 1.618034, c = std::cos(turn), s = std::sin(turn);
				return Point{ (c * p.x + s * p.z) * CLOUD_FINE, p.y * CLOUD_FINE * CLOUD_STRETCH, (c * p.z - s * p.x) * CLOUD_FINE };
			});
		return patterns[index];
	}

	template <typename ValueAt>	// of x, y from -1 to 1, y down
	DiscMap mapOf(ValueAt valueAt)
	{
		DiscMap map;
		for (int j = 0; j <= DiscMap::CELLS; ++j)
			for (int i = 0; i <= DiscMap::CELLS; ++i)
				map.values.push_back(static_cast<float>(valueAt(placeOnBall(2.0 * i / DiscMap::CELLS - 1.0, 1.0 - 2.0 * j / DiscMap::CELLS))));
		return map;
	}

	struct LumpyShape
	{
		std::array<float, Outline::BUMPS> bumps{};
		int speckCount = 0;
		std::array<Speck, WorldLook::MOST_SPECKS> specks;
	};

	const LumpyShape& shapeOf(const CelestialBody& body)
	{
		constexpr int COUNT = 256;
		static const auto shapes = []
		{
			std::array<LumpyShape, COUNT> made;
			uint64_t next = 1000000;
			for (LumpyShape& shape : made)
			{
				for (int i = 0; i < Outline::WAVES; ++i)
				{
					const double height = WAVE_HEIGHTS[i] * (0.6 + 0.4 * number(next++)), angle = 2 * PI * number(next++);
					shape.bumps[2 * i] = static_cast<float>(height * std::cos(angle));
					shape.bumps[2 * i + 1] = static_cast<float>(height * std::sin(angle));
				}
				shape.speckCount = 3 + static_cast<int>((WorldLook::MOST_SPECKS - 2) * number(next++));
				for (int i = 0; i < shape.speckCount; ++i)
				{
					// One in each part of a round, so that they do not touch
					const double angle = 2 * PI * (i + 0.5 * number(next++)) / shape.speckCount, distance = 0.35 + 0.33 * number(next++);
					shape.specks[i] = { static_cast<float>(std::cos(angle) * distance), static_cast<float>(std::sin(angle) * distance),
						static_cast<float>(0.055 + 0.045 * number(next++)) };
				}
			}
			return made;
		}();
		return shapes[std::min(static_cast<int>(numberOf(body, 990010) * COUNT), COUNT - 1)];
	}

	const DiscMap& heightsOf(int pattern)
	{
		static std::array<DiscMap, WorldPatterns::COUNT> maps;
		if (maps[pattern].values.empty())
			maps[pattern] = mapOf([pattern](const Point& place) { return heightAt(pattern, place); });
		return maps[pattern];
	}

	// The part of the disc that is further from the equator than this.
	double partBeyond(float pole)
	{
		constexpr int STEPS = 64, SPOTS = 4096;
		static const auto parts = []
		{
			std::array<double, STEPS + 1> found{};
			for (int i = 0; i < SPOTS; ++i)
				for (int k = 0; k < STEPS * std::abs(placeOnDisc(i, SPOTS).y); ++k)
					found[k] += 1.0 / SPOTS;
			return found;
		}();
		const double at = std::clamp(pole, 0.0f, 1.0f) * STEPS;
		const int i = std::min(static_cast<int>(at), STEPS - 1);
		return parts[i] + (parts[i + 1] - parts[i]) * (at - i);
	}

	// covers: how much of the disc is lower than each layer. As if ice were as common on low as on high places.
	void findAverage(WorldLook& look, const std::array<double, WorldLook::MOST_LAYERS>& covers)
	{
		Rgb sum(0, 0, 0);
		double iced = 0.0;
		double covered = 0.0;
		for (int i = look.layerCount - 1; i >= 0; --i)
		{
			const WorldLayer& layer = look.layers[i];
			const double seen = covers[i] - covered;
			if (seen <= 0.0)
				continue;
			const double ice = partBeyond(layer.pole);
			iced += ice * seen;
			const Rgb color = scaled(mix(layer.color, layer.ice, ice), seen);
			sum = { sum.r + color.r, sum.g + color.g, sum.b + color.b };
			covered = covers[i];
		}
		look.average = sum;
		look.ice = static_cast<float>(iced);
	}

	// How far the ice comes from the poles, for the part that is frozen.
	float iceEdge(double frozen) { return static_cast<float>(1.03 - 1.16 * frozen); }

	// Of what is not in the sky.
	double frozenPart(const SeaState& sea) { return sea.vapour < 1.0 ? std::clamp(sea.frozen / (1.0 - sea.vapour), 0.0, 1.0) : 0.0; }

	// The colour of what a world is made of, and how much of that colour is not from rock.
	struct Solid { Rgb color; double other; };
	Solid solidOf(const PlanetState& p)
	{
		const auto& made = p.made.body;
		// Of what does not melt away. Treasure shows more than its share.
		const std::pair<double, Rgb> parts[] = { { made[C::ROCK], ROCK }, { made[C::IRON], IRON },
			{ made[C::CARBON], mix(SOOT, DIAMOND, smoothstep(0.55, 0.65, made[C::CARBON])) }, { 5 * made[C::GOLD], GOLD }, { 5 * made[C::GEMS], GEMS } };
		Rgb color = ROCK;
		double total = 0.0;
		for (const auto& [weight, own] : parts)
			if (weight > 0.0)
			{
				total += weight;
				color = mix(color, own, weight / total);
			}
		return { color, total > 0.0 ? 1.0 - made[C::ROCK] / total : 0.0 };
	}

	// Sand on rock worlds, else a paler shade of what the world is made of; where that would look like the ground, a darker one.
	Rgb floorColor(const Solid& solid)
	{
		const Rgb own = matte(solid.color);
		const Rgb pale = matte(mix(SAND, mix(solid.color, sf::Color::White, FLOOR_PALER), smoothstep(FLOOR_SAND, FLOOR_OWN, solid.other)));
		const float apart = std::abs(pale.r - own.r) + std::abs(pale.g - own.g) + std::abs(pale.b - own.b);
		return apart < FLOOR_APART ? scaled(own, FLOOR_DARKER) : pale;
	}

	Rgb groundColor(const PlanetState& p, bool gas, double pressure, double wet, double surface)
	{
		const auto& made = p.made.body;
		if (gas)
			return mix(GAS, WET_GAS, smoothstep(0.3, 0.7, made[C::WATER] / (made[C::WATER] + made[C::GAS])));

		// Dry and dusty under air.
		const double plain = 1.0 - std::min(1.0, 4 * (made[C::GOLD] + made[C::GEMS]) + made[C::CARBON]);
		return mix(solidOf(p).color, DUSTY, 0.75 * plain * smoothstep(0.02, 0.8, pressure) * (1.0 - smoothstep(0.02, 0.35, wet))
			* smoothstep(150.0, 220.0, surface));
	}

	// Tides that stretch a world take its air first and its boiled seas later: without air steam and clouds do not show.
	double airTaken(double pressure, double stretch) { return smoothstep(0.0, 0.05, stretch) * (1.0 - smoothstep(0.0, 20.0, pressure)); }

	AirRing airRing(const Composition& made, double pressure, bool gas, const SeaState& water, const SeaState& methane, double stretch)
	{
		const double steam = water.cover * water.vapour * (1.0 - airTaken(pressure, stretch)), amount = std::sqrt(pressure + 100.0 * steam);
		Rgb color(0, 0, 0);
		double weight = 0.0;
		for (int i = 0; i < C::AIRS; ++i)
			if (const double w = made.air[i] * AIR_WEIGHTS[i]; w > 0.0)
			{
				weight += w;
				color = mix(color, AIR_COLORS[i], w / weight);
			}
		color = mix(color, AIR_COLORS[C::CH4], 0.9 * smoothstep(0.0, 0.4, methane.cover * methane.vapour + 0.03 * made.air[C::CH4]));
		color = mix(color, STEAM, 0.6 * smoothstep(0.0, 0.6, steam));
		return { gas ? 0.02 : std::min(0.11, 0.0065 * amount), 0.55 * 255.0 * smoothstep(0.0, 11.0, amount), color };
	}
}

float Outline::reach() const
{
	float sum = 1.0f;
	for (int i = 0; i < BUMPS; i += 2)
		sum += std::hypot(bumps[i], bumps[i + 1]);
	return sum;
}

double Outline::radiusTo(double angle) const
{
	double radius = 1.0, squares = 0.0;
	for (int i = 0; i < WAVES; ++i)
	{
		const double a = bumps[2 * i], b = bumps[2 * i + 1];
		radius += a * std::cos((i + 2) * angle) + b * std::sin((i + 2) * angle);
		squares += a * a + b * b;
	}
	return radius / std::sqrt(1.0 + 0.5 * squares);
}

sf::Vector2<double> Outline::placeOn(sf::Vector2<double> place) const
{
	if (isRound())
		return place;
	const double out = place.x * place.x + place.y * place.y, c = std::cos(turn), s = std::sin(turn);
	const double radius = 1.0 + (radiusTo(std::atan2(place.y, place.x)) - 1.0) * out;
	return { (c * place.x - s * place.y) * radius, (s * place.x + c * place.y) * radius };
}

Outline outlineOf(const CelestialBody& body, double pixels)
{
	Outline outline;
	if (body.getMass() >= ASTEROID_LIMIT || pixels <= LUMPY_FROM_PX)
		return outline;
	const float lumpy = smoothstep(LUMPY_FROM_PX, LUMPY_FULL_PX, pixels) * (1.0f - smoothstep(LUMPY_FULL, ASTEROID_LIMIT, body.getMass()));
	const LumpyShape& shape = shapeOf(body);
	for (int i = 0; i < Outline::BUMPS; ++i)
		outline.bumps[i] = lumpy * shape.bumps[i];
	const double pace = numberOf(body, 990011);
	const double turns = numberOf(body, 990012) + body.getAge() / TURN_TIME * (pace < 0.5 ? pace - 1.0 : pace);
	outline.turn = 2 * PI * (turns - std::floor(turns) - 0.5);
	return outline;
}

void addSpecks(WorldLook& look, const CelestialBody& body, double pixels)
{
	if (body.getMass() >= ASTEROID_LIMIT || pixels <= SPECKS_FROM_PX || look.ice >= SPECKS_ICE_MUCH || body.getLifeIn(GROUND) < PlanetRules::SINGLE)
		return;
	const LumpyShape& shape = shapeOf(body);
	look.speckCount = shape.speckCount;
	look.specks = shape.specks;
	const double temperature = body.getTemp() + body.getInnerHeat();
	const sf::Color color = mix(matte(landColor(body.getPlanet().form, body.getPlanet().light)), heat_color(temperature), smoothstep(450.0, 1100.0, temperature));
	look.speckColor = withAlpha(color, 255.0 * SPECK_TINT * smoothstep(SPECKS_FROM_PX, SPECKS_FULL_PX, pixels)
		* (1.0 - smoothstep(SPECKS_ICE_SOME, SPECKS_ICE_MUCH, look.ice)));
}

double lifeDensity(const CelestialBody& body)
{
	const double biomass = body.getLife().getBmass();
	if (body.getSupportedBiomass() > 0)
		return std::clamp(biomass / body.getSupportedBiomass(), 0.0, 1.0);
	return biomass > 0 ? 1.0 : 0.0;
}

double numberOf(const CelestialBody& body, uint64_t index)
{
	return number(static_cast<uint64_t>(body.getId() + 1000) * 0x100000001b3ULL + index);
}

const std::vector<sf::Uint8>& WorldPatterns::texels()
{
	static const std::vector<sf::Uint8> made = []
	{
		std::vector<sf::Uint8> bytes;
		const auto byte = [&](double part) { bytes.push_back(static_cast<sf::Uint8>(std::lround(std::clamp(part, 0.0, 1.0) * 255.0))); };
		uint64_t next = 0;
		for (int pattern = 0; pattern < COUNT; ++pattern)
			for (int i = 0; i < WAVES; ++i)
			{
				const double z = 2 * number(next++) - 1, angle = 2 * PI * number(next++), flat = std::sqrt(1 - z * z);
				const double frequency = 1.3 + 1.9 * i / (WAVES - 1);
				for (const double part : { flat * std::cos(angle), z, flat * std::sin(angle) })
					byte(0.5 + 0.5 * part * frequency / WAVE_RANGE);
				byte(number(next++));
			}
		return bytes;
	}();
	return made;
}

Land::Land(const WorldLook& look) : heights(nullptr), northward(nullptr), sea(-WorldLayer::EVERYWHERE), pole(look.layers[0].pole)
{
	for (int i = look.firstSea; i < look.layerCount; ++i)
		sea = std::max(sea, look.layers[i].level);
	if (look.gas || (look.layerCount > look.firstSea && sea >= patternOf(look.pattern).levels.back()))
		return;
	static const DiscMap toNorth = mapOf([](const Point& place) { return place.y; });
	northward = &toNorth;
	heights = &heightsOf(look.pattern);

	const auto isFound = [this]
	{
		for (int i = 0; i < CORNERS; ++i)
			if (isAtCorner(i))
				return true;
		return false;
	};
	if (pole > 0.0f && isFound())
		return;
	pole = WorldLayer::NO_ICE;
	if (!isFound())
		heights = nullptr;
}

bool Land::isAtCorner(int index) const
{
	const auto place = corner(index);
	return place.x * place.x + place.y * place.y < REACH * REACH && isAt(place.x, place.y);
}

sf::Vector2<double> Land::search(uint64_t dice) const
{
	constexpr int STRIDE = 1597;	// has no divisor in common with CORNERS
	int index = static_cast<int>(dice % CORNERS);
	for (int i = 0; i < CORNERS && !isAtCorner(index); ++i)
		index = (index + STRIDE) % CORNERS;
	// Not all in rows
	const auto place = corner(index);
	const double x = place.x + (number(dice) - 0.5) * 2.0 / DiscMap::CELLS, y = place.y + (number(dice + 1) - 0.5) * 2.0 / DiscMap::CELLS;
	return isAt(x, y) ? sf::Vector2<double>(x, y) : place;
}

WorldLook lookOf(const CelestialBody& body, bool withAverage)
{
	PlanetState planet = body.getPlanet();
	const PlanetRules::Scenery scenery = body.getScenery();
	planet.made.air = scenery.air;
	const auto& made = planet.made.body;
	const double temperature = body.getTemp() + body.getInnerHeat(), pressure = planet.made.pressure();
	const Rgb hot = heat_color(temperature);
	const double heated = smoothstep(450.0, 1100.0, temperature); // as heated_color
	const auto shown = [&](Rgb color) { return mix(matte(color), hot, heated); };

	WorldLook look;
	look.gas = PlanetRules::isGasWorld(planet);
	const auto seaOf = [&](Sea sea, C::Part part) { return made[part] > 0.0 && !look.gas ? PlanetRules::seaState(planet, sea) : SeaState{}; };
	const SeaState &water = scenery.water, &methane = scenery.methane, &sulphur = scenery.sulphur;
	if (pressure > 0.0 && !(look.gas && body.getType() == GASGIANT))
		look.air = airRing(planet.made, pressure, look.gas, water, methane, body.getTidalStretch());

	Rgb ground = scaled(groundColor(planet, look.gas, pressure, water.cover * (1.0 - water.vapour), scenery.surface), 1.0, 20.0 * numberOf(body, 990001) - 10.0);
	if (const double green = scenery.land; green > 0.0)
		ground = mix(ground, landColor(planet.form, planet.light), green);
	if (body.getLife().hasCivilization())
		ground = mix(ground, mix(body.getLife().getCol(), sf::Color::White, 0.5), 0.28 * lifeDensity(body));
	WorldLayer& bottom = look.layers[0];
	bottom.color = look.average = shown(ground);
	if (look.gas)
	{
		if (body.getType() == GASGIANT)
			addBands(look, body);
		return look;
	}

	// Snow lies on the land and on plains of sulphur.
	const double iced = water.frozen > 0.0 ? std::pow(frozenPart(water), 1.4) : 0.0;
	Rgb snow = mix(WATER_ICE, SOOTY_ICE, 0.75 * smoothstep(0.004, 0.06, made[C::CARBON]));
	const double living = planet.form == CARBON_LIFE ? 0.0 : scenery.land;
	if (living > 0.0) // its land is ice as well
		snow = mix(snow, ground, living);
	const Rgb ice = shown(snow);
	bottom.ice = ice;
	bottom.pole = iceEdge(iced == 0.0 ? 0.0 : iced * (1.0 - std::exp(-made[C::WATER] / 0.02)) * (1.0 - water.vapour));

	const bool iceIsLand = living > 0.0 && water.frozen >= 1.0;
	if (iceIsLand)
	{
		bottom.color = ice;
		bottom.pole = WorldLayer::NO_ICE;
	}

	// All seas fill the same low places.
	look.pattern = patternNumber(body);
	const Pattern& pattern = patternOf(look.pattern);
	std::array<double, WorldLook::MOST_LAYERS> covers{ 1.0 };
	const auto add = [&](double cover, sf::Color color, sf::Color frozen = {}, float pole = WorldLayer::NO_ICE)
	{
		if (cover <= 0.001)
			return;
		covers[look.layerCount] = std::min(cover / ALL_SEA, 1.0);
		look.layers[look.layerCount++] = { color, frozen, pattern.levelFor(cover), pole };
	};
	const double level = std::max({ PlanetRules::shownCover(water), PlanetRules::shownCover(methane), PlanetRules::shownCover(sulphur) });
	if (const double bare = scenery.floor - level; bare > FLOOR_HIDDEN)
	{
		add(level + bare * smoothstep(FLOOR_HIDDEN, FLOOR_SHOWN, bare), shown(floorColor(solidOf(planet))), ice, bottom.pole);
		look.firstSea = look.layerCount;
	}
	if (sulphur.cover > 0.0)
	{
		add(PlanetRules::shownCover(sulphur), shown(SULPHUR_ICE), ice, bottom.pole);
		add(sulphur.cover * sulphur.open, shown(SULPHUR));
	}
	if (water.cover > 0.0 && !iceIsLand)
		add(PlanetRules::shownCover(water), shown(WATER), ice, iceEdge(iced));
	if (methane.cover > 0.0)
		add(PlanetRules::shownCover(methane), shown(METHANE), shown(METHANE_ICE), iceEdge(frozenPart(methane)));

	// These glow by themselves.
	if (planet.surface > MELTING)
	{
		const SeaState rock = seaOf(SEA_ROCK, C::ROCK), iron = seaOf(SEA_IRON, C::IRON), gold = seaOf(SEA_GOLD, C::GOLD);
		add(rock.cover * rock.open, scaled(hot, 1.12, 6.0));
		add(iron.cover * iron.open, IRON_SEA);
		add(gold.cover * gold.open, GOLD_SEA);
	}

	if (withAverage && !look.isPlain())
		findAverage(look, covers);

	const PlanetRules::CloudState& clouds = scenery.clouds;
	const double sky = clouds.cover * (1.0 - airTaken(pressure, body.getTidalStretch()));
	if (sky > CLOUDS_FROM && !testmode::cloudsHidden())
	{
		Rgb color = STEAM;
		double weight = 1.0 - clouds.methane - clouds.sulphur - clouds.co2;
		for (const auto& [part, gas] : { std::pair(clouds.methane, AIR_COLORS[C::CH4]), std::pair(clouds.sulphur, SULPHUR_ICE), std::pair(clouds.co2, AIR_COLORS[C::CO2]) })
			if (part > 0.0)
				color = mix(color, mix(STEAM, gas, CLOUD_TINT), part / (weight += part));
		const double hidden = CLOUD_OPACITY * smoothstep(CLOUDS_FROM, CLOUDS_FULL, sky);
		look.cloudColor = withAlpha(shown(color), 255.0 * hidden);
		const double cover = std::min(sky, CLOUDS_MOST);
		look.cloudLevel = cloudPatternOf((look.pattern + WorldPatterns::COUNT / 2) % WorldPatterns::COUNT).levelFor(cover);
		look.cloudTurn = turnAfter(body, 990020, CLOUD_TURN_TIME);
		if (withAverage)
			look.average = mix(look.average, shown(color), hidden * cover / ALL_SEA);
	}
	return look;
}

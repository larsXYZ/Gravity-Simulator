#include "body_renderer.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <xmmintrin.h>
#include "HeatSim.h"
#include "world_look.h"

namespace
{
	constexpr double MIN_RADIUS_PX = 0.8;      // smaller bodies stay visible as a dot
	constexpr float DETAIL_RADIUS_PX = 2.0f;   // bands and cities appear from this size
	constexpr double SEAS_FROM_PX = 3.0, SEAS_FULL_PX = 8.0; // smaller worlds have one colour
	constexpr float NIGHT_DARKNESS = 0.8f;
	constexpr std::size_t OPENED_STAR_GLOWS = 8;
	constexpr double OPENED_STAR_REACH = 11.0; // in radii of a piece times cube root of their number
	constexpr double OPENED_STAR_GLOW = 105.0;
	constexpr double OPENED_STAR_LIMIT = 0.25;  // of the brightness of the screen, as for explosions
	// Seen as a cloud from this size on, in radii of a ball of rock of its mass. What is no gas cloud, but shrinks from the
	// size of one: later, because stripped giants are 1.7 times larger than rock and look solid.
	constexpr double CLOUD_FROM = 1.05, CLOUD_FULL = 1.7;
	constexpr double SHRINKING_FROM = 1.7, SHRINKING_FULL = 3.0;
	constexpr double CLOUD_REACH = 1.35;        // of the soft light, which is hardly seen at its edge
	constexpr double CLOUD_ALPHA = 120.0, CLOUD_ALPHA_HOT = 200.0;
	constexpr double GLOW_AVERAGE = 0.26;       // brightness of a glow over its square

	sf::Color brighten(sf::Color color, double amount)
	{
		const auto channel = [amount](int v) { return static_cast<sf::Uint8>(std::clamp(v + amount, 0.0, 255.0)); };
		return { channel(color.r), channel(color.g), channel(color.b), color.a };
	}

	// Places on a surface that are the same in every frame.
	class SurfaceSpots
	{
		static constexpr int TRIES = 32;		// to find land where the whole square fits,
		static constexpr double SEARCH_REACH = 0.92;	// also close to the edge of the disc
		const CelestialBody& body;
		const Outline& outline;
		const Land* land;	// null when it does not matter what is there
		const double length = 1.0 + body.getTidalStretch(), c = std::cos(body.getTidalAngle()), s = std::sin(body.getTidalAngle());

		// On the disc, compared with the radius
		sf::Vector2<double> placeOf(uint64_t index, double reach) const
		{
			const double distance = std::sqrt(number(index)) * reach, angle = number(index + 1) * 2 * PI;
			return { std::cos(angle) * distance, std::sin(angle) * distance * 0.92 };
		}

		// A square of this half side around the place: its middle and corners
		bool fits(double x, double y, double half) const
		{
			for (const double dx : { -half, half })
				for (const double dy : { -half, half })
					if ((x + dx) * (x + dx) + (y + dy) * (y + dy) >= 1.0 || !land->isAt(x + dx, y + dy))
						return false;
			return land->isAt(x, y);
		}

		// The first of a fixed row of places where the whole square is on land, so that it only moves when the
		// sea or the ice reaches it or uncovers an earlier one. Without any, the first with its middle on land,
		// where there is little of it from a row that comes to all places. Without land the first of all.
		sf::Vector2<double> landPlace(uint64_t index, double reach, double half) const
		{
			const auto first = placeOf(index, reach);
			if (!land || !land->exists() || fits(first.x, first.y, half))
				return first;
			auto middle = first;
			bool found = land->isAt(first.x, first.y);
			uint64_t dice = static_cast<uint64_t>(number(index) * 9007199254740992.0);
			for (int i = 0; i < TRIES; ++i)
			{
				dice = dice * 6364136223846793005ULL + 1442695040888963407ULL;
				const double x = (dice >> 48) / 32768.0 - 1.0, y = (dice >> 32 & 0xffff) / 32768.0 - 1.0; // in a square
				if (x * x + y * y >= 1.0 || !land->isAt(x * SEARCH_REACH, y * SEARCH_REACH))
					continue;
				if (fits(x * SEARCH_REACH, y * SEARCH_REACH, half))
					return { x * SEARCH_REACH, y * SEARCH_REACH };
				if (!found)
					middle = { x * SEARCH_REACH, y * SEARCH_REACH };
				found = true;
			}
			return found ? middle : land->search(dice >> 32);
		}

	public:
		explicit SurfaceSpots(const CelestialBody& body, const Outline& outline, const Land* land = nullptr) : body(body), outline(outline), land(land) {}

		// 0 to 1
		double number(uint64_t index) const { return numberOf(body, index); }

		// half: half the side of the square that is drawn there
		sf::Vector2f position(uint64_t index, double reach, float half = 0.0f) const
		{
			const auto place = outline.placeOn(landPlace(index, reach, half / body.getRadius()));
			const double x = place.x * body.getRadius(), y = place.y * body.getRadius();
			// Moved along with the surface when tides stretch the body.
			const double along = (x * c + y * s) * length;
			const double across = (y * c - x * s) / std::sqrt(length);
			return body.getPosition() + sf::Vector2f(static_cast<float>(along * c - across * s), static_cast<float>(along * s + across * c));
		}
	};

	// Which part of a body rich in gas is seen as a cloud: all of it when it is as thin as one.
	double cloudiness(const CelestialBody& body)
	{
		if (body.getType() > TERRESTRIAL || body.getComposition().body[Composition::GAS] < GAS_WORLD)
			return 0.0;
		const double size = body.getRadius() * EARTH_DENSITY / std::cbrt(body.getMass());
		return isGasCloud(body.getMass(), body.getComposition()) ? smoothstep(CLOUD_FROM, CLOUD_FULL, size) : smoothstep(SHRINKING_FROM, SHRINKING_FULL, size);
	}

	// What people build is not drawn smaller than this, so that it can be seen on small worlds. On asteroids it
	// shrinks faster than they do, down to its usual share of the radius.
	double smallest(const CelestialBody& body, double size)
	{
		const double part = std::min(1.0, body.getRadius() / 2.0);
		return size * part * part;
	}

	// Grows with the biomass, so that a civilization keeps gaining lights and industry.
	double civilizationSize(const CelestialBody& body)
	{
		return std::min(1.4, 0.3 + 0.9 * std::log10(1.0 + body.getLife().getBmass()) / 4.5);
	}
}

double BodyRenderer::drawnRadius(const CelestialBody& body) const
{
	return std::max(body.getRadius(), MIN_RADIUS_PX * shapes.pixelSize());
}

ShapeBatch::Place BodyRenderer::placeOf(const CelestialBody& body)
{
	return { body.getPosition(), 0.0f, static_cast<float>(1.0 + body.getTidalStretch()), body.getTidalAngle() };
}

void BodyRenderer::findLights(const std::vector<CelestialBody>& bodies)
{
	lights.clear();
	if (!shapes.isShaded())
		return; // plain discs
	for (const auto& body : bodies)
	{
		// The game's own law of heat, but only for what is hot enough to shine visibly.
		const double temperature = body.getTemp();
		if (body.isMarkedForRemoval() || body.getType() == BLACKHOLE || !(temperature > 800.0))
			continue;
		const double strength = calculate_heating(1.0, body.getRadius() * body.getRadius() * temperature, 1.0);
		lights.push_back({ body.getPosition(), body.getRadius(), strength * smoothstep(800.0, 3000.0, temperature) });
	}
}

// How dark the night side is, from 0 to 1.
float BodyRenderer::nightStrength(const CelestialBody& body, float& lightAngle) const
{
	const float visibleSize = smoothstep(2.0, 8.0, body.getRadius() / shapes.pixelSize());
	const float glow = smoothstep(800.0, 1500.0, body.getTemp());
	if (visibleSize <= 0.0f || glow >= 1.0f)
		return 0.0f;

	// The strongest light decides. Weighing by the square of the brightness turns the
	// day side smoothly when another star takes over, and lights between two equal
	// stars cancel out: both sides are lit.
	double total = 0.0, weights = 0.0;
	sf::Vector2<double> sum(0.0, 0.0);
	for (const Light& light : lights)
	{
		const sf::Vector2<double> away(light.position - body.getPosition());
		const double distance = std::sqrt(away.x * away.x + away.y * away.y);
		if (distance < 0.001) // the body itself
			continue;
		const double brightness = light.strength / std::max(distance, light.radius);
		const double weight = brightness * brightness;
		total += brightness;
		weights += weight;
		sum += away * (weight / distance);
	}
	if (!(weights > 0.0))
		return 0.0f;
	lightAngle = static_cast<float>(std::atan2(sum.y, sum.x));
	const double direction = std::hypot(sum.x, sum.y) / weights;
	// In kelvin: how warm the light alone would keep a world. Fades out in deep space.
	return NIGHT_DARKNESS * visibleSize * (1.0f - glow) * static_cast<float>(direction)
		* smoothstep(std::log(2.0), std::log(20.0), std::log(std::max(total, 1.0)));
}

void BodyRenderer::findPieces(const std::vector<CelestialBody>& bodies)
{
	tornBodies.clear();
	std::unordered_map<int, std::vector<sf::Vector2f>> positions;
	for (const auto& body : bodies)
		if (body.getTornFrom() >= 0)
			positions[body.getTornFrom()].push_back(body.getPosition());
	for (auto& [id, pieces] : positions)
	{
		const auto [left, right] = std::minmax_element(pieces.begin(), pieces.end(), [](auto a, auto b) { return a.x < b.x; });
		const auto [top, bottom] = std::minmax_element(pieces.begin(), pieces.end(), [](auto a, auto b) { return a.y < b.y; });
		TornBody& torn = tornBodies[id];
		torn.alongY = bottom->y - top->y > right->x - left->x;
		if (torn.alongY)
			for (auto& piece : pieces)
				std::swap(piece.x, piece.y);
		std::sort(pieces.begin(), pieces.end(), [](auto a, auto b) { return a.x < b.x; });
		for (const auto piece : pieces)
		{
			torn.along.push_back(piece.x);
			torn.across.push_back(piece.y);
		}
	}
}

// The pieces of a torn body start on top of each other. They share their glow, so that together
// they look like the body they were, and get their own as they move apart. At first that body is still seen.
double BodyRenderer::glowShare(int tornFrom, sf::Vector2f position, double reach) const
{
	const TornBody& torn = tornBodies.at(tornFrom);
	if (torn.alongY)
		std::swap(position.x, position.y);
	// Every piece within reach counts, the closer the more: the piece itself as 1.
	const auto r = static_cast<float>(reach);
	const auto first = std::lower_bound(torn.along.begin(), torn.along.end(), position.x - r) - torn.along.begin();
	const auto last = std::upper_bound(torn.along.begin() + first, torn.along.end(), position.x + r) - torn.along.begin();
	// Four at a time: a body can break into a thousand pieces.
	const __m128 x = _mm_set1_ps(position.x), y = _mm_set1_ps(position.y), perReach = _mm_set1_ps(1.0f / r);
	__m128 sums = _mm_setzero_ps();
	auto i = first;
	for (; i + 4 <= last; i += 4)
	{
		const __m128 dx = _mm_sub_ps(_mm_loadu_ps(&torn.along[i]), x), dy = _mm_sub_ps(_mm_loadu_ps(&torn.across[i]), y);
		const __m128 distance = _mm_sqrt_ps(_mm_add_ps(_mm_mul_ps(dx, dx), _mm_mul_ps(dy, dy)));
		sums = _mm_add_ps(sums, _mm_max_ps(_mm_setzero_ps(), _mm_sub_ps(_mm_set1_ps(1.0f), _mm_mul_ps(distance, perReach))));
	}
	float parts[4];
	_mm_storeu_ps(parts, sums);
	double sharing = static_cast<double>(parts[0]) + parts[1] + parts[2] + parts[3];
	for (; i < last; ++i)
		sharing += std::max(0.0f, 1.0f - std::hypot(torn.along[i] - position.x, torn.across[i] - position.y) / r);
	return std::pow(std::max(sharing, 1.0), -0.6); // not -1: their glow is smaller than that of the whole body
}

// The light of stars that tides have opened: one glow around all pieces at first, which grows
// while that of the star fades, then along the arc. Not one glow for each piece: hundreds of very faint
// ones add up to the wrong colour.
void BodyRenderer::addOpenedStars(const std::vector<CelestialBody>& bodies)
{
	struct Glow { sf::Vector2f position; double reach; sf::Color color; double alpha; };
	double torn = 0.0; // the part of its light that has passed from the star to its pieces
	std::vector<Glow> glows;
	std::unordered_map<int, std::vector<const CelestialBody*>> stars;
	for (const auto& body : bodies)
		if (body.isTornFromStar())
			stars[body.getTornFrom()].push_back(&body); // stays in the order from tip to tip
	for (const auto& [id, pieces] : stars)
	{
		const CelestialBody& any = *pieces.front(); // they are all alike
		const double opened = any.getInnerHeat() / INNER_HEAT;
		if (opened < 0.01)
			continue;
		torn = std::max(torn, 1.0 - tornBodyLeft(any.getAge()));
		const double reach = OPENED_STAR_REACH * any.getRadius() * std::cbrt(static_cast<double>(pieces.size()));
		const std::size_t count = std::min(OPENED_STAR_GLOWS, pieces.size());
		std::vector<sf::Vector2f> centers(count);
		std::vector<double> temperatures(count);
		for (std::size_t i = 0; i < count; ++i)
		{
			const std::size_t first = i * pieces.size() / count, last = (i + 1) * pieces.size() / count;
			for (std::size_t k = first; k < last; ++k)
			{
				centers[i] += pieces[k]->getPosition() / static_cast<float>(last - first);
				temperatures[i] += (pieces[k]->getTemp() + pieces[k]->getInnerHeat()) / static_cast<double>(last - first);
			}
		}
		// A bright one near the pieces, and a wide one that only comes with the hot matter.
		for (const auto [size, brightness] : { std::pair(1.0, 0.7 * opened), std::pair(0.5, opened) })
			for (std::size_t i = 0; i < count; ++i)
			{
				double sharing = 0.0; // as in glowShare
				for (const auto& other : centers)
					sharing += std::max(0.0, 1.0 - std::hypot(other.x - centers[i].x, other.y - centers[i].y) / (size * reach));
				glows.push_back({ centers[i], size * reach, heat_color(std::min(temperatures[i], 4800.0)),
					OPENED_STAR_GLOW * brightness * std::pow(sharing, -0.6) });
			}
	}

	// Seen from close by, they must not fill the screen with light.
	double light = 0.0;
	for (const Glow& glow : glows)
		light += glow.alpha / 255.0 * GLOW_AVERAGE * shapes.shareOfScreen(glow.position, glow.reach);
	const double limit = OPENED_STAR_LIMIT * torn;
	const double dimming = light > limit ? limit / light : 1.0;
	for (const Glow& glow : glows)
		shapes.add(ShapeBatch::GLOW, { glow.position }, glow.reach, withAlpha(glow.color, dimming * glow.alpha));
}

void BodyRenderer::addWorld(const CelestialBody& body)
{
	ShapeBatch::Place place = placeOf(body);
	const double radius = drawnRadius(body);
	const float night = nightStrength(body, place.lightAngle);
	const float detail = static_cast<float>(radius) / shapes.pixelSize();

	ShapeBatch::GlowShare share;
	if (body.getTornFrom() >= 0)
		share = [this, &body, &place, radius](double reach)
		{
			if (body.isTornFromStar() && reach > 5.0 * radius)
				return 0.0; // addOpenedStars
			return (1.0 - tornBodyLeft(body.getAge())) * glowShare(body.getTornFrom(), place.position, reach);
		};
	const double temperature = body.getTemp() + body.getInnerHeat();
	shapes.addShine(place, temperature, radius, heat_color(temperature), 1.0, share);

	const float nearby = 4.0f * static_cast<float>(radius); // reaches the stations
	if (!shapes.visibleArea().intersects({ place.position - sf::Vector2f(nearby, nearby), { 2 * nearby, 2 * nearby } }))
		return;

	const float seas = shapes.isShaded() && body.getMass() >= ASTEROID_LIMIT ? smoothstep(SEAS_FROM_PX, SEAS_FULL_PX, detail) : 0.0f;
	WorldLook look = lookOf(body, seas < 1.0f);
	addSpecks(look, body, detail);
	const Outline outline = shapes.isShaded() ? outlineOf(body, detail) : Outline{};
	if (const AirRing& air = look.air; air.alpha > 0.0)
	{
		const double outer = radius * (1.0 + air.width);
		if (outline.isRound())
		{
			shapes.add(ShapeBatch::DISC, place, outer, withAlpha(air.color, air.alpha * (1.0f - night)));
			shapes.add(ShapeBatch::DAY_DISC, place, outer, withAlpha(air.color, air.alpha * night));
		}
		else
		{
			WorldLook ring;
			ring.average = air.color;
			shapes.addWorld(place, outer, ring, 0.0f, outline, air.alpha * (1.0f - night));
			shapes.addOnWorld(ShapeBatch::WORLD_DAY, place, outer, outline, air.alpha * night);
		}
	}

	if (body.getType() == GASGIANT && look.gas && detail >= DETAIL_RADIUS_PX)
	{
		const double last = body.getBandCount() - 1;
		double drawn = 2 * radius;
		for (int i = 0; i < body.getBandCount(); ++i)
		{
			const double bandRadius = radius * (1.0 - std::pow(i / last, 3.0));
			if (drawn - bandRadius < shapes.pixelSize())
				continue; // the outermost bands are too close together to see
			shapes.add(ShapeBatch::DISC, place, bandRadius, brighten(look.ground(), body.getBandBrightness(i)));
			drawn = bandRadius;
		}
	}
	else if (!outline.isRound() || (!look.isPlain() && seas > 0.0f))
		shapes.addWorld(place, radius, look, look.isPlain() ? 0.0f : seas, outline);
	else
		shapes.add(ShapeBatch::DISC, place, radius, look.average);

	const bool civilized = body.getLife().getTypeEnum() >= INTELLIGENT_TRIBAL && body.getType() != GASGIANT
		&& lifeDensity(body) > 0.0 && detail >= DETAIL_RADIUS_PX;
	const std::optional<Land> land = civilized ? std::optional<Land>(look) : std::nullopt;
	if (civilized)
		addIndustry(body, *land, outline);
	const double nightRadius = radius + 0.5 * shapes.pixelSize(); // no light rim
	if (outline.isRound())
		shapes.add(ShapeBatch::NIGHT, place, nightRadius, withAlpha(sf::Color::Black, 255.0 * night));
	else
		shapes.addOnWorld(ShapeBatch::WORLD_NIGHT, place, nightRadius, outline, 255.0 * night);
	if (civilized)
	{
		addCityLights(body, *land, outline);
		addStations(body);
	}
}

// Soft and see-through, in the colour of its gas or of its heat.
void BodyRenderer::addCloud(const CelestialBody& body, double part)
{
	const double temperature = body.getTemp() + body.getInnerHeat();
	const double alpha = part * (CLOUD_ALPHA + (CLOUD_ALPHA_HOT - CLOUD_ALPHA) * smoothstep(700.0, 2500.0, temperature));
	shapes.add(ShapeBatch::GLOW, placeOf(body), CLOUD_REACH * drawnRadius(body), withAlpha(lookOf(body, true).average, alpha));
}

void BodyRenderer::addStar(const CelestialBody& body)
{
	const ShapeBatch::Place place = placeOf(body);
	const double radius = drawnRadius(body);
	const bool isStar = body.getType() == STAR;
	if (!isStar)
		shapes.add(ShapeBatch::DISC, place, radius, sf::Color(180, 80, 50));
	shapes.addShine(place, body.getTemp(), radius, heat_color(std::max(body.getTemp(), 1600.0)));
	if (isStar)
		shapes.addHotDisc(place, radius, body.getStarCol(), 0.35 + 0.3 * smoothstep(3000.0, 9000.0, body.getTemp()));
}

void BodyRenderer::addRemnant(const CelestialBody& body)
{
	const ShapeBatch::Place place = placeOf(body);
	const double radius = drawnRadius(body);

	sf::Color shine(200, 200, 220), color(160, 200, 255);
	if (body.getType() == WHITEDWARF)
		shine = color = sf::Color(220, 220, 255);
	else if (body.getSubType() == PULSAR)
		shine = color = sf::Color(140, 230, 255);
	else if (body.getSubType() == MAGNETAR)
		shine = color = sf::Color(200, 160, 255);

	shapes.addShine(place, body.getTemp(), radius, shine);
	if (body.getType() == NEUTRONSTAR && body.getSubType() == PULSAR)
		addPulsarBeams(body);
	if (body.isMagnetar())
		addMagnetarGlow(body);
	shapes.addHotDisc(place, radius, color, 0.75);
}

void BodyRenderer::addPulsarBeams(const CelestialBody& body)
{
	const sf::Vector2f center = body.getPosition();
	const double length = body.getRadius() * PULSAR_BEAM_LENGTH_MULT;
	const sf::Color bright(100, 240, 255, 100), dark(100, 240, 255, 0);
	for (int beam = 0; beam < 2; ++beam)
	{
		const double angle = std::fmod(body.getAge() * PULSAR_ROTATION_SPEED, 2 * PI) + beam * PI;
		const auto end = [&](double side)
		{
			return center + sf::Vector2f(static_cast<float>(std::cos(angle + side) * length), static_cast<float>(std::sin(angle + side) * length));
		};
		shapes.addPlain({ center, end(-PULSAR_BEAM_WIDTH), end(PULSAR_BEAM_WIDTH), center }, { bright, dark, dark, bright });
	}
}

void BodyRenderer::addMagnetarGlow(const CelestialBody& body)
{
	const ShapeBatch::Place place = placeOf(body);
	const double pulse = 0.7 + 0.3 * std::sin(body.getAge() * MAGNETAR_PULSE_SPEED);
	const double radius = drawnRadius(body);
	shapes.add(ShapeBatch::GLOW, place, radius * 24.0 * MAGNETAR_GLOW_SIZE_MULT, sf::Color(120, 60, 255, static_cast<sf::Uint8>(45 * pulse)));
	shapes.add(ShapeBatch::GLOW, place, radius * 11.0 * MAGNETAR_GLOW_SIZE_MULT, sf::Color(160, 80, 255, static_cast<sf::Uint8>(100 * pulse)));
	shapes.add(ShapeBatch::GLOW, place, radius * 5.0, sf::Color(200, 140, 255, static_cast<sf::Uint8>(180 * pulse)));
	shapes.add(ShapeBatch::GLOW, place, radius * 2.2, sf::Color(220, 180, 255, static_cast<sf::Uint8>(250 * pulse)));
}

void BodyRenderer::addIndustry(const CelestialBody& body, const Land& land, const Outline& outline)
{
	const int level = body.getLife().getTypeEnum();
	if (level < INTELLIGENT_GLOBAL)
		return;
	const SurfaceSpots spots(body, outline, &land);
	const int most = level == INTELLIGENT_GLOBAL ? 16 : level == INTELLIGENT_INTERPLANETARY ? 30 : 22;
	const int count = std::max(1, static_cast<int>(most * civilizationSize(body) * (0.5 + 0.5 * lifeDensity(body))));
	const float half = static_cast<float>(std::max(body.getRadius() * 0.055, smallest(body, 0.4)));
	for (int i = 0; i < count; ++i)
	{
		const uint64_t index = 555000ULL + i * 3ULL;
		shapes.addSquare(spots.position(index, 0.85, half), half, half, 0.0f,
			sf::Color(138, 140, 146, static_cast<sf::Uint8>(95 + spots.number(index + 2) * 45)));
	}
}

void BodyRenderer::addCityLights(const CelestialBody& body, const Land& land, const Outline& outline)
{
	const int level = body.getLife().getTypeEnum();
	const bool tribal = level == INTELLIGENT_TRIBAL;
	const SurfaceSpots spots(body, outline, &land);
	const int most = tribal ? 12 : level == INTELLIGENT_GLOBAL ? 44 : level == INTELLIGENT_INTERPLANETARY ? 84 : 60;
	const double density = lifeDensity(body);
	const int count = std::max(1, static_cast<int>(most * civilizationSize(body) * (tribal ? 0.35 + 0.65 * density : 0.5 + 0.5 * density)));
	const float half = static_cast<float>(std::max(body.getRadius() * 0.018, smallest(body, 0.12)));
	for (int i = 0; i < count; ++i)
	{
		const uint64_t index = i * 3ULL;
		shapes.addSquare(spots.position(index, 0.82), half, half, 0.0f, tribal ? sf::Color(240, 220, 180, 150)
			: sf::Color(255, 222, 168, static_cast<sf::Uint8>(200 + spots.number(index + 2) * 55)));
	}
}

void BodyRenderer::addStations(const CelestialBody& body)
{
	const int level = body.getLife().getTypeEnum();
	if (level < INTELLIGENT_INTERPLANETARY)
		return;
	const Outline circle;
	const SurfaceSpots spots(body, circle);
	const double biomass = body.getLife().getBmass();
	const int count = (level == INTELLIGENT_INTERPLANETARY ? 1 : 2) + (biomass > 3000) + (biomass > 30000) + (biomass > 300000);
	const double size = std::log10(1.0 + biomass) / 4.5;
	for (int i = 0; i < count; ++i)
	{
		const uint64_t index = 7919ULL + i * 3ULL;
		const double orbit = body.getRadius() * (1.7 + 0.35 * i + spots.number(index) * 0.3);
		const double speed = (0.0015 + spots.number(index + 1) * 0.002) * (i % 2 ? -1.0 : 1.0);
		const double angle = spots.number(index + 2) * 2 * PI + body.getAge() * speed;
		const sf::Vector2f position = body.getPosition()
			+ sf::Vector2f(static_cast<float>(std::cos(angle) * orbit), static_cast<float>(std::sin(angle) * orbit * 0.82));
		const float half = static_cast<float>(std::max(body.getRadius() * 0.07 * (0.8 + 0.3 * size), smallest(body, 0.8)));
		shapes.addSquare(position, half * 3.5f, half * 0.65f, static_cast<float>(angle + PI / 2), sf::Color(95, 115, 155, 220)); // solar panels
		shapes.add(ShapeBatch::DISC, { position }, half, sf::Color(178, 183, 192, 235));
	}
}

void BodyRenderer::updateInflow(const std::vector<CelestialBody>& bodies, const std::function<double(const CelestialBody&)>& fallingInto)
{
	std::unordered_map<int, double> now;
	for (const auto& body : bodies)
	{
		if (body.getType() != BLACKHOLE)
			continue;
		const double before = inflow[body.getId()]; // 0 for a new one
		now[body.getId()] = before + 0.04 * (std::clamp(fallingInto(body), 0.0, 1.0) - before); // comes and goes in about a second
	}
	inflow = std::move(now);
}

void BodyRenderer::addBody(const CelestialBody& body)
{
	switch (body.getType())
	{
	case ROCKY:
	case TERRESTRIAL:
	case GASGIANT:
	{
		const double thin = cloudiness(body);
		const auto [glows, solids] = shapes.getOpacity();
		shapes.fade(1.0 - thin);
		if (thin < 1.0)
			addWorld(body);
		shapes.setOpacity(glows, solids);
		if (thin > 0.0)
			addCloud(body, thin);
		break;
	}
	case BROWNDWARF:
	case STAR:
		addStar(body);
		break;
	case BLACKHOLE:
		break; // drawBlackHoles
	default:
		addRemnant(body);
	}
}

void BodyRenderer::draw(sf::RenderTarget& target, const std::vector<CelestialBody>& bodies)
{
	shapes.begin(target);
	findLights(bodies);
	findPieces(bodies);
	addOpenedStars(bodies);
	for (const auto& body : bodies)
		addBody(body);
	shapes.end(target);
}

// Over the dust, which would hide them at once. The disc is gone before its debris has another shape, the light later.
void BodyRenderer::drawTornBodies(sf::RenderTarget& target, const std::vector<TornBodyFade>& torn)
{
	if (torn.empty())
		return;
	shapes.begin(target);
	for (const auto& fade : torn)
	{
		shapes.setOpacity(fade.left(), std::exp(-fade.age / TORN_DISC_FADE));
		addBody(fade.body);
	}
	shapes.end(target);
}

void BodyRenderer::drawBlackHoles(sf::RenderTarget& target, const std::vector<CelestialBody>& bodies)
{
	shapes.begin(target);
	for (const auto& body : bodies)
	{
		if (body.getType() != BLACKHOLE)
			continue;
		const ShapeBatch::Place place{ body.getPosition() };
		const double radius = drawnRadius(body);
		const double ring = std::max(0.045 * radius, 1.2 * shapes.pixelSize());
		// Matter that falls in is seen as a faint disc around the hole.
		shapes.add(ShapeBatch::INFLOW, place, 4.0 * radius, withAlpha(heat_color(2400.0), 160.0 * inflow[body.getId()]));
		shapes.add(ShapeBatch::DISC, place, radius + ring, sf::Color::White);
		shapes.add(ShapeBatch::DISC, place, radius, sf::Color(20, 20, 20));
	}
	shapes.end(target);
}

std::vector<BloomEffect::Lens> BodyRenderer::findLenses(const std::vector<CelestialBody>& bodies, const sf::View& view, sf::Vector2u windowSize) const
{
	std::vector<BloomEffect::Lens> lenses;
	const float scale = windowSize.x / view.getSize().x;
	const float scale_y = windowSize.y / view.getSize().y;
	const sf::Vector2f middle = sf::Vector2f(windowSize) / 2.0f;
	for (const auto& body : bodies)
	{
		if (body.getType() != BLACKHOLE)
			continue;
		const float radius = static_cast<float>(body.getRadius()) * scale;
		const sf::Vector2f from_centre = body.getPosition() - view.getCenter();
		const sf::Vector2f offset(from_centre.x * scale, from_centre.y * scale_y);
		const float reach = BloomEffect::LENS_REACH * radius;
		if (radius > 1.0f && std::abs(offset.x) < middle.x + reach && std::abs(offset.y) < middle.y + reach)
			lenses.push_back({ middle + offset, radius });
	}
	// The largest ones matter most.
	std::sort(lenses.begin(), lenses.end(), [](const auto& a, const auto& b) { return a.radius > b.radius; });
	if (lenses.size() > BloomEffect::MAX_LENSES)
		lenses.resize(BloomEffect::MAX_LENSES);
	return lenses;
}

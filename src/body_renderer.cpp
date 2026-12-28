#include "body_renderer.h"

#include <algorithm>
#include <cmath>
#include <xmmintrin.h>
#include "HeatSim.h"

namespace
{
	constexpr double MIN_RADIUS_PX = 0.8;      // smaller bodies stay visible as a dot
	constexpr float DETAIL_RADIUS_PX = 2.0f;   // bands and cities appear from this size
	constexpr float NIGHT_DARKNESS = 0.8f;
	constexpr std::size_t OPENED_STAR_GLOWS = 8;
	constexpr double OPENED_STAR_REACH = 11.0; // in radii of a piece times cube root of their number
	constexpr double OPENED_STAR_GLOW = 105.0;
	constexpr double OPENED_STAR_LIMIT = 0.25;  // of the brightness of the screen, as for explosions
	constexpr double GLOW_AVERAGE = 0.26;       // brightness of a glow over its square

	sf::Color brighten(sf::Color color, double amount)
	{
		const auto channel = [amount](int v) { return static_cast<sf::Uint8>(std::clamp(v + amount, 0.0, 255.0)); };
		return { channel(color.r), channel(color.g), channel(color.b), color.a };
	}

	double lifeDensity(const CelestialBody& body)
	{
		const double biomass = body.getLife().getBmass();
		if (body.getSupportedBiomass() > 0)
			return std::clamp(biomass / body.getSupportedBiomass(), 0.0, 1.0);
		return biomass > 0 ? 1.0 : 0.0;
	}

	sf::Color surfaceColor(const CelestialBody& body)
	{
		sf::Color color = body.getType() == GASGIANT ? brighten(body.getAtmosphereColor(), 25)
			: brighten(body.getType() == ROCKY ? sf::Color(130, 108, 95) : sf::Color(102, 122, 146), body.getBrightness());

		// Green biosphere, then also the colour of the civilization.
		const int level = body.getLife().getTypeEnum();
		if (level >= SINGLECELL)
		{
			const double density = lifeDensity(body);
			const sf::Color green(70, 170, 85);
			if (level <= MULTICELL_COMPLEX)
				color = mix_colors(color, green, 0.75 * density * (level == SINGLECELL ? 0.4 : level == MULTICELL_SIMPLE ? 0.7 : 1.0));
			else
			{
				color = mix_colors(color, green, 0.35 * density);
				color = mix_colors(color, mix_colors(body.getLife().getCol(), sf::Color::White, 0.5), 0.28 * density);
			}
		}
		return heated_color(color, body.getTemp() + body.getInnerHeat());
	}

	// Places on a surface that are the same in every frame.
	class SurfaceSpots
	{
		uint64_t seed;

		static uint64_t hash(uint64_t x)
		{
			x += 0x9e3779b97f4a7c15ULL;
			x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
			x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
			return x ^ (x >> 31);
		}

	public:
		explicit SurfaceSpots(const CelestialBody& body) : seed(static_cast<uint64_t>(body.getId() + 1000) * 0x100000001b3ULL) {}

		// 0 to 1
		double number(uint64_t index) const { return (hash(seed + index) >> 11) * (1.0 / 9007199254740992.0); }

		sf::Vector2f position(const CelestialBody& body, uint64_t index, double reach) const
		{
			const double distance = std::sqrt(number(index)) * reach * body.getRadius();
			const double angle = number(index + 1) * 2 * PI;
			// Moved along with the surface when tides stretch the body.
			const double length = 1.0 + body.getTidalStretch(), tide = body.getTidalAngle();
			const double x = std::cos(angle) * distance, y = std::sin(angle) * distance * 0.92;
			const double along = (x * std::cos(tide) + y * std::sin(tide)) * length;
			const double across = (y * std::cos(tide) - x * std::sin(tide)) / std::sqrt(length);
			return body.getPosition() + sf::Vector2f(static_cast<float>(along * std::cos(tide) - across * std::sin(tide)),
				static_cast<float>(along * std::sin(tide) + across * std::cos(tide)));
		}
	};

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
// they look like the body they were, and get their own as they move apart.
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

// The light of stars that tides have opened: one glow around all pieces at first, about as strong
// as that of the star, then along the arc. Not one glow for each piece: hundreds of very faint
// ones add up to the wrong colour.
void BodyRenderer::addOpenedStars(const std::vector<CelestialBody>& bodies)
{
	struct Glow { sf::Vector2f position; double reach; sf::Color color; double alpha; };
	std::vector<Glow> glows;
	std::unordered_map<int, std::vector<const CelestialBody*>> stars;
	for (const auto& body : bodies)
		if (body.isTornFromStar())
			stars[body.getTornFrom()].push_back(&body); // stays in the order from tip to tip
	for (const auto& [id, pieces] : stars)
	{
		const CelestialBody& any = *pieces.front(); // they are all alike
		const double opened = any.getInnerHeat() / INNER_HEAT;
		const double own = 0.8 * std::exp(-any.getAge() / INNER_HEAT_RISE); // that the star had already
		if (opened + own < 0.01)
			continue;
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
		for (const auto [size, brightness] : { std::pair(1.0, 0.7 * opened), std::pair(0.5, opened + own) })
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
	const double dimming = light > OPENED_STAR_LIMIT ? OPENED_STAR_LIMIT / light : 1.0;
	for (const Glow& glow : glows)
		shapes.add(ShapeBatch::GLOW, { glow.position }, glow.reach, withAlpha(glow.color, dimming * glow.alpha));
}

void BodyRenderer::addWorld(const CelestialBody& body)
{
	ShapeBatch::Place place = placeOf(body);
	const double radius = drawnRadius(body);
	const float night = nightStrength(body, place.lightAngle);
	const float detail = static_cast<float>(radius) / shapes.pixelSize();
	const sf::Color color = surfaceColor(body);

	ShapeBatch::GlowShare share;
	if (body.getTornFrom() >= 0)
		share = [this, &body, &place, radius](double reach)
		{
			if (body.isTornFromStar() && reach > 5.0 * radius)
				return 0.0; // addOpenedStars
			return glowShare(body.getTornFrom(), place.position, reach);
		};
	const double temperature = body.getTemp() + body.getInnerHeat();
	shapes.addShine(place, temperature, radius, heat_color(temperature), 1.0, share);

	if (body.getType() == TERRESTRIAL && body.getCurrentAtmosphere() > 0.0)
	{
		const double outer = radius + std::sqrt(body.getCurrentAtmosphere()) * atmoThicknessMult;
		const double alpha = body.getCurrentAtmosphere() * atmoAlphaMult;
		shapes.add(ShapeBatch::DISC, place, outer, withAlpha(body.getAtmosphereColor(), alpha * (1.0f - night)));
		shapes.add(ShapeBatch::DAY_DISC, place, outer, withAlpha(body.getAtmosphereColor(), alpha * night));
	}

	if (body.getType() == GASGIANT && detail >= DETAIL_RADIUS_PX)
	{
		const double last = body.getBandCount() - 1;
		double drawn = 2 * radius;
		for (int i = 0; i < body.getBandCount(); ++i)
		{
			const double bandRadius = radius * (1.0 - std::pow(i / last, 3.0));
			if (drawn - bandRadius < shapes.pixelSize())
				continue; // the outermost bands are too close together to see
			shapes.add(ShapeBatch::DISC, place, bandRadius, brighten(color, body.getBandBrightness(i)));
			drawn = bandRadius;
		}
	}
	else
		shapes.add(ShapeBatch::DISC, place, radius, color);

	const float nearby = 4.0f * static_cast<float>(radius); // reaches the stations
	const bool civilized = body.getLife().getTypeEnum() >= INTELLIGENT_TRIBAL && body.getType() != GASGIANT
		&& lifeDensity(body) > 0.0 && detail >= DETAIL_RADIUS_PX
		&& shapes.visibleArea().intersects({ place.position - sf::Vector2f(nearby, nearby), { 2 * nearby, 2 * nearby } });
	if (civilized)
		addIndustry(body);
	shapes.add(ShapeBatch::NIGHT, place, radius + 0.5 * shapes.pixelSize(), withAlpha(sf::Color::Black, 255.0 * night)); // no light rim
	if (civilized)
	{
		addCityLights(body);
		addStations(body);
	}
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

void BodyRenderer::addIndustry(const CelestialBody& body)
{
	const int level = body.getLife().getTypeEnum();
	if (level < INTELLIGENT_GLOBAL)
		return;
	const SurfaceSpots spots(body);
	const int most = level == INTELLIGENT_GLOBAL ? 16 : level == INTELLIGENT_INTERPLANETARY ? 30 : 22;
	const int count = std::max(1, static_cast<int>(most * civilizationSize(body) * (0.5 + 0.5 * lifeDensity(body))));
	const float half = static_cast<float>(std::max(body.getRadius() * 0.055, 0.4));
	for (int i = 0; i < count; ++i)
	{
		const uint64_t index = 555000ULL + i * 3ULL;
		shapes.addSquare(spots.position(body, index, 0.85), half, half, 0.0f,
			sf::Color(138, 140, 146, static_cast<sf::Uint8>(95 + spots.number(index + 2) * 45)));
	}
}

void BodyRenderer::addCityLights(const CelestialBody& body)
{
	const int level = body.getLife().getTypeEnum();
	const bool tribal = level == INTELLIGENT_TRIBAL;
	const SurfaceSpots spots(body);
	const int most = tribal ? 12 : level == INTELLIGENT_GLOBAL ? 44 : level == INTELLIGENT_INTERPLANETARY ? 84 : 60;
	const double density = lifeDensity(body);
	const int count = std::max(1, static_cast<int>(most * civilizationSize(body) * (tribal ? 0.35 + 0.65 * density : 0.5 + 0.5 * density)));
	const float half = static_cast<float>(std::max(body.getRadius() * 0.018, 0.12));
	for (int i = 0; i < count; ++i)
	{
		const uint64_t index = i * 3ULL;
		shapes.addSquare(spots.position(body, index, 0.82), half, half, 0.0f, tribal ? sf::Color(240, 220, 180, 150)
			: sf::Color(255, 222, 168, static_cast<sf::Uint8>(200 + spots.number(index + 2) * 55)));
	}
}

void BodyRenderer::addStations(const CelestialBody& body)
{
	const int level = body.getLife().getTypeEnum();
	if (level < INTELLIGENT_INTERPLANETARY)
		return;
	const SurfaceSpots spots(body);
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
		const float half = std::max(static_cast<float>(body.getRadius() * 0.07 * (0.8 + 0.3 * size)), 0.8f);
		shapes.addSquare(position, half * 3.5f, half * 0.65f, static_cast<float>(angle + PI / 2), sf::Color(95, 115, 155, 220)); // solar panels
		shapes.add(ShapeBatch::DISC, { position }, half, sf::Color(178, 183, 192, 235));
	}
}

// Matter that falls in is seen as a faint disc around the hole.
void BodyRenderer::addInflow(const CelestialBody& hole, double amount)
{
	const auto known = inflow.find(hole.getId());
	const double before = known == inflow.end() ? 0.0 : known->second;
	const double shown = before + 0.04 * (std::clamp(amount, 0.0, 1.0) - before); // comes and goes in about a second
	nextInflow[hole.getId()] = shown;
	shapes.add(ShapeBatch::INFLOW, { hole.getPosition() }, 4.0 * drawnRadius(hole), withAlpha(heat_color(2400.0), 160.0 * shown));
}

void BodyRenderer::draw(sf::RenderTarget& target, const std::vector<CelestialBody>& bodies)
{
	shapes.begin(target);
	findLights(bodies);
	findPieces(bodies);
	addOpenedStars(bodies);
	for (const auto& body : bodies)
	{
		switch (body.getType())
		{
		case ROCKY:
		case TERRESTRIAL:
		case GASGIANT:
			addWorld(body);
			break;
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
	shapes.end(target);
}

void BodyRenderer::drawBlackHoles(sf::RenderTarget& target, const std::vector<CelestialBody>& bodies, const std::function<double(const CelestialBody&)>& fallingInto)
{
	shapes.begin(target);
	for (const auto& body : bodies)
	{
		if (body.getType() != BLACKHOLE)
			continue;
		const ShapeBatch::Place place{ body.getPosition() };
		const double radius = drawnRadius(body);
		const double ring = std::max(0.045 * radius, 1.2 * shapes.pixelSize());
		addInflow(body, fallingInto(body));
		shapes.add(ShapeBatch::DISC, place, radius + ring, sf::Color::White);
		shapes.add(ShapeBatch::DISC, place, radius, sf::Color(20, 20, 20));
	}
	inflow = std::move(nextInflow);
	nextInflow.clear();
	shapes.end(target);
}

std::vector<BloomEffect::Lens> BodyRenderer::findLenses(const std::vector<CelestialBody>& bodies, const sf::View& view, sf::Vector2u windowSize) const
{
	std::vector<BloomEffect::Lens> lenses;
	const float scale = windowSize.x / view.getSize().x;
	const sf::Vector2f middle = sf::Vector2f(windowSize) / 2.0f;
	for (const auto& body : bodies)
	{
		if (body.getType() != BLACKHOLE)
			continue;
		const float radius = static_cast<float>(body.getRadius()) * scale;
		const sf::Vector2f offset = (body.getPosition() - view.getCenter()) * scale;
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

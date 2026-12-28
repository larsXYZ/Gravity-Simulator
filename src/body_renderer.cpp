#include "body_renderer.h"

#include <algorithm>
#include <cmath>
#include "HeatSim.h"
#include "diagnostics.h"
#include "test_mode.h"

namespace
{
	constexpr double MIN_RADIUS_PX = 0.8;      // smaller bodies stay visible as a dot
	constexpr float DETAIL_RADIUS_PX = 2.0f;   // bands and cities appear from this size
	constexpr float NIGHT_DARKNESS = 0.8f;

	// How a kind is told to body.frag.
	float kindOffset(int kind)
	{
		return 16.0f * static_cast<float>(kind);
	}

	float smoothstep(double from, double to, double value)
	{
		const double t = std::clamp((value - from) / (to - from), 0.0, 1.0);
		return static_cast<float>(t * t * (3.0 - 2.0 * t));
	}

	sf::Color brighten(sf::Color color, double amount)
	{
		const auto channel = [amount](int v) { return static_cast<sf::Uint8>(std::clamp(v + amount, 0.0, 255.0)); };
		return { channel(color.r), channel(color.g), channel(color.b), color.a };
	}

	sf::Color withAlpha(sf::Color color, double alpha)
	{
		color.a = static_cast<sf::Uint8>(std::clamp(std::lround(alpha), 0L, 255L));
		return color;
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
		return heated_color(color, body.getTemp());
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

	// A glow of triangles, for the batch without shaders.
	template <typename ToWorld>
	void appendGlow(sf::VertexArray& triangles, ToWorld toWorld, sf::Color color)
	{
		constexpr int RINGS = 8, CORNERS = 48;
		const auto point = [&](int ring, int corner)
		{
			const float distance = static_cast<float>(ring) / RINGS;
			const float angle = static_cast<float>(2 * PI * corner / CORNERS);
			return sf::Vertex(toWorld(distance * sf::Vector2f(std::cos(angle), std::sin(angle))),
				withAlpha(color, color.a * glow_strength(distance)));
		};
		for (int corner = 0; corner < CORNERS; ++corner)
			for (int ring = 0; ring < RINGS; ++ring)
			{
				const sf::Vertex a = point(ring, corner), b = point(ring + 1, corner);
				const sf::Vertex c = point(ring + 1, corner + 1), d = point(ring, corner + 1);
				for (const sf::Vertex& v : { a, b, c, a, c, d })
					triangles.append(v);
			}
	}

	// Grows with the biomass, so that a civilization keeps gaining lights and industry.
	double civilizationSize(const CelestialBody& body)
	{
		return std::min(1.4, 0.3 + 0.9 * std::log10(1.0 + body.getLife().getBmass()) / 4.5);
	}
}

void BodyRenderer::init()
{
	if (!sf::Shader::isAvailable() || testmode::shadersDisabled())
		return; // BloomEffect reports it
	const std::string path = diag::resolveResourcePath("resources/shaders/body.frag");
	shaded = shader.loadFromFile(path, sf::Shader::Fragment);
	if (!shaded)
		diag::warn("Graphics", "Planets are drawn without light: failed to load body.frag", path);
}

void BodyRenderer::begin(const sf::RenderTarget& target)
{
	const sf::View& view = target.getView();
	visible = { view.getCenter() - view.getSize() / 2.0f, view.getSize() };
	pixel = view.getSize().x / (static_cast<float>(target.getSize().x) * view.getViewport().width);
	vertices.clear();
	vertices.setPrimitiveType(shaded ? sf::Quads : sf::Triangles);
}

void BodyRenderer::end(sf::RenderTarget& target)
{
	if (vertices.getVertexCount() > 0)
		target.draw(vertices, shaded ? sf::RenderStates(&shader) : sf::RenderStates::Default);
}

double BodyRenderer::drawnRadius(const CelestialBody& body) const
{
	return std::max(body.getRadius(), MIN_RADIUS_PX * pixel);
}

BodyRenderer::Place BodyRenderer::placeOf(const CelestialBody& body)
{
	return { body.getPosition(), 0.0f, static_cast<float>(1.0 + body.getTidalStretch()), body.getTidalAngle() };
}

void BodyRenderer::add(Kind kind, const Place& place, double radius, sf::Color color)
{
	if (color.a == 0 || !(radius > 0.0) || !std::isfinite(radius))
		return;
	const auto r = static_cast<float>(radius);
	const float reach = (r + 2.0f * pixel) * place.stretch;
	if (!visible.intersects({ place.position - sf::Vector2f(reach, reach), { 2 * reach, 2 * reach } }))
		return;

	const float c = std::cos(place.stretchAngle), s = std::sin(place.stretchAngle);
	const auto toWorld = [&](sf::Vector2f p)
	{
		p = { p.x * r * place.stretch, p.y * r / std::sqrt(place.stretch) };
		return place.position + sf::Vector2f(c * p.x - s * p.y, s * p.x + c * p.y);
	};

	if (!shaded)
	{
		if (kind == GLOW)
			appendGlow(vertices, toWorld, color);
		else
		{
			const int corners = std::clamp(static_cast<int>(3.0f * std::sqrt(r / pixel)) * 4, 12, 160);
			const auto corner = [&](int i)
			{
				const float angle = static_cast<float>(2 * PI * i / corners);
				return sf::Vertex(toWorld({ std::cos(angle), std::sin(angle) }), color);
			};
			for (int i = 0; i < corners; ++i)
			{
				vertices.append(sf::Vertex(place.position, color));
				vertices.append(corner(i));
				vertices.append(corner(i + 1));
			}
		}
		return;
	}

	// Discs need room for the smooth edge.
	const float half = kind == GLOW ? 1.0f : 1.0f + 1.5f * pixel * place.stretch / r;
	const float turn = place.stretchAngle - place.lightAngle;
	const float tc = std::cos(turn), ts = std::sin(turn);
	for (const sf::Vector2f corner : { sf::Vector2f(-half, -half), sf::Vector2f(half, -half), sf::Vector2f(half, half), sf::Vector2f(-half, half) })
		vertices.append(sf::Vertex(toWorld(corner), color,
			{ tc * corner.x - ts * corner.y + kindOffset(kind), ts * corner.x + tc * corner.y }));
}

void BodyRenderer::addPlain(const sf::Vector2f (&corners)[4], const sf::Color (&colors)[4])
{
	const auto append = [&](int i) { vertices.append(sf::Vertex(corners[i], colors[i], { kindOffset(PLAIN), 0.0f })); };
	if (shaded)
		for (int i : { 0, 1, 2, 3 }) append(i);
	else
		for (int i : { 0, 1, 2, 0, 2, 3 }) append(i);
}

void BodyRenderer::addSquare(sf::Vector2f center, float halfWidth, float halfHeight, float angle, sf::Color color)
{
	const sf::Vector2f x = halfWidth * sf::Vector2f(std::cos(angle), std::sin(angle));
	const sf::Vector2f y = halfHeight * sf::Vector2f(-std::sin(angle), std::cos(angle));
	addPlain({ center - x - y, center + x - y, center + x + y, center - x + y }, { color, color, color, color });
}

void BodyRenderer::findLights(const std::vector<CelestialBody>& bodies)
{
	lights.clear();
	if (!shaded)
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
	const float visibleSize = smoothstep(2.0, 8.0, body.getRadius() / pixel);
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

// Paler in the middle, like a bright light.
void BodyRenderer::addHotDisc(const Place& place, double radius, sf::Color color, double coreBrightness)
{
	if (!shaded)
		coreBrightness = 1.0; // a plain, opaque disc
	add(HOT_DISC, place, radius, withAlpha(color, 255.0 * coreBrightness));
}

void BodyRenderer::addShine(const Place& place, double temperature, double radius, sf::Color color)
{
	if (!std::isfinite(temperature) || temperature < 700.0)
		return;

	// Seen from far away
	if (temperature > 4000.0)
		add(GLOW, place, std::cbrt(temperature / 1000.0) * std::sqrt(radius) * 11.0, withAlpha(color, 55.0 * smoothstep(4000.0, 5000.0, temperature)));
	// Around the body
	if (temperature > 2000.0)
	{
		const double strength = std::clamp((temperature - 2000.0) / 5000.0, 0.0, 1.0);
		add(GLOW, place, radius * (2.2 + strength * 2.2), withAlpha(color, 200.0 * strength));
	}
	// Close to the surface
	add(GLOW, place, radius * 1.4, withAlpha(color, 255.0 * std::clamp((temperature - 700.0) / 800.0, 0.0, 1.0)));
}

void BodyRenderer::addWorld(const CelestialBody& body)
{
	Place place = placeOf(body);
	const double radius = drawnRadius(body);
	const float night = nightStrength(body, place.lightAngle);
	const float detail = static_cast<float>(radius) / pixel;
	const sf::Color color = surfaceColor(body);

	addShine(place, body.getTemp(), radius, heat_color(body.getTemp()));

	if (body.getType() == TERRESTRIAL && body.getCurrentAtmosphere() > 0.0)
	{
		const double outer = radius + std::sqrt(body.getCurrentAtmosphere()) * atmoThicknessMult;
		const double alpha = body.getCurrentAtmosphere() * atmoAlphaMult;
		add(DISC, place, outer, withAlpha(body.getAtmosphereColor(), alpha * (1.0f - night)));
		add(DAY_DISC, place, outer, withAlpha(body.getAtmosphereColor(), alpha * night));
	}

	if (body.getType() == GASGIANT && detail >= DETAIL_RADIUS_PX)
	{
		const double last = body.getBandCount() - 1;
		double drawn = 2 * radius;
		for (int i = 0; i < body.getBandCount(); ++i)
		{
			const double bandRadius = radius * (1.0 - std::pow(i / last, 3.0));
			if (drawn - bandRadius < pixel)
				continue; // the outermost bands are too close together to see
			add(DISC, place, bandRadius, brighten(color, body.getBandBrightness(i)));
			drawn = bandRadius;
		}
	}
	else
		add(DISC, place, radius, color);

	const float nearby = 4.0f * static_cast<float>(radius); // reaches the stations
	const bool civilized = body.getLife().getTypeEnum() >= INTELLIGENT_TRIBAL && body.getType() != GASGIANT
		&& lifeDensity(body) > 0.0 && detail >= DETAIL_RADIUS_PX
		&& visible.intersects({ place.position - sf::Vector2f(nearby, nearby), { 2 * nearby, 2 * nearby } });
	if (civilized)
		addIndustry(body);
	add(NIGHT, place, radius + 0.5 * pixel, withAlpha(sf::Color::Black, 255.0 * night)); // no light rim
	if (civilized)
	{
		addCityLights(body);
		addStations(body);
	}
}

void BodyRenderer::addStar(const CelestialBody& body)
{
	const Place place = placeOf(body);
	const double radius = drawnRadius(body);
	const bool isStar = body.getType() == STAR;
	if (!isStar)
		add(DISC, place, radius, sf::Color(180, 80, 50));
	addShine(place, body.getTemp(), radius, heat_color(std::max(body.getTemp(), 1600.0)));
	if (isStar)
		addHotDisc(place, radius, body.getStarCol(), 0.35 + 0.3 * smoothstep(3000.0, 9000.0, body.getTemp()));
}

void BodyRenderer::addRemnant(const CelestialBody& body)
{
	const Place place = placeOf(body);
	const double radius = drawnRadius(body);

	if (body.getType() == BLACKHOLE)
	{
		add(DISC, place, radius + std::max(2.0, 1.2 * pixel), sf::Color::White);
		add(DISC, place, radius, sf::Color(20, 20, 20));
		return;
	}

	sf::Color shine(200, 200, 220), color(160, 200, 255);
	if (body.getType() == WHITEDWARF)
		shine = color = sf::Color(220, 220, 255);
	else if (body.getSubType() == PULSAR)
		shine = color = sf::Color(140, 230, 255);
	else if (body.getSubType() == MAGNETAR)
		shine = color = sf::Color(200, 160, 255);

	addShine(place, body.getTemp(), radius, shine);
	if (body.getType() == NEUTRONSTAR && body.getSubType() == PULSAR)
		addPulsarBeams(body);
	if (body.isMagnetar())
		addMagnetarGlow(body);
	addHotDisc(place, radius, color, 0.75);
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
		addPlain({ center, end(-PULSAR_BEAM_WIDTH), end(PULSAR_BEAM_WIDTH), center }, { bright, dark, dark, bright });
	}
}

void BodyRenderer::addMagnetarGlow(const CelestialBody& body)
{
	const Place place = placeOf(body);
	const double pulse = 0.7 + 0.3 * std::sin(body.getAge() * MAGNETAR_PULSE_SPEED);
	const double radius = drawnRadius(body);
	add(GLOW, place, radius * 24.0 * MAGNETAR_GLOW_SIZE_MULT, sf::Color(120, 60, 255, static_cast<sf::Uint8>(45 * pulse)));
	add(GLOW, place, radius * 11.0 * MAGNETAR_GLOW_SIZE_MULT, sf::Color(160, 80, 255, static_cast<sf::Uint8>(100 * pulse)));
	add(GLOW, place, radius * 5.0, sf::Color(200, 140, 255, static_cast<sf::Uint8>(180 * pulse)));
	add(GLOW, place, radius * 2.2, sf::Color(220, 180, 255, static_cast<sf::Uint8>(250 * pulse)));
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
		addSquare(spots.position(body, index, 0.85), half, half, 0.0f,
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
		addSquare(spots.position(body, index, 0.82), half, half, 0.0f, tribal ? sf::Color(240, 220, 180, 150)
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
		addSquare(position, half * 3.5f, half * 0.65f, static_cast<float>(angle + PI / 2), sf::Color(95, 115, 155, 220)); // solar panels
		add(DISC, { position }, half, sf::Color(178, 183, 192, 235));
	}
}

void BodyRenderer::draw(sf::RenderTarget& target, const std::vector<CelestialBody>& bodies)
{
	begin(target);
	findLights(bodies);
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
		default:
			addRemnant(body);
		}
	}
	end(target);
}

void BodyRenderer::drawBlackHoleDiscs(sf::RenderTarget& target, const std::vector<CelestialBody>& bodies)
{
	begin(target);
	for (const auto& body : bodies)
		if (body.getType() == BLACKHOLE)
			add(DISC, { body.getPosition() }, drawnRadius(body), sf::Color(20, 20, 20));
	end(target);
}

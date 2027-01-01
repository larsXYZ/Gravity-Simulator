#pragma once
#include <SFML/Graphics.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
#include "sim_objects/celestial_body.h"

// What a world looks like: flat shapes in the colours of what it is made of. Worked out from its state for
// every picture; nothing is remembered. ShapeBatch and body.frag draw it.

// One flat shape: where the ground is lower than `level`. Further from the equator than `pole` (0 there, 1 at
// the poles) it has the colour of its ice.
struct WorldLayer
{
	static constexpr float EVERYWHERE = 3.9f, NO_ICE = 2.0f;
	sf::Color color, ice;
	float level = EVERYWHERE;
	float pole = NO_ICE;
};

// A small round spot, compared with the radius of the disc.
struct Speck { float x = 0.0f, y = 0.0f, radius = 0.0f; };

// Of a giant, from its south to its north.
struct GasBand
{
	float from = 0.0f;	// how far north it starts, from -1 to 1
	int brightness = 0;	// added to the colour of its gas
};

// A plain ring around the world.
struct AirRing
{
	double width = 0.0;	// compared with the radius of the body
	double alpha = 0.0;	// 0 to 255
	sf::Color color;
};

struct WorldLook
{
	static constexpr int MOST_LAYERS = 9;
	bool gas = false;	// no ground and no seas
	int bandCount = 0;	// of a giant, in place of layers
	std::array<GasBand, maxAtmoLayer> bands;
	AirRing air;
	int pattern = 0;
	sf::Color average;	// of everything on the disc, or only the ground if it was not asked for
	float ice = 0.0f;	// part of the disc under it; worked out with the average
	int layerCount = 1, firstSea = 1;	// bare sea floor may lie between the ground and the seas
	std::array<WorldLayer, MOST_LAYERS> layers;	// from the bottom to the top, the ground first
	static constexpr int MOST_SPECKS = 6;
	int speckCount = 0;	// of life on an asteroid, which shows no layers
	sf::Color speckColor;
	std::array<Speck, MOST_SPECKS> specks;
	sf::Color cloudColor = sf::Color::Transparent;	// with how much they hide
	float cloudLevel = 0.0f;	// where their own pattern is lower than this
	float cloudTurn = 0.0f;		// how far they, or the bands, have drifted around the pole, from -pi to pi

	[[nodiscard]] bool hasClouds() const { return cloudColor.a > 0; }
	[[nodiscard]] sf::Color ground() const { return layers[0].color; }
	[[nodiscard]] bool isPlain() const { return layerCount == 1 && layers[0].pole >= 1.0f && !hasClouds() && bandCount == 0; }
};

// Light bodies are lumpy: a few waves around the edge of the disc, two to five on a round, with the area of the
// circle. The id picks one of a fixed number of shapes, so a body keeps its own. Only a look: for everything else it is a circle.
struct Outline
{
	static constexpr int WAVES = 4, BUMPS = 2 * WAVES;
	std::array<float, BUMPS> bumps{};	// cosine and sine part of each wave, compared with the radius
	double turn = 0.0;	// angle by which the body has turned, from -pi to pi

	[[nodiscard]] bool isRound() const { return bumps[0] == 0.0f && bumps[1] == 0.0f; }
	[[nodiscard]] float reach() const;	// at least as far as the highest bump
	[[nodiscard]] double radiusTo(double angle) const;	// of the body, not turned
	[[nodiscard]] sf::Vector2<double> placeOn(sf::Vector2<double> place) const;	// where a place on the disc is on the body
};
// pixels: the radius on the screen. A dot is round.
[[nodiscard]] Outline outlineOf(const CelestialBody& body, double pixels);

// Life in the ground of an asteroid is seen as a few faint specks that keep their places, not under ice.
void addSpecks(WorldLook& look, const CelestialBody& body, double pixels);

// The ground of a world is a few waves on a ball. There is a fixed number of patterns, and the id of a body
// picks one, so that it keeps its seas for as long as it exists, also in save files.
namespace WorldPatterns
{
	inline constexpr int COUNT = 128, WAVES = 6;
	// As the shader gets them: direction x, y, z and phase of each wave, one byte each.
	[[nodiscard]] const std::vector<sf::Uint8>& texels();
}

[[nodiscard]] WorldLook lookOf(const CelestialBody& body, bool withAverage);

// Values all over a disc, worked out once: a civilization asks for hundreds of places in every picture.
struct DiscMap
{
	static constexpr int CELLS = 64;
	std::vector<float> values;

	[[nodiscard]] float at(float x, float y) const	// from -1 to 1
	{
		const float column = (x + 1) * (CELLS / 2), row = (y + 1) * (CELLS / 2);
		const int i = std::clamp(static_cast<int>(column), 0, CELLS - 1), j = std::clamp(static_cast<int>(row), 0, CELLS - 1);
		const float* v = &values[j * (CELLS + 1) + i];
		const float across = column - i, down = row - j;
		return (v[0] + (v[1] - v[0]) * across) * (1 - down) + (v[CELLS + 1] + (v[CELLS + 2] - v[CELLS + 1]) * across) * down;
	}
};

// The ground that neither a sea nor ice covers, as body.frag draws it. Where ice covers all of it, the ground under the ice.
class Land
{
	const DiscMap* heights;
	const DiscMap* northward;
	float sea, pole;	// all lower ground is covered, and all that is further from the equator

	// The corners of the cells of a DiscMap that are on the disc
	static constexpr int ROW = DiscMap::CELLS + 1, CORNERS = ROW * ROW;
	static constexpr double REACH = 0.97;
	static sf::Vector2<double> corner(int index) { return { 2.0 * (index % ROW) / DiscMap::CELLS - 1.0, 2.0 * (index / ROW) / DiscMap::CELLS - 1.0 }; }
	[[nodiscard]] bool isAtCorner(int index) const;

public:
	explicit Land(const WorldLook& look);
	[[nodiscard]] bool exists() const { return heights != nullptr; }
	// A place on land, however little there is: the first in a fixed row that comes to every corner. Only when there is land.
	[[nodiscard]] sf::Vector2<double> search(uint64_t dice) const;
	// Place on the disc (radius 1), y down. Only when there is land.
	[[nodiscard]] bool isAt(double x, double y) const
	{
		const auto fx = static_cast<float>(x), fy = static_cast<float>(y);
		return heights->at(fx, fy) > sea && std::abs(northward->at(fx, fy)) < pole;
	}
};

// Of the civilization: how much of what its land can feed, 0 to 1.
[[nodiscard]] double lifeDensity(const CelestialBody& body);

// From 0 to 1, always the same for a body.
[[nodiscard]] double numberOf(const CelestialBody& body, uint64_t index);

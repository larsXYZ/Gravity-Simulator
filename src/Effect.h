#pragma once
#include <SFML/Graphics.hpp>
#include <vector>
#include "shape_batch.h"
#include "sim_objects/celestial_body.h"

// How much of a torn body is still seen, from 1 to 0. The rest of the light is that of its pieces.
inline double tornBodyLeft(double age) { return std::exp(-age / TORN_BODY_FADE); }

// Effects are only for the eye: nothing in the simulation depends on them.
struct Effect
{
	sf::Vector2f position;
	sf::Vector2f velocity;
	int lifetime = 0; // in updates of the simulation
	int age = 0;

	void update(float timestep)
	{
		position += velocity * timestep;
		++age;
	}
	[[nodiscard]] bool isOver() const { return age >= lifetime; }
	// 0 to 1
	[[nodiscard]] float progress() const { return static_cast<float>(age + 1) / static_cast<float>(lifetime + 1); }
};

// A flash, an expanding ring and a cloud that cools down.
struct Explosion : Effect
{
	double size = 0.0;
};

// The light of a star that is gone.
struct StarshineFade : Effect
{
	double radius = 0.0;
	double temperature = 0.0;
};

// A body that tides have torn, as it was: it fades while its pieces and dust begin to shine, so that neither light
// nor colour jumps. It moves on along the path of the pieces.
struct TornBodyFade
{
	CelestialBody body;
	int heavy_id = -1;
	double age = 0.0; // in time units, like that of the pieces

	void update(const CelestialBody* heavy, bool gravity, double timestep);
	[[nodiscard]] double left() const { return tornBodyLeft(age); }
};

void drawExplosions(ShapeBatch& shapes, const std::vector<Explosion>& explosions);
void drawStarshineFades(ShapeBatch& shapes, const std::vector<StarshineFade>& fades);

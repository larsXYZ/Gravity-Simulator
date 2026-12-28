#pragma once
#include <SFML/Graphics.hpp>
#include <vector>
#include "shape_batch.h"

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

void drawExplosions(ShapeBatch& shapes, const std::vector<Explosion>& explosions);
void drawStarshineFades(ShapeBatch& shapes, const std::vector<StarshineFade>& fades);

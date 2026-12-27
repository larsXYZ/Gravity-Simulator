#pragma once
#include <SFML/Graphics.hpp>
#include <random>
#include "sim_objects/celestial_body.h"
#include "CONSTANTS.h"
#include "HeatSim.h"
#include "rng.h"

class Effect
{
private:
	sf::Vector2f pos;
	sf::Vector2f vel;
	double size;

	int timeExist = 0;
	sf::Color col;
	int id;
	int levetid;

public:

	Effect(sf::Vector2f p, double s, int i, sf::Vector2f v, int l);

	void setpos(sf::Vector2f p);
	void setsize(double s);
	void setcol(sf::Color c);
	sf::Vector2f getpos() const;
	double getsize() const;
	sf::Color getcol() const;
	virtual void render(sf::RenderTarget &w) = 0;
	void setID(int i);
	int getID() const;
	int getAge(double t);
	void move(int t);
	int maxLifeTime() const;
	void setVel(sf::Vector2f a);

	int modernRandomWithLimits(int min, int max)
	{
		std::uniform_int_distribution<int> uniform(min, max);
		return uniform(simrng::engine());
	}
};

class Explosion : public Effect
{
private:

public:
	Explosion(sf::Vector2f p, double s, int i, sf::Vector2f v, int l) : Effect(p, s, i, v, l)
	{
		setcol(sf::Color::Yellow);
	}

	void render(sf::RenderTarget &w)
	{
		//LIGHT - Flash
		if (getAge(0) <= 2)
		{
			sf::Color col = sf::Color(255, 255, 200);
			col.a = EXPLOSION_LIGHT_START_STRENGTH;
			sf::VertexArray vertexArr(sf::TrianglesFan);
			vertexArr.append(sf::Vertex(getpos(), col));
			col.a = 0;

			double deltaAng = 2*PI / ((double)LIGHT_NUMBER_OF_VERTECES);
			double ang = 0;
			double rad = getsize()*getsize()*EXPLOSION_FLASH_SIZE;

			if (getAge(0) == 2) rad /= 2;

			for (int nr = 1; nr < LIGHT_NUMBER_OF_VERTECES; nr++)
			{
				sf::Vector2f pos(getpos().x + cos(ang) * rad, getpos().y + sin(ang) * rad);
				vertexArr.append(sf::Vertex(pos, col));
				ang += deltaAng;
			}
			vertexArr.append(sf::Vertex(sf::Vector2f(getpos().x + rad, getpos().y), col));
			w.draw(vertexArr);
		}

        // SFML's default of 30 points shows as a polygon on large explosions
        constexpr std::size_t CIRCLE_POINTS = 120;
        float life_ratio = (float)getAge(0) / maxLifeTime();
        float expansion = getsize() * life_ratio;

		// Main Body - Layered
        // Inner (White/Hot)
		sf::CircleShape core(expansion * 0.5f, CIRCLE_POINTS);
		core.setFillColor(sf::Color(255, 255, 220, static_cast<sf::Uint8>(255 * (1.0f - life_ratio))));
		core.setPosition(getpos());
		core.setOrigin(expansion * 0.5f, expansion * 0.5f);
		w.draw(core);

        // Middle (Yellow/Orange)
		sf::CircleShape mid(expansion * 0.8f, CIRCLE_POINTS);
		mid.setFillColor(sf::Color(255, 150, 0, static_cast<sf::Uint8>(150 * (1.0f - life_ratio))));
		mid.setPosition(getpos());
		mid.setOrigin(expansion * 0.8f, expansion * 0.8f);
		w.draw(mid);

        // Shockwave Ring
        sf::CircleShape shockwave(expansion * 1.2f, CIRCLE_POINTS);
        shockwave.setFillColor(sf::Color::Transparent);
        shockwave.setOutlineColor(sf::Color(200, 200, 255, static_cast<sf::Uint8>(100 * (1.0f - life_ratio))));
        shockwave.setOutlineThickness(2.0f);
        shockwave.setPosition(getpos());
        shockwave.setOrigin(expansion * 1.2f, expansion * 1.2f);
        w.draw(shockwave);
	}
};


class Trail : public Effect
{
private:
	sf::CircleShape royk;
	bool destroyme = false;

public:
	Trail(sf::Vector2f p,  int l) : Effect(p,0,0,sf::Vector2f(0,0),l)
	{
		setcol(sf::Color(0, 255, 255,130));
		royk.setRadius(TRAILRAD);
		royk.setFillColor(getcol());
		royk.setOrigin(TRAILRAD, TRAILRAD);
	}
	void render(sf::RenderTarget &w) override
	{
		render(w, 1.0f);
	}

	// zoom is click_and_drag_handler.get_zoom(): world units per screen
	// pixel (1.0 = 1 world unit per pixel). Same convention as
	// Bound::render / Space::drawLifeVisuals, which scale a world-space
	// size by zoom to keep its on-screen size constant.
	void render(sf::RenderTarget &w, float zoom)
	{
		const int max_life = maxLifeTime();
		float life_ratio = 0.0f;
		if (max_life > 0)
		{
			life_ratio = static_cast<float>(getAge(0)) / static_cast<float>(max_life);
			if (life_ratio < 0.0f) life_ratio = 0.0f;
			if (life_ratio > 1.0f) life_ratio = 1.0f;
		}
		else
		{
			life_ratio = 1.0f;
		}

		// Screen-space sizing: at least TRAIL_MIN_SCREEN_RADIUS px on
		// screen regardless of zoom, but never below the historic
		// world-space TRAILRAD when zoomed in.
		float screen_rad_world = TRAIL_MIN_SCREEN_RADIUS * zoom;
		float rad = screen_rad_world > static_cast<float>(TRAILRAD)
			? screen_rad_world
			: static_cast<float>(TRAILRAD);

		sf::Color col = getcol(); // base alpha 130
		col.a = static_cast<sf::Uint8>(static_cast<float>(col.a) * (1.0f - life_ratio));

		royk.setRadius(rad);
		royk.setOrigin(rad, rad);
		royk.setFillColor(col);
		royk.setPosition(getpos().x, getpos().y);

		w.draw(royk);
	}
	bool killMe()
	{
		return destroyme;
	}
};

class StarshineFade : public Effect
{
private:
	sf::Color color;
	double long_range_luminosity;
	double short_range_luminosity;

public:
	StarshineFade(sf::Vector2f p, sf::Vector2f v, sf::Color col, double lr_lum, double sr_lum, int l)
		: Effect(p, 0, 0, v, l), color(col), long_range_luminosity(lr_lum), short_range_luminosity(sr_lum)
	{}

	void render(sf::RenderTarget& w)
	{
		float life_ratio = (float)getAge(0) / maxLifeTime();
		if (life_ratio >= 1.0f) return;

		sf::Color col = color;
		float fade = 1.0f - life_ratio;

		// Fading long range light
		sf::Color lr_col = col;
		lr_col.a = static_cast<sf::Uint8>(50 * fade);
		render_shine(w, getpos(), lr_col, long_range_luminosity);

		// Fading short range light
		sf::Color sr_col = col;
		sr_col.a = static_cast<sf::Uint8>(250 * std::max(0.f,(1.f - 7.f*life_ratio)));
		render_shine(w, getpos(), sr_col, short_range_luminosity);
	}
};

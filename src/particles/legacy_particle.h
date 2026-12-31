#pragma once

#include "particle.h"
#include "../HeatSim.h"

class LegacyParticle : public IParticle
{	
	sf::Vector2f velocity;
	sf::Vector2f position;
	sf::Color current_color;
	sf::Color glow_color;    // heat_color of the shown temperature: too slow to find for every picture
	double temp{ 0.0 };
	double radius;
	bool ice{ false };
	double born;             // -1 when unknown (loaded from a file)
	double inner_heat{ 0.0 }; // of matter from inside a star, see INNER_HEAT
	double laid_open;        // 0 to 1: how much of it is seen

public:
	LegacyParticle(const sf::Vector2f & position, const sf::Vector2f & velocity, double size, double removal_time, double initial_temp, bool ice = false, double born = -1.0, double inner_heat = 0.0)
		: IParticle(removal_time), velocity(velocity), position(position), radius(size), temp(initial_temp), ice(ice), born(born), inner_heat(inner_heat), laid_open(born < 0.0 ? 1.0 : 0.0)
	{
		update_color();
	}

	void move(double timestep) override
	{
		position += velocity * static_cast<float>(timestep);
	}

	void set_velocity(const sf::Vector2f& velocity_) override
	{
		velocity = velocity_;
	}

	sf::Vector2f get_position() const override
	{
		return position;
	}

	sf::Vector2f get_velocity() const override
	{
		return velocity;
	}

	void absorb_heat(double heat)
	{
        double mass = radius * radius * radius; 
        if (mass < 1.0) mass = 1.0; 
        temp += heat / mass;
		if (temp > MAX_TEMP) temp = MAX_TEMP;
	}

	void cool_down(double timestep)
	{
		double cooling = calculate_cooling(temp, radius, timestep);
        double mass = radius * radius * radius;
        if (mass < 1.0) mass = 1.0;
		// Slow down cooling
		temp -= (cooling / mass) / 10.0; 
        if (temp < 0) temp = 0;
		if (inner_heat > 0.0)
		{
			inner_heat = inner_heat < 1.0 ? 0.0 : inner_heat * std::exp(-timestep / INNER_HEAT_TIME);
			laid_open = 1.0 - (1.0 - laid_open) * std::exp(-timestep / INNER_HEAT_RISE);
		}
        update_color();
	}

    void update_color()
    {
        const sf::Color own = ice ? sf::Color(210, 220, 240, 200) : sf::Color(100, 100, 100, 100);
        glow_color = heat_color(get_shown_temp());
        current_color = heated_color(own, get_shown_temp(), glow_color); // glowing dust is also denser to the eye
    }

    double get_radius() const { return radius; }
    double get_render_radius() const { return ice ? radius * 2.0 : radius; }
    sf::Color get_color() const { return current_color; }
    sf::Color get_glow_color() const { return glow_color; }
    double get_temp() const { return temp; }
	double get_shown_temp() const { return temp + laid_open * inner_heat; }
	double get_inner_heat() const { return inner_heat; }
	double get_born() const { return born; }
	// Of the light around it; 0 when it is too cold to glow. Above GLOW_LEVELS_OFF it soon stops
	// growing: the dust of an exploded hot star would otherwise cover the view as a fog.
	double get_glow_radius() const
	{
		const double t = get_shown_temp();
		double scale = t > 500.0 ? std::sqrt(t - 500.0) / 30.0 : 0.0;
		if (t > GLOW_LEVELS_OFF)
		{
			const double level = std::sqrt(GLOW_LEVELS_OFF - 500.0) / 30.0;
			scale = level + GLOW_GROWTH_LEFT * (1.0 - std::exp((level - scale) / GLOW_GROWTH_LEFT));
		}
		return scale > 0.1 ? get_render_radius() * scale : 0.0;
	}
    bool is_ice() const { return ice; }
};
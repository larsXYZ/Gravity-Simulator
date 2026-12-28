#pragma once

#include "particle.h"
#include "../HeatSim.h"

class LegacyParticle : public IParticle
{	
	sf::Vector2f velocity;
	sf::Vector2f position;
	sf::Color current_color;
	double temp{ 0.0 };
	double radius;
	bool ice{ false };

public:
	LegacyParticle(const sf::Vector2f & position, const sf::Vector2f & velocity, double size, double removal_time, double initial_temp, bool ice = false)
		: IParticle(removal_time), velocity(velocity), position(position), radius(size), temp(initial_temp), ice(ice)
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
        update_color();
	}

    void update_color()
    {
        const sf::Color own = ice ? sf::Color(210, 220, 240, 200) : sf::Color(100, 100, 100, 100);
        current_color = heated_color(own, temp); // glowing dust is also denser to the eye
    }

    double get_radius() const { return radius; }
    double get_render_radius() const { return ice ? radius * 2.0 : radius; }
    sf::Color get_color() const { return current_color; }
    double get_temp() const { return temp; }
    bool is_ice() const { return ice; }
};
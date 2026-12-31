#pragma once
#include <SFML/Graphics.hpp>
#include "sim_objects/celestial_body.h"
#include "user_functions.h"
#include <deque>

class Space;

struct Projectile {
    sf::Vector2f pos;
    sf::Vector2f vel;
    int life;
    double power;
    double age;
    std::deque<sf::Vector2f> trail;

    static double getRad(double power, double age) { return getRadByPower(power) + 0.01 * age * power;}
    static double getRadByPower(double power) { return 2.f * power; }
};

class SpaceShip
{
	sf::Vector2f pos;
	sf::Vector2f speed;
	double acc;
	float angle;
    float angular_velocity{ 0.0f };
	double mass = 1;
	int isFiring;
	bool exist;
	double maxCollisionSpeed = 0.5;

	// Landing
	bool landed{ false };
	int landedPlanetId{ -1 };
	double landedSurfaceAngle{ 0.0 }; // Radians, outward normal from planet centre
	int timeAtGround{ 0 };
	sf::Vector2f prevPos{ 0.f, 0.f }; // Position before the last move() integration (swept contact)

	sf::RectangleShape ship; // Will be replaced by custom drawing

    // Energy cannon
    std::vector<Projectile> projectiles;
    double shoot_cooldown{ 0 };
    double charge_level{ 0.0 };
    bool is_charging{ false };

    // Tug
    bool tug_active{ false };
    int tug_target_id{ -1 };
    double tug_rest_length{ 0.0 };
    float tug_activity_score{ 0.0f };

    struct GrappleHook {
        sf::Vector2f pos;
        sf::Vector2f vel;
        bool flying{ false };
    } grapple;

    // Shield
    float shield_active_timer{ 0.0f };
    const float shield_radius{ 30.0f };
    double shield_energy{ SHIELD_MAX_ENERGY };
    double shield_recovery_pause_timer{ 0 };

    // Trajectory
    bool trajectory_active{ false };
    PredictionResult last_prediction;

    friend class Space;

public:
    enum class Tool { ENERGY_CANNON, GRAPPLE, TRAJECTORY };

private:
    Tool current_tool{ Tool::ENERGY_CANNON };
    bool space_key_prev{ false };

    void landOn(const Planet& planet, const sf::Vector2f& contactPoint);
    void clearLanding();

public:

	SpaceShip();
	SpaceShip(sf::Vector2f p);

	int move(float timeStep);
    void checkShield(Space& space, double dt);
    void handleInput(Space& space, double dt);
    void switchTool(Space& space);
    std::string getToolName() const;

	bool pullofGravity(Planet forcer, SpaceShip &ship, float timeStep, bool gravity_enabled);
	sf::Vector2f getpos() const;
    sf::Vector2f getPosition() const { return pos; }
	sf::Vector2f getvel() const;
    double getMass() const { return mass; }
    double getRadius() const { return 0.0; }
	void reset(sf::Vector2f p);
	void destroy();
	double getMaxCollisionSpeed() const;
    bool isLanded() const { return landed; }
    int getLandedPlanetId() const { return landedPlanetId; }
    int getTimeAtGround() const { return timeAtGround; }
    double getShieldEnergy() const { return shield_energy; }
	bool isExist() const;
	float getAngle() const;
    void missileHit(Space& space);
	
	void draw(sf::RenderTarget &w);

    // New Features
    void startCharge();
    void updateCharge(double dt);
    void shoot(Space &space);
    double chargeLevelToPower(double charge_level);
    void updateProjectiles(double dt, Space& space);
    void renderProjectiles(sf::RenderTarget& window);
    void renderCharge(sf::RenderTarget& window);
    void checkProjectileCollisions(Space& space, double dt);

    void toggleTug(Space& space);
    void shootGrapple();
    void updateGrapple(double dt, Space& space);
    void updateTug(Space& space, double dt);
    void renderTug(sf::RenderTarget& window, Space& space);

    void updateTrajectory(Space& space);
    void renderTrajectory(sf::RenderTarget& window, float zoom);
};
#include "Spaceship.h"
#include "space.h"
#include "CONSTANTS.h"
#include "input.h"
#include "HeatSim.h"
#include "physics_utils.h"
#include <iostream>

namespace
{
	// Landing tuning. Kept local to the spaceship so no extra global constants are needed.
	constexpr double kLandingSnapOffset = 3.8;   // Ship centre sits this far above the surface
	constexpr int kLandingLockFrames = 60;       // Frames controls stay locked after touching down
	constexpr double kTakeoffBoost = 0.45;       // Outward speed added on take-off (< maxCollisionSpeed 0.5)
	constexpr double kSegmentEpsilon = 1e-6;

	// Only solid worlds (rocky/terrestrial) under the terrestrial mass limit can be landed on, not gas clouds.
	bool isLandableBody(const Planet& planet)
	{
		if (planet.isMarkedForRemoval()) return false;
		const BodyType type = planet.getType();
		return (type == ROCKY || type == TERRESTRIAL) && planet.getMass() < TERRESTRIALLIMIT && !planet.isCloud();
	}

	// Returns the first point where segment [a, b] enters the circle (center, radius).
	// Used to catch slow approaches that would otherwise tunnel through a small world
	// in a single large-timestep jump.
	bool segmentCircleEntry(const sf::Vector2f& a, const sf::Vector2f& b,
		const sf::Vector2f& center, double radius, sf::Vector2f& outEntry)
	{
		const sf::Vector2f d = b - a;
		const sf::Vector2f f = a - center;
		const double r2 = radius * radius;
		const double cCoef = static_cast<double>(f.x) * f.x + static_cast<double>(f.y) * f.y - r2;
		if (cCoef <= 0.0) return false; // Started on/inside and (if ending outside) is leaving
		const double aCoef = static_cast<double>(d.x) * d.x + static_cast<double>(d.y) * d.y;
		if (aCoef < kSegmentEpsilon) return false; // Did not move and is outside
		const double bCoef = 2.0 * (static_cast<double>(f.x) * d.x + static_cast<double>(f.y) * d.y);
		const double disc = bCoef * bCoef - 4.0 * aCoef * cCoef;
		if (disc < 0.0) return false;
		const double t = (-bCoef - std::sqrt(disc)) / (2.0 * aCoef);
		if (t < 0.0 || t > 1.0) return false;
		outEntry = a + d * static_cast<float>(t);
		return true;
	}
}

SpaceShip::SpaceShip(sf::Vector2f p)
{
	pos = p;
	prevPos = p;
	speed = {0,0};
	angle = 0;
    angular_velocity = 0;
	acc = 0;
	isFiring = false;
	exist = false;
}

SpaceShip::SpaceShip()
{
	pos = {0,0};
	prevPos = {0,0};
	speed = {0,0};
	angle = 0;
    angular_velocity = 0;
	acc = 0;
	isFiring = false;
	exist = false;
}

int SpaceShip::move(float timeStep)
{
    if (shoot_cooldown > 0)
        shoot_cooldown -= timeStep;

    if (shield_recovery_pause_timer > 0)
        shield_recovery_pause_timer -= timeStep;
    else if (shield_energy < SHIELD_MAX_ENERGY)
    {
        shield_energy += SHIELD_RECOVERY_RATE * timeStep;
        if (shield_energy > SHIELD_MAX_ENERGY) shield_energy = SHIELD_MAX_ENERGY;
    }

	if (exist)
	{
		// Remember where this frame started so pullofGravity() can sweep for surface contact.
		prevPos = pos;

		if (landed)
		{
			timeAtGround += 1;
			angular_velocity = 0.0f;

			const bool up = input::isKeyDown(sf::Keyboard::Up) &&
				!input::isKeyDown(sf::Keyboard::Down);
			if (up && timeAtGround > kLandingLockFrames)
			{
				// Lift off: push away from the surface along the stored outward normal.
				// Speed already contains the planet's velocity from the landed state.
				const double dirX = std::cos(landedSurfaceAngle);
				const double dirY = std::sin(landedSurfaceAngle);
				landed = false;
				landedPlanetId = -1;
				timeAtGround = 0;
				angular_velocity = 0.0f;
				acc = 0;
				isFiring = 1;
				speed.x += static_cast<float>(dirX * kTakeoffBoost);
				speed.y += static_cast<float>(dirY * kTakeoffBoost);
				pos.x += speed.x * timeStep;
				pos.y += speed.y * timeStep;
				return isFiring;
			}

			// Still parked: thrust, turning and movement are locked until take-off.
			acc = 0;
			isFiring = 0;
			return isFiring;
		}

		// Thrust
		if (input::isKeyDown(sf::Keyboard::Up) && !input::isKeyDown(sf::Keyboard::Down))
		{
			acc = 0.005;
			isFiring = 1;
		}
		else if (input::isKeyDown(sf::Keyboard::Down) && !input::isKeyDown(sf::Keyboard::Up))
		{
			acc = -0.002; // Weaker reverse thrust
			isFiring = -1;
		}
		else
		{
			acc = 0;
			isFiring = 0;
		}

		// Turning Physics
        const float turn_acc = 0.002f;
        const float max_turn_speed = 0.3f;
        const float damping = 0.55f;

		if (input::isKeyDown(sf::Keyboard::Left)) 
            angular_velocity -= turn_acc * timeStep;
		else if (input::isKeyDown(sf::Keyboard::Right)) 
            angular_velocity += turn_acc * timeStep;
        else
            angular_velocity *= damping; // Dampen when not turning

        if (angular_velocity > max_turn_speed) angular_velocity = max_turn_speed;
        if (angular_velocity < -max_turn_speed) angular_velocity = -max_turn_speed;

        angle += angular_velocity * timeStep;

		speed.x += acc * cos(2 * PI*angle / 360);
		speed.y += acc * sin(2 * PI*angle / 360);

		pos.x += speed.x * timeStep;
		pos.y += speed.y * timeStep;
	}

	return isFiring;
}

void SpaceShip::draw(sf::RenderTarget &w)
{
	if (exist)
	{
        // Shield Visualization
        if (shield_active_timer > 0)
        {
            sf::CircleShape shield(shield_radius);
            shield.setOrigin(shield_radius, shield_radius);
            shield.setPosition(pos);
            
            float ratio = std::clamp(shield_active_timer / 250.0f, 0.0f, 1.0f);
            
            sf::Color shieldCol(0, 100, 255, static_cast<sf::Uint8>(100 * ratio));
            shield.setFillColor(shieldCol);
            
            shield.setOutlineColor(sf::Color(100, 200, 255, static_cast<sf::Uint8>(200 * ratio)));
            shield.setOutlineThickness(2.0f);

            w.draw(shield);
        }

        // Define Ship Shape
        sf::Transform transform;
        transform.translate(pos);
        transform.rotate(angle);

        sf::VertexArray chassis(sf::Triangles, 3);
        
        // Main Body (Sleek Triangle)
        chassis[0].position = {10.f, 0.f}; // Nose
        chassis[0].color = sf::Color(200, 200, 200);
        chassis[1].position = {-7.f, -6.f}; // Rear Left
        chassis[1].color = sf::Color(100, 100, 100);
        chassis[2].position = {-7.f, 6.f}; // Rear Right
        chassis[2].color = sf::Color(100, 100, 100);

        // Cockpit
        sf::VertexArray cockpit(sf::Triangles, 3);
        cockpit[0].position = {2.f, 0.f};
        cockpit[0].color = sf::Color(100, 200, 255);
        cockpit[1].position = {-2.f, -2.f};
        cockpit[1].color = sf::Color(0, 50, 100);
        cockpit[2].position = {-2.f, 2.f};
        cockpit[2].color = sf::Color(0, 50, 100);

        // Wings/Details
        sf::VertexArray wings(sf::Lines);
        wings.append(sf::Vertex({-7.f, -6.f}, sf::Color::Red));
        wings.append(sf::Vertex({-7.f, 6.f}, sf::Color::Red));

        // Engine Burn
        if (isFiring == 1)
        {
            float flicker = (rand() % 10) / 10.0f + 0.5f;
            sf::VertexArray flame(sf::Triangles, 3);
            flame[0].position = {-7.f, 0.f};
            flame[0].color = sf::Color::Yellow;
            flame[1].position = {-7.f - 10.f * flicker, -3.f};
            flame[1].color = sf::Color::Transparent;
            flame[2].position = {-7.f - 10.f * flicker, 3.f};
            flame[2].color = sf::Color::Transparent;
            
            w.draw(flame, transform);
        }
        else if (isFiring == -1)
        {
            // Reverse thrusters (front side)
            sf::VertexArray rev(sf::Lines);
            rev.append(sf::Vertex({5.f, 2.f}, sf::Color::Yellow));
            rev.append(sf::Vertex({8.f, 4.f}, sf::Color::Transparent));
            rev.append(sf::Vertex({5.f, -2.f}, sf::Color::Yellow));
            rev.append(sf::Vertex({8.f, -4.f}, sf::Color::Transparent));
            w.draw(rev, transform);
        }

        w.draw(chassis, transform);
        w.draw(cockpit, transform);
        w.draw(wings, transform);
	}
}

sf::Vector2f SpaceShip::getpos() const
{
	return pos;
}

sf::Vector2f SpaceShip::getvel() const
{
	return speed;
}

float SpaceShip::getAngle() const
{
	return angle;
}

void SpaceShip::landOn(const Planet& planet, const sf::Vector2f& contactPoint)
{
	const sf::Vector2f planetPos = planet.getPosition();
	double dx = contactPoint.x - planetPos.x;
	double dy = contactPoint.y - planetPos.y;
	if (std::hypot(dx, dy) < kSegmentEpsilon)
	{
		// Degenerate contact right at the centre: fall back to the ship position.
		dx = pos.x - planetPos.x;
		dy = pos.y - planetPos.y;
	}
	landedSurfaceAngle = (std::hypot(dx, dy) >= kSegmentEpsilon) ? std::atan2(dy, dx) : 0.0;

	landed = true;
	landedPlanetId = planet.getId();
	timeAtGround = 0;
	acc = 0;
	isFiring = 0;
	angular_velocity = 0.0f;
	is_charging = false;
	charge_level = 0.0;

	const double nx = std::cos(landedSurfaceAngle);
	const double ny = std::sin(landedSurfaceAngle);
	const double snapDist = planet.getRadius() + kLandingSnapOffset;
	pos.x = static_cast<float>(planetPos.x + snapDist * nx);
	pos.y = static_cast<float>(planetPos.y + snapDist * ny);
	prevPos = pos;
	speed = planet.getVelocity();
	// Nose points away from the surface (outward normal), matching take-off thrust.
	angle = static_cast<float>(landedSurfaceAngle * 180.0 / PI);
}

void SpaceShip::clearLanding()
{
	landed = false;
	landedPlanetId = -1;
	landedSurfaceAngle = 0.0;
	timeAtGround = 0;
}

bool SpaceShip::pullofGravity(Planet forcer, SpaceShip &ship, float timeStep, bool gravity_enabled)
{
	if (landed)
	{
		// Riding the landed body: ignore every other body's gravity/contact.
		if (forcer.getId() != landedPlanetId)
			return true;

		if (!isLandableBody(forcer))
		{
			clearLanding();
			return true;
		}

		// Position/velocity lock: stay attached at the same relative surface angle.
		const sf::Vector2f planetPos = forcer.getPosition();
		const double nx = std::cos(landedSurfaceAngle);
		const double ny = std::sin(landedSurfaceAngle);
		const double snapDist = forcer.getRadius() + kLandingSnapOffset;
		pos.x = static_cast<float>(planetPos.x + snapDist * nx);
		pos.y = static_cast<float>(planetPos.y + snapDist * ny);
		speed = forcer.getVelocity();
		angle = static_cast<float>(landedSurfaceAngle * 180.0 / PI);
		angular_velocity = 0.0f;
		acc = 0;
		return true;
	}

	DistanceCalculationResult distRes = PhysicsUtils::calculateDistance(ship, forcer);

	const sf::Vector2f planetPos = forcer.getPosition();
	const double planetRadius = forcer.getRadius();
	const double relSpeed = std::hypot(
		static_cast<double>(speed.x) - static_cast<double>(forcer.getxv()),
		static_cast<double>(speed.y) - static_cast<double>(forcer.getyv()));
	const bool slowEnoughToLand = isLandableBody(forcer) && relSpeed <= maxCollisionSpeed;

	bool contact = distRes.dist < planetRadius;
	sf::Vector2f contactPoint = pos;
	if (!contact && slowEnoughToLand)
	{
		// Swept check along this frame's travel so slow approaches cannot tunnel
		// through small worlds at large timesteps; fast approaches keep the old
		// instantaneous check so the shield collision path is preserved.
		sf::Vector2f entryPoint;
		if (segmentCircleEntry(prevPos, pos, planetPos, planetRadius, entryPoint))
		{
			contact = true;
			contactPoint = entryPoint;
		}
	}

    // Slow touch on a solid world lands; anything else destroys the ship as before.
	if (contact)
	{
		if (slowEnoughToLand)
		{
			landOn(forcer, contactPoint);
			return true;
		}
		destroy();
		return false;
	}
	else if (gravity_enabled)
	{
		Acceleration2D acc_sum;
		PhysicsUtils::accumulate_acceleration(distRes, acc_sum, forcer);

		speed.x += acc_sum.x * timeStep / mass;
		speed.y += acc_sum.y * timeStep / mass;
	}

	return true;
}

void SpaceShip::reset(sf::Vector2f p)
{
	pos = p;
	prevPos = p;
	speed = {0,0};
    angle = 0;
    angular_velocity = 0;
	exist = true;
    clearLanding();
    projectiles.clear();
    tug_active = false;
    tug_target_id = -1;
    grapple.flying = false;
    charge_level = 0.0;
    is_charging = false;
}

double SpaceShip::getMaxCollisionSpeed() const
{
	return maxCollisionSpeed;
}

void SpaceShip::destroy()
{
	exist = false;
	isFiring = 0;
	clearLanding();
}

bool SpaceShip::isExist() const
{
	return exist;
}

void SpaceShip::startCharge()
{
    if (!exist || shoot_cooldown > 0) return;
    is_charging = true;
}

void SpaceShip::updateCharge(double dt)
{
    if (is_charging)
    {
        charge_level += PROJECTILE_CHARGE_SPEED * dt;
        if (charge_level > PROJECTILE_MAX_CHARGE) charge_level = PROJECTILE_MAX_CHARGE;
    }
}

void SpaceShip::shoot(Space& space)
{
    if (!exist || !is_charging) return;

    is_charging = false;
    
    sf::Vector2f p_vel;
    double rad_angle = 2 * PI * angle / 360.0;
    
    p_vel.x = speed.x + cos(rad_angle) * PROJECTILE_SPEED;
    p_vel.y = speed.y + sin(rad_angle) * PROJECTILE_SPEED;

    // Spawn slightly in front
    sf::Vector2f p_pos = pos;
    p_pos.x += cos(rad_angle) * 10;
    p_pos.y += sin(rad_angle) * 10;

    double power = chargeLevelToPower(charge_level);

    // Recoil
    double recoil_force = 0.001 * power;
    speed.x -= cos(rad_angle) * recoil_force;
    speed.y -= sin(rad_angle) * recoil_force;

    projectiles.push_back({ p_pos, p_vel, PROJECTILE_LIFESPAN, power, 0.0 });
    shoot_cooldown = PROJECTILE_COOLDOWN;
    charge_level = 0.0;
}

double SpaceShip::chargeLevelToPower(double charge_level)
{
    return 1.0 + (charge_level / PROJECTILE_MAX_CHARGE) * 4.0;
}

void SpaceShip::updateProjectiles(double dt, Space& space)
{
    for (auto& p : projectiles)
    {
        p.pos.x += p.vel.x * dt;
        p.pos.y += p.vel.y * dt;
        p.life -= dt;
        p.age += dt;

        // Trail logic
        if (p.power > 2.0)
        {
            p.trail.push_front(p.pos);
            if (p.trail.size() > 20u) p.trail.pop_back();
        }

        // Smoke emission scaling with power
        double smoke_chance = p.power * 2.0; // Higher power = more smoke
        if (space.uniform_random(0.0, 10.0) < smoke_chance)
        {
             // Randomize smoke position slightly perpendicular to velocity
             sf::Vector2f dir = p.vel / std::hypot(p.vel.x, p.vel.y);
             sf::Vector2f perp(-dir.y, dir.x);
             double offset = space.uniform_random(-2.0, 2.0);
             
             sf::Vector2f smoke_pos = p.pos + perp * (float)offset;
             sf::Vector2f smoke_vel = p.vel * 0.1f + sf::Vector2f(space.uniform_random(-0.5, 0.5), space.uniform_random(-0.5, 0.5));

             space.addParticle(smoke_pos, smoke_vel, p.power * 0.6, space.uniform_random(150, 300));
        }
    }
    std::erase_if(projectiles, [](const Projectile& p) { return p.life <= 0; });
}

void SpaceShip::shootGrapple()
{
    if (tug_active || grapple.flying) return;

    grapple.flying = true;
    grapple.pos = pos;

    double rad_angle = 2 * PI * angle / 360.0;
    const double GRAPPLE_SPEED = 3.0;

    grapple.vel.x = speed.x + cos(rad_angle) * GRAPPLE_SPEED;
    grapple.vel.y = speed.y + sin(rad_angle) * GRAPPLE_SPEED;
}

void SpaceShip::updateGrapple(double dt, Space& space)
{
    if (!grapple.flying) return;

    sf::Vector2f start = grapple.pos;
    sf::Vector2f movement = grapple.vel * (float)dt;
    sf::Vector2f end = start + movement;
    grapple.pos = end;

    // Check for collisions with planets
    for (const auto& planet : space.planets)
    {
        sf::Vector2f planetPos(planet.getx(), planet.gety());
        sf::Vector2f intersection;

        if (PhysicsUtils::segmentIntersectsCircle(start, end, planetPos, planet.getRadius(), intersection))
        {
            // HIT!
            grapple.flying = false;
            
            // Check if supported (Not stars or compact remnants)
            bool supported = !planet.isAnyStarType() && !planet.isCompactRemnant();

            if (supported)
            {
                tug_active = true;
                tug_target_id = planet.getId();
                
                double dx = planet.getx() - pos.x;
                double dy = planet.gety() - pos.y;
                tug_rest_length = std::hypot(dx, dy);
                tug_activity_score = 0.5f; // Initial tension
            }
            return;
        }
    }

    // Range limit for grapple
    double dx = grapple.pos.x - pos.x;
    double dy = grapple.pos.y - pos.y;
    if (std::hypot(dx, dy) > TUG_RANGE * 1.5)
    {
        grapple.flying = false;
    }
}

void SpaceShip::renderCharge(sf::RenderTarget& window)
{
    if (!is_charging) return;

    double rad_angle = 2 * PI * angle / 360.0;
    
    // Draw Aim Line
    sf::Vector2f end_pos;
    end_pos.x = pos.x + cos(rad_angle) * 1000.0f; // Long aiming line
    end_pos.y = pos.y + sin(rad_angle) * 1000.0f;

    sf::Vertex line[] =
    {
        sf::Vertex(pos, sf::Color(255, 255, 255, 50)),
        sf::Vertex(end_pos, sf::Color(255, 255, 255, 0))
    };
    window.draw(line, 2, sf::PrimitiveType::Lines);

    // Draw Charge Indicator (Growing sphere at nose)
    float charge_ratio = charge_level / PROJECTILE_MAX_CHARGE;
    float size = Projectile::getRadByPower(chargeLevelToPower(charge_level));
    
    sf::CircleShape charge_ball(size);
    charge_ball.setOrigin(size, size);
    charge_ball.setPosition(pos.x + cos(rad_angle) * 10, pos.y + sin(rad_angle) * 10);
    
    // Color shift from Yellow to Red/White
    sf::Uint8 r = 255;
    sf::Uint8 g = static_cast<sf::Uint8>(255 * (1.0f - charge_ratio));
    sf::Uint8 b = static_cast<sf::Uint8>(255 * charge_ratio); // Bluer/Whiter at high energy
    
    sf::Color glow_col(r, g, b);
    
    charge_ball.setFillColor(sf::Color(r, g, b, 200));
    window.draw(charge_ball);

    // Glow Effect
    render_shine(window, charge_ball.getPosition(), glow_col, size * 2.0 + charge_ratio * 10.0);
}

void SpaceShip::renderProjectiles(sf::RenderTarget& window)
{
    for (const auto& p : projectiles)
    {
        float size = p.getRad(p.power, p.age);
        sf::CircleShape shape(size);
        shape.setOrigin(size, size);
        
        sf::Color col = sf::Color::Yellow;
        if (p.power > 3.0) col = sf::Color(255, 200, 255); // High power is whitish/purple
        
        // Trail Rendering
        if (p.power > 2.0 && !p.trail.empty())
        {
            // Cone Glow behind projectile
            sf::VertexArray cone(sf::TrianglesFan);
            cone.append(sf::Vertex(p.pos, sf::Color(col.r, col.g, col.b, 100))); // Tip
            
            sf::Vector2f dir = -p.vel / std::hypot(p.vel.x, p.vel.y); // Backwards
            sf::Vector2f perp(-dir.y, dir.x);
            float coneLen = size * 10.0f;
            float coneWidth = size * 4.0f;
            
            cone.append(sf::Vertex(p.pos + dir * coneLen + perp * coneWidth, sf::Color(col.r, col.g, col.b, 0)));
            cone.append(sf::Vertex(p.pos + dir * coneLen - perp * coneWidth, sf::Color(col.r, col.g, col.b, 0)));
            
            window.draw(cone, sf::BlendAdd);

            sf::VertexArray trailLine(sf::PrimitiveType::LineStrip);
            for (size_t i = 0; i < p.trail.size(); ++i)
            {
                float alphaRatio = 1.0f - (float)i / p.trail.size();
                sf::Uint8 alpha = static_cast<sf::Uint8>(150 * alphaRatio);
                trailLine.append(sf::Vertex(p.trail[i], sf::Color(col.r, col.g, col.b, alpha)));

                // Glow for trail (every 5th point)
                if (i % 5 == 0)
                {
                    render_shine(window, p.trail[i], col, size * 1.5 * alphaRatio);
                }
            }
            // Use additive blending for glow effect
            window.draw(trailLine, sf::BlendAdd);
        }

        if (p.life < 1000)
        {
             col.a = static_cast<sf::Uint8>(255.0f * (p.life / 1000.0f));
        }
        shape.setFillColor(col);
        shape.setPosition(p.pos);
        window.draw(shape);

        // Projectile Glow
        render_shine(window, p.pos, col, size * 3.0);
    }
}

void SpaceShip::checkProjectileCollisions(Space& space, double dt)
{
    for (auto it = projectiles.begin(); it != projectiles.end(); )
    {
        bool hit = false;
        
        sf::Vector2f start = it->pos;
        sf::Vector2f movement = it->vel * (float)dt;
        sf::Vector2f end = start + movement;

        // Iterating over planets to check collision
        for (const auto& planet : space.planets)
        {
            if (planet.isMarkedForRemoval() || planet.disintegrationGraceTimeIsActive(space.curr_time)) continue;

            sf::Vector2f planetPos(planet.getx(), planet.gety());
            sf::Vector2f intersection;
            
            // Check broadphase (dist < radius + movement len)
            float dx = planet.getx() - start.x;
            float dy = planet.gety() - start.y;
            float distSq = dx*dx + dy*dy;
            float p_radius = it->getRad(it->power, it->age);
            float maxReach = planet.getRadius() + p_radius + std::hypot(movement.x, movement.y);
            
            if (distSq > maxReach * maxReach) continue;

            if (PhysicsUtils::segmentIntersectsCircle(start, end, planetPos, planet.getRadius() + p_radius, intersection))
            {
                // Hit! Scale explosion by power
                space.addExplosion(intersection, 12 * it->power, {0,0}, 15 * it->power);
                
                // Add shrapnel particles
                int num_shrapnel = static_cast<int>(20 * it->power);
                for (int i = 0; i < num_shrapnel; ++i)
                {
                    sf::Vector2f shrapnel_vel = space.random_vector(0.5 * it->power);
                    // Add planet's velocity to shrapnel
                    shrapnel_vel += planet.getVelocity();
                    
                    space.addParticle(intersection, shrapnel_vel, 
                                   space.uniform_random(1.0, 2.5), 
                                   space.uniform_random(1500.0, 3000.0), 
                                   planet.getTemp() + 1000);
                }

                // Damage based on power
                if (planet.getMass() < PROJECTILE_DAMAGE_MASS_LIMIT * pow((it->power),2.0))
                {
                    // Explode object
                    space.destroyByWeapon(planet);
                    // Visual pop
                    space.addExplosion(intersection, planet.getRadius() * 3 * it->power, planet.getVelocity(), 25);
                    
                    // Reduce power slightly but continue
                    it->power *= 0.8;
                }
                else
                {
                    hit = true;
                    break;
                }
            }
        }
        
        if (hit)
            it = projectiles.erase(it);
        else
            ++it;
    }
}

void SpaceShip::toggleTug(Space& space)
{
    if (tug_active)
    {
        tug_active = false;
        tug_target_id = -1;
        return;
    }

    // Find target
    int best_id = -1;
    double best_dist = TUG_RANGE;

    for (const auto& planet : space.planets)
    {
        double dx = planet.getx() - pos.x;
        double dy = planet.gety() - pos.y;
        double dist = std::hypot(dx, dy);

        if (dist < best_dist)
        {
            best_dist = dist;
            best_id = planet.getId();
        }
    }

    if (best_id != -1)
    {
        tug_active = true;
        tug_target_id = best_id;
        tug_rest_length = best_dist;
    }
}

void SpaceShip::updateTug(Space& space, double dt)
{
    // Decay activity score
    tug_activity_score -= 0.01f * dt;
    if (tug_activity_score < 0.0f) tug_activity_score = 0.0f;

    if (!tug_active) return;
    
    Planet* target = space.findPlanetPtr(tug_target_id);
    if (!target)
    {
        tug_active = false;
        return;
    }

    double dx = target->getx() - pos.x;
    double dy = target->gety() - pos.y;
    double dist = std::hypot(dx, dy);

    if (dist > TUG_RANGE * 1.5) // Break if too far
    {
        tug_active = false;
        return;
    }

    // Apply force
    double angle = atan2(dy, dx);
    double dir_x = cos(angle);
    double dir_y = sin(angle);

    // Mass-dependent scaling to prevent jitter on light objects
    // For small masses, we reduce stiffness so they don't oscillate violently.
    double mass_scaling = std::min(1.0, target->getMass() / 200.0);
    if (mass_scaling < 0.01) mass_scaling = 0.01;

    // Spring-Damper Physics
    double k = 0.05 * mass_scaling; // Strong spring, scaled
    double c = 0.8 * mass_scaling;  // Heavy damping, scaled

    // Relative velocity (Planet - Ship) along the string
    double rel_vel_x = target->getVelocity().x - speed.x;
    double rel_vel_y = target->getVelocity().y - speed.y;
    double closing_speed = rel_vel_x * dir_x + rel_vel_y * dir_y;

    // Force: Spring + Damping
    double total_force = k * (dist - tug_rest_length) + c * closing_speed;

    // Update activity score based on force
    // Normalizing factor: what constitutes "max force"? 
    // total_force can be e.g. 0.05 * 100 = 5.
    float force_impact = abs((float)total_force) * 0.5f; 
    tug_activity_score += force_impact * dt;
    if (tug_activity_score > 1.0f) tug_activity_score = 1.0f;

    // Safety clamp for small masses to prevent instability/explosion
    // If the force moves the object too far in one frame, the next frame's distance is huge -> infinite force -> crash.
    if (dt > 0.1)
    {
        double max_move = 5.0; // Max pixels acceleration-induced movement per frame
        double max_acc = max_move / (dt * dt);
        double max_safe_force = max_acc * target->getMass();

        if (abs(total_force) > max_safe_force)
        {
            // Preserve direction, clamp magnitude
            total_force = (total_force > 0 ? 1.0 : -1.0) * max_safe_force;
        }
    }
    
    // Pull planet towards ship (or push if compressed)
    sf::Vector2f p_vel = target->getVelocity();
    p_vel.x -= dir_x * total_force * dt / target->getMass();
    p_vel.y -= dir_y * total_force * dt / target->getMass();

    // Drift Correction:
    // The spring acts strongly on the planet to balance gravity on the ship (which is weak).
    // This pushes the planet away. We apply "extra gravity" to the planet to counter this drift.
    double reaction_scale = 0.05;
    double grav_force = G * target->getMass() * mass / std::max(dist*dist, 1.0);
    double extra_grav = grav_force * (1.0 / reaction_scale - 1.0);

    p_vel.x -= dir_x * extra_grav * dt / target->getMass();
    p_vel.y -= dir_y * extra_grav * dt / target->getMass();

    target->setVelocity(p_vel);
    
    // Pull ship towards planet (Reaction force, scaled down for playability)
    speed.x += dir_x * total_force * reaction_scale * dt / mass;
    speed.y += dir_y * total_force * reaction_scale * dt / mass;
}

void SpaceShip::renderTug(sf::RenderTarget& window, Space& space)
{
    if (grapple.flying)
    {
        sf::VertexArray line(sf::Lines, 2);
        line[0].position = pos;
        line[0].color = sf::Color(0, 255, 0, 150);
        line[1].position = grapple.pos;
        line[1].color = sf::Color(0, 255, 0, 150);
        window.draw(line);

        sf::CircleShape hook(2.0f);
        hook.setOrigin(2.0f, 2.0f);
        hook.setPosition(grapple.pos);
        hook.setFillColor(sf::Color::Green);
        window.draw(hook);
    }

    if (!tug_active) return;
     Planet* target = space.findPlanetPtr(tug_target_id);
    if (!target) return;

    // Visual intensity based on score
    sf::Uint8 alpha = static_cast<sf::Uint8>(std::min(255.f,50 + 205 * sqrt(tug_activity_score)));
    float thickness = 1.0f + 2.0f * tug_activity_score;

    // Draw main line
    sf::VertexArray line(sf::Lines, 2);
    line[0].position = pos;
    line[0].color = sf::Color(100, 255, 100, alpha);
    line[1].position = target->getPosition();
    line[1].color = sf::Color(100, 255, 100, alpha);
    window.draw(line);

    // Draw Glow (thick line) if active
    if (tug_activity_score > 0.1f)
    {
        sf::RectangleShape glowLine;
        sf::Vector2f diff = target->getPosition() - pos;
        float len = std::hypot(diff.x, diff.y);
        glowLine.setSize({len, thickness});
        glowLine.setOrigin(0, thickness / 2.0f);
        glowLine.setPosition(pos);
        glowLine.setRotation(atan2(diff.y, diff.x) * 180.0f / PI);
        glowLine.setFillColor(sf::Color(50, 255, 50, static_cast<sf::Uint8>(100 * tug_activity_score)));
        window.draw(glowLine, sf::BlendAdd);
    }
}

void SpaceShip::checkShield(Space& space, double dt)
{
    if (shield_active_timer > 0)
        shield_active_timer -= dt;

    if (!exist) return;

    // If the body we were landed on disappeared or is being removed, release the
    // landing lock so the player can fly again instead of being stuck in place.
    if (landed)
    {
        const Planet* landedPlanet = space.findPlanetPtr(landedPlanetId);
        if (!landedPlanet || !isLandableBody(*landedPlanet))
            clearLanding();
    }

    for (auto& planet : space.planets)
    {
        if (planet.isMarkedForRemoval()) continue;
        if (landed && planet.getId() == landedPlanetId) continue; // Parked on it; not a shield impact
        if (planet.getMass() >= TERRESTRIALLIMIT) continue; // Too big

        double dx = planet.getx() - pos.x;
        double dy = planet.gety() - pos.y;
        double distSq = dx*dx + dy*dy;
        double minDist = shield_radius + planet.getRadius();

        if (distSq < minDist * minDist)
        {
            // A slow approach to a solid world is a landing, not a shield impact:
            // let the ship reach the surface and land in pullofGravity().
            if (isLandableBody(planet))
            {
                const double relSpeed = std::hypot(
                    static_cast<double>(speed.x) - static_cast<double>(planet.getxv()),
                    static_cast<double>(speed.y) - static_cast<double>(planet.getyv()));
                if (relSpeed <= maxCollisionSpeed)
                    continue;
            }

            if (shield_energy >= SHIELD_DRAIN_EXPLOSION)
            {
                // Destroy!
                space.addExplosion(sf::Vector2f(planet.getx(), planet.gety()), planet.getImpactRadius()*2, planet.getVelocity(), 20);
                space.removePlanet(planet.getId());
                shield_active_timer = 250.0f; // Glow for 250ms
                shield_energy -= SHIELD_DRAIN_EXPLOSION;
                shield_recovery_pause_timer = SHIELD_RECOVERY_PAUSE;
            }
            else
            {
                // Shield failed!
                destroy();
                space.addExplosion(pos, 20, speed, 30);
                return;
            }
        }
    }
}

void SpaceShip::missileHit(Space& space)
{
    if (!exist) return;

    if (shield_energy >= SHIELD_DRAIN_MISSILE)
    {
        shield_energy -= SHIELD_DRAIN_MISSILE;
        shield_active_timer = 400.0f;
        shield_recovery_pause_timer = SHIELD_RECOVERY_PAUSE;
    }
    else
    {
        // Boom!
        destroy();
        space.addExplosion(pos, 25, speed, 40);
    }
}

void SpaceShip::handleInput(Space& space, double dt)
{
    if (!exist) return;

    bool space_pressed = input::isKeyDown(sf::Keyboard::Space) && !space.is_mouse_on_gui;

    if (landed)
    {
        // No firing/charging while parked on a surface; release any held charge.
        is_charging = false;
        charge_level = 0.0;
        space_key_prev = space_pressed;
        return;
    }

    if (current_tool == Tool::ENERGY_CANNON)
    {
        if (space_pressed)
        {
            startCharge();
            updateCharge(dt);
        }
        else
        {
            shoot(space); // Fires only if was charging
        }
    }
    else if (current_tool == Tool::GRAPPLE)
    {
        // Toggle/Shoot on press (rising edge)
        if (space_pressed && !space_key_prev)
        {
            if (tug_active || grapple.flying)
            {
                tug_active = false;
                tug_target_id = -1;
                grapple.flying = false;
            }
            else
            {
                shootGrapple();
            }
        }
    }
    else if (current_tool == Tool::TRAJECTORY)
    {
        if (space_pressed && !space_key_prev)
        {
            trajectory_active = !trajectory_active;
        }
    }

    space_key_prev = space_pressed;
}

void SpaceShip::switchTool(Space& space)
{
    if (current_tool == Tool::ENERGY_CANNON) 
    {
        if (is_charging) shoot(space);
        current_tool = Tool::GRAPPLE;
    }
    else if (current_tool == Tool::GRAPPLE)
    {
        current_tool = Tool::TRAJECTORY;
    }
    else
    {
        current_tool = Tool::ENERGY_CANNON;
    }
}

std::string SpaceShip::getToolName() const
{
    if (current_tool == Tool::ENERGY_CANNON) return "Energy cannon";
    else if (current_tool == Tool::GRAPPLE) return "Grapple Hook";
    else return "Trajectory Prediction";
}

void SpaceShip::updateTrajectory(Space& space)
{
    if (!trajectory_active || !exist) return;

    // Use a temporary planet to represent the ship for trajectory prediction
    Planet ship_proxy(mass);
    ship_proxy.setPosition(pos);
    ship_proxy.setVelocity(speed);

    // Ship's trajectory length is half of the new object's (200 / 2 = 100)
    last_prediction = predict_trajectory(space.planets, ship_proxy, 100,
        space.config.predictor_max_bodies, space.config.predictor_mass_ratio, space.config.predictor_corridor_factor,
        50.0f, space.config.gravity_enabled);

    // Make it blue
    for (auto& v : last_prediction.path)
    {
        sf::Uint8 alpha = v.color.a;
        v.color = sf::Color(100, 150, 255, alpha);
    }
}

void SpaceShip::renderTrajectory(sf::RenderTarget& window, float zoom)
{
    if (!trajectory_active || !exist || last_prediction.path.empty()) return;

    window.draw(&last_prediction.path[0], last_prediction.path.size(), sf::PrimitiveType::LineStrip);

    // Mark simulated bodies with corner brackets
    for (const auto& m : last_prediction.simulatedMarkers)
    {
        const float half = std::max(m.size * 1.35f, 10.0f * zoom);
        const float len = half * 0.45f;
        const sf::Color mc(100, 150, 255);
        sf::Vertex brackets[] = {
            sf::Vertex(m.position + sf::Vector2f(-half, -half), mc), sf::Vertex(m.position + sf::Vector2f(-half + len, -half), mc),
            sf::Vertex(m.position + sf::Vector2f(-half, -half), mc), sf::Vertex(m.position + sf::Vector2f(-half, -half + len), mc),
            sf::Vertex(m.position + sf::Vector2f(half, -half), mc), sf::Vertex(m.position + sf::Vector2f(half - len, -half), mc),
            sf::Vertex(m.position + sf::Vector2f(half, -half), mc), sf::Vertex(m.position + sf::Vector2f(half, -half + len), mc),
            sf::Vertex(m.position + sf::Vector2f(-half, half), mc), sf::Vertex(m.position + sf::Vector2f(-half + len, half), mc),
            sf::Vertex(m.position + sf::Vector2f(-half, half), mc), sf::Vertex(m.position + sf::Vector2f(-half, half - len), mc),
            sf::Vertex(m.position + sf::Vector2f(half, half), mc), sf::Vertex(m.position + sf::Vector2f(half - len, half), mc),
            sf::Vertex(m.position + sf::Vector2f(half, half), mc), sf::Vertex(m.position + sf::Vector2f(half, half - len), mc)
        };
        window.draw(brackets, 16, sf::PrimitiveType::Lines);
    }

    // Render collision markers in blue-ish
    for (const auto& marker : last_prediction.collisionMarkers)
    {
        float size = marker.size * zoom;
        sf::Color col(100, 150, 255);
        sf::Vertex xLines[] = {
            sf::Vertex(marker.position + sf::Vector2f(-size, -size), col),
            sf::Vertex(marker.position + sf::Vector2f(size, size), col),
            sf::Vertex(marker.position + sf::Vector2f(-size, size), col),
            sf::Vertex(marker.position + sf::Vector2f(size, -size), col)
        };
        window.draw(xLines, 4, sf::PrimitiveType::Lines);
    }
}

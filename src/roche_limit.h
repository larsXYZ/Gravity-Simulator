#pragma once

#include <algorithm>
#include <cmath>

// Tidal forces: how close a body can come to a heavier one before it is stretched,
// loses its outer layers, and breaks up. The only place that knows the rule; used by
// the simulation, the trajectory predictor, the rings drawn by the tools and the
// system generator.
//
//     limit = k x victim radius x cbrt(heavy mass / victim mass)
//
// A fluid body has k = 2.44 in reality. The larger values show more of it.
namespace RocheLimit {
    inline constexpr double STRETCH_K = 6.0;   // starts to turn egg-shaped
    inline constexpr double SHEDDING_K = 4.5;  // starts to lose its outer layers
    inline constexpr double BREAKUP_K = 3.5;   // bursts

    // Magnetars tear with their magnetic field, not with tides: a multiple of the
    // sum of the radii, without a shedding zone.
    inline constexpr double MAGNETAR_DIST_MULTIPLIER = 10.0;
    inline constexpr double MAGNETAR_STRETCH_MULTIPLIER = 13.0;

    // Two bodies of similar mass merge instead of tearing each other apart.
    // Compact remnants tear bodies of any mass.
    inline constexpr double SIZE_DIFFERENCE = 0.3;
    // Lighter bodies hold together: they neither shed nor break up.
    inline constexpr double MINIMUM_BREAKUP_SIZE = 4.0;
    // Pieces of a torn body are lighter than MINIMUM_BREAKUP_SIZE, so they do not break up again.
    inline constexpr int MINIMUM_PIECES = 4;

    // Part of the mass lost per time unit at the inner edge of the shedding zone.
    inline constexpr double SHEDDING_RATE = 1.0 / 1000.0;
    // Air goes first: a world with solid ground that sheds a small part of its mass loses this many
    // times that part of its air. Half of it is gone after 0.35% of the mass, 99% after 2.3%.
    inline constexpr double AIR_SHEDDING = 200.0;
    // Extra length at the breakup limit.
    inline constexpr double MAX_STRETCH = 0.4;

    // The shape follows the tide within about this time, also back to round. Longer, and
    // bodies break up before they are visibly stretched.
    inline constexpr double STRETCH_TIME = 100.0;
    // A body that sheds until it is of a denser type (gas giant to terrestrial world) keeps
    // its looseness, and with it its limits, as long as it sheds. Afterwards it shrinks to
    // the normal size of its new type within about this time.
    inline constexpr double SETTLING_TIME = 150.0;
    // The gas-rich pieces of a torn body start as dense as rock and become clouds within about this time.
    inline constexpr double PUFFING_TIME = 10000.0;

    // Tides heat a body towards this temperature at the breakup limit, and less when it
    // is stretched less. The body follows within about TIDAL_HEATING_TIME.
    inline constexpr double TIDAL_TEMP = 5000.0;
    inline constexpr double TIDAL_HEATING_TIME = 40.0;
    inline constexpr double MAX_STAR_HEATING = 1.2;      // times the normal temperature of a star

    // Radius over cube root of mass: the part of the limit that belongs to the victim.
    // Kept apart so that the main loop needs no cube root for each pair.
    inline double looseness(double radius, double mass) {
        return radius / std::cbrt(mass);
    }

    inline bool canDisrupt(double victimMass, double heavyMass, bool heavyIsCompact) {
        return heavyIsCompact || victimMass < SIZE_DIFFERENCE * heavyMass;
    }

    inline bool hasMinimumBreakupSize(double mass) {
        return mass >= MINIMUM_BREAKUP_SIZE;
    }

    // Distances between the centres of a victim and a heavy body.
    struct Zones {
        double stretching;
        double shedding;
        double breakup;

        // 0 at the outer edge of the shedding zone, 1 at the breakup limit.
        double sheddingDepth(double distance) const {
            if (distance >= shedding) return 0.0;
            return distance <= breakup ? 1.0 : (shedding - distance) / (shedding - breakup);
        }

        // Extra length of the victim along the line to the heavy body, 0 to MAX_STRETCH.
        double stretch(double distance) const {
            const double t = std::clamp((stretching - distance) / (stretching - breakup), 0.0, 1.0);
            return MAX_STRETCH * t * t;
        }
    };

    inline Zones zones(double victimLooseness, double heavyMassCbrt, double radiusSum, bool heavyIsMagnetar) {
        if (heavyIsMagnetar) {
            const double limit = MAGNETAR_DIST_MULTIPLIER * radiusSum;
            return { MAGNETAR_STRETCH_MULTIPLIER * radiusSum, limit, limit };
        }
        const double scale = victimLooseness * heavyMassCbrt;
        return { STRETCH_K * scale, SHEDDING_K * scale, BREAKUP_K * scale };
    }

    // The same for two bodies (anything with the getters of CelestialBody).
    // All zero when the heavy body cannot tear this victim.
    template <typename Body>
    Zones zonesFor(const Body& victim, const Body& heavy) {
        if (victim.isCompactRemnant() || !hasMinimumBreakupSize(victim.getMass()) ||
            !canDisrupt(victim.getMass(), heavy.getMass(), heavy.isCompactRemnant()))
            return { 0.0, 0.0, 0.0 };
        return zones(looseness(victim.getRadius(), victim.getMass()), std::cbrt(heavy.getMass()),
            victim.getRadius() + heavy.getRadius(), heavy.isMagnetar());
    }

    // Mass lost during dt. Exponential, so that the size of the timestep does not matter.
    inline double shedMass(double mass, double depth, double dt) {
        if (depth <= 0.0 || mass <= MINIMUM_BREAKUP_SIZE) return 0.0;
        return std::min(mass * (1.0 - std::exp(-SHEDDING_RATE * depth * dt)), mass - MINIMUM_BREAKUP_SIZE);
    }

    // Part of the air that is left after losing this part of the mass. A power, so that the size of the timestep does not matter.
    inline double keptAir(double lostPart) {
        return std::pow(1.0 - lostPart, AIR_SHEDDING);
    }

    // Temperature after dt of being heated towards target. Never cools, and exponential
    // like shedMass, so that the size of the timestep does not matter.
    inline double heatedTemp(double temp, double target, double dt) {
        return temp >= target ? temp : target + (temp - target) * std::exp(-dt / TIDAL_HEATING_TIME);
    }

    // Value after dt of moving towards target within about time, whatever the size of the timestep.
    template <typename T>
    T eased(T value, T target, double dt, double time) {
        return target + (value - target) * std::exp(-dt / time);
    }

    // Pieces of a torn body, each lighter than MINIMUM_BREAKUP_SIZE.
    inline int pieceCount(double mass) {
        return std::max(static_cast<int>(mass / MINIMUM_BREAKUP_SIZE) + 1, MINIMUM_PIECES);
    }

    // Distance from the victim to the point between the bodies where its own pull ends (L1).
    // Approximation for a light victim.
    inline double l1Distance(double distance, double victimMass, double heavyMass) {
        return distance * std::min(std::cbrt(victimMass / (3.0 * heavyMass)), 0.5);
    }
}

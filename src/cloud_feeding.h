#pragma once

#include <algorithm>
#include <cmath>
#include "CONSTANTS.h"

// A gas cloud becomes part of the body that pulls hardest on it, bit by bit, when that is close. The only place
// that knows how close and how fast. Distances are between the centres, in radii of the receiving body.
namespace CloudFeeding {
    inline constexpr double REACH = 30.0;
    // Until the largest cloud is gone, in time units: at the surface and at the end of the reach.
    inline constexpr double TIME_NEAR = 600.0;
    inline constexpr double TIME_FAR = 18000.0;

    inline double timeAt(double radii) {
        const double t = std::clamp((radii - 1.0) / (REACH - 1.0), 0.0, 1.0);
        return TIME_NEAR + t * (TIME_FAR - TIME_NEAR);
    }

    // Mass left after dt. The radius shrinks at an even pace, so that a cloud really ends, a small one sooner,
    // and the size of the timestep does not matter.
    inline double massLeft(double mass, double radii, double dt) {
        if (!(radii <= REACH)) return mass;
        const double left = std::cbrt(mass) - std::cbrt(ASTEROID_LIMIT) * dt / timeAt(radii);
        return left > 0.0 ? left * left * left : 0.0;
    }
}

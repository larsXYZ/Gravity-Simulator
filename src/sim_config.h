#pragma once

#include <algorithm>
#include <cmath>
#include "CONSTANTS.h"

// Visualization density / sampling fineness (slider 0..100).
// 50 reproduces the original ~24 px sampling grid; every 25 slider units
// halves (denser) or doubles (coarser) the grid cell size.
constexpr int VIZ_DENSITY_MIN = 0;
constexpr int VIZ_DENSITY_MAX = 100;
constexpr int VIZ_DENSITY_DEFAULT = 50;

// Maximum number of dust particles (slider 0..20000). Default matches the
// historical hard cap (MAX_N_DUST_PARTICLES).
constexpr int MAX_PARTICLES_MIN = 0;
constexpr int MAX_PARTICLES_MAX = 20000;
constexpr int MAX_PARTICLES_DEFAULT = static_cast<int>(MAX_N_DUST_PARTICLES);

// Fastest fuel burn (slider 0..10x).
constexpr double FUEL_BURN_MAX = 10.0;

// How fast life develops (slider 0..10x).
constexpr double LIFE_RATE_MAX = 10.0;

// Radius of the boundary that Auto Bound places around the centre of mass.
constexpr int AUTOBOUND_SIZE_MIN = 1000;
constexpr int AUTOBOUND_SIZE_MAX = 50000;
constexpr int AUTOBOUND_SIZE_STEP = 1000;

// The nearest size the slider has.
inline int autoboundSize(double value)
{
    const double steps = std::round(value / AUTOBOUND_SIZE_STEP);
    return static_cast<int>(std::clamp(steps * AUTOBOUND_SIZE_STEP,
        static_cast<double>(AUTOBOUND_SIZE_MIN), static_cast<double>(AUTOBOUND_SIZE_MAX)));
}

struct SimConfig
{
    bool paused{ false };
    bool gravity_enabled{ true };
    bool heat_enabled{ true };
    bool show_gui{ true };
    bool system_insight{ false }; // "System Insight" body table window (F9)
    bool bloom_enabled{ true };
    bool autobound{ false };
    int autobound_size{ static_cast<int>(START_RADIUS) };
    // Visualization layer toggles (see visualization.h). Defaults preserve the
    // previous startup look: life and Roche rings on, field overlays off.
    bool layer_gravity{ false };
    bool layer_temperature{ false };
    bool layer_gravity_vectors{ false };
    bool layer_life{ true };
    bool layer_trails{ false };
    bool layer_habitability{ false };
    bool layer_orbit{ false };
    bool layer_roche{ true };
    bool layer_lagrange{ false };
    // Shared sampling fineness for spatial visualization layers (see
    // vizGridSize() in visualization.h). 0 = coarse, 100 = finest.
    int viz_density{ VIZ_DENSITY_DEFAULT };
    float timestep_slider_value{ TIMESTEP_VALUE_START };
    double fuel_burn_rate{ 1.0 };
    double life_rate{ 1.0 }; // how fast life starts, spreads and develops, with its civilizations
    int temperature_unit{ 0 }; // 0 = K, 1 = °C, 2 = °F
    uint32_t rng_seed{ 0 };
    int predictor_max_bodies{ 30 };
    double predictor_mass_ratio{ 0.05 };
    double predictor_corridor_factor{ 3.0 };
    int max_particles{ MAX_PARTICLES_DEFAULT };
    // Options menu "Show console output": opens/hides a console window in
    // Release builds (Debug inherits the terminal console, left untouched).
    bool show_console{ false };
};

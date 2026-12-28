#pragma once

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

struct SimConfig
{
    bool paused{ false };
    bool gravity_enabled{ true };
    bool heat_enabled{ true };
    bool show_gui{ true };
    bool system_insight{ false }; // "System Insight" body table window (F9)
    bool bloom_enabled{ true };
    bool autobound{ false };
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

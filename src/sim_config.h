#pragma once

#include "CONSTANTS.h"

// Visualization density / sampling fineness (slider 0..100).
// 50 reproduces the original ~24 px sampling grid; every 25 slider units
// halves (denser) or doubles (coarser) the grid cell size.
constexpr int VIZ_DENSITY_MIN = 0;
constexpr int VIZ_DENSITY_MAX = 100;
constexpr int VIZ_DENSITY_DEFAULT = 50;

struct SimConfig
{
    bool paused{ false };
    bool gravity_enabled{ true };
    bool heat_enabled{ true };
    bool show_gui{ true };
    bool system_insight{ false }; // "System Insight" body table window (F9)
    bool bloom_enabled{ false };
    bool autobound{ false };
    // Visualization layer toggles (see visualization.h). Defaults preserve the
    // previous startup look: life rings on, field overlays off.
    bool layer_gravity{ false };
    bool layer_temperature{ false };
    bool layer_gravity_vectors{ false };
    bool layer_life{ true };
    bool layer_trails{ false };
    bool layer_habitability{ false };
    // Shared sampling fineness for spatial visualization layers (see
    // vizGridSize() in visualization.h). 0 = coarse, 100 = finest.
    int viz_density{ VIZ_DENSITY_DEFAULT };
    float timestep_slider_value{ TIMESTEP_VALUE_START };
    double fuel_burn_rate{ 1.0 };
    uint32_t rng_seed{ 0 };
    int predictor_max_bodies{ 30 };
    double predictor_mass_ratio{ 0.05 };
    double predictor_corridor_factor{ 3.0 };
};

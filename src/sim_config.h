#pragma once

#include "CONSTANTS.h"

struct SimConfig
{
    bool paused{ false };
    bool gravity_enabled{ true };
    bool heat_enabled{ true };
    bool show_gui{ true };
    bool bloom_enabled{ false };
    bool autobound{ false };
    // Visualization layer toggles (see visualization.h). Defaults preserve the
    // previous startup look: life rings on, field overlays off.
    bool layer_gravity{ false };
    bool layer_temperature{ false };
    bool layer_gravity_vectors{ false };
    bool layer_life{ true };
    float timestep_slider_value{ TIMESTEP_VALUE_START };
    double fuel_burn_rate{ 1.0 };
    uint32_t rng_seed{ 0 };
    int predictor_max_bodies{ 30 };
    double predictor_mass_ratio{ 0.05 };
    double predictor_corridor_factor{ 3.0 };
};

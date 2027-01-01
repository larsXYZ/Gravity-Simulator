#pragma once

//STATES
enum BodyType {
	ROCKY, TERRESTRIAL, GASGIANT,
	BROWNDWARF,
	STAR,                               // single main sequence type (was SMALLSTAR/STAR/BIGSTAR)
	WHITEDWARF, NEUTRONSTAR,            // compact remnants
	BLACKHOLE
};

enum StellarSubType { SUBTYPE_NONE, PULSAR, MAGNETAR };

// Type alias for backward compatibility during transition
using pType = BodyType;
enum lType { NONE, SINGLECELL, MULTICELL_SIMPLE, MULTICELL_COMPLEX, INTELLIGENT_TRIBAL, INTELLIGENT_GLOBAL, INTELLIGENT_INTERPLANETARY, COLONY };

//MATH
double const G = 0.00667;
double const SBconst = 0.00007;
double const tempConstTwo = 0.018;
const double PI = 3.14159265359;
const double SPEED_OF_LIGHT = 299792458.;

//SIMULATION
const int FRAMERATE = 60;
const int FRAMERATE_CHECK_DELTAFRAME = 10;

//DESTRUCTION
const double COLLISION_DEPTH = 1.0; // how deep bodies are inside each other when they collide
const float CREATEDUSTSPEEDMULT = 0.003f;

//OBJECT-TYPE LIMITS
const double ASTEROID_LIMIT = 5;        // lumpy asteroid ends, round rocky world begins; both have the type ROCKY
const double ROCKYLIMIT = 20;
const double TERRESTRIALLIMIT = 120;
const double BROWNDWARFLIMIT = 400;     // gas giant ends, brown dwarf begins
const double GASGIANTLIMIT = 600;       // brown dwarf ends, star begins; without gas to burn it is crushed to a white dwarf
const double STARLIMIT = 4000;          // the heaviest star the tools make; from here on stars do not get hotter

// Evolution limits
const double WHITEDWARF_PROGENITOR_LIMIT = 2500; // star mass below this → white dwarf remnant (60% of it: at most CHANDRASEKHAR_LIMIT)
const double CHANDRASEKHAR_LIMIT = 1500;         // white dwarf + mass → Type Ia supernova
const double TOV_LIMIT = 3300;                   // neutron star + mass → black hole

// Object Editor: what is heavier would leave so many pieces when it explodes that the game stands still
const double TYPED_MASS_MAX = 10000;

//STAR EQUILIBRIUM TEMPERATURES (K) — used to back-compute fusion energy
const double TEMP_STAR_LOW = 2800.0;     // red dwarf at GASGIANTLIMIT
const double TEMP_STAR_HIGH = 28000.0;   // blue supergiant at STARLIMIT

//NEUTRON STAR SUBTYPES
const double PULSAR_ROTATION_SPEED = 0.02;
const double PULSAR_BEAM_LENGTH_MULT = 20.0;
const double PULSAR_BEAM_WIDTH = 0.08;            // half-angle in radians
const double MAGNETAR_PULSE_SPEED = 0.03;
const double MAGNETAR_GLOW_SIZE_MULT = 1.5;

//INITIAL REMNANT TEMPERATURES
const double INITIAL_TEMP_WHITEDWARF = 25000.0;
const double INITIAL_TEMP_NEUTRONSTAR = 500000.0;

//COMPACT REMNANT COOLING SLOWDOWN
// Radiative cooling is divided by this factor for WHITEDWARF and NEUTRONSTAR
// (pulsar/magnetar subtypes share NEUTRONSTAR), modelling their large thermal
// reservoir. There is no minimum-temperature floor: T(t) = T0 * exp(-t / tau)
// with tau = slowdown * m / (SBconst * r^2) — about 18.1 h for WD600 and 22.3 h
// for NS600 at timestep 10 (60 fps = 600 sim units/s). Stars, brown dwarfs
// and worlds keep their original cooling rate.
const double REMNANT_COOLING_SLOWDOWN = 400.0;

//EVOLVED TYPE HEAT MULTIPLIERS
const double HEAT_BROWNDWARF_MULT = 0.15;
//EVOLVED TYPE DENSITIES
const double DENSITY_BROWNDWARF = 0.25;
const double DENSITY_STAR_GIANT = 0.05;
const double DENSITY_STAR_SUPERGIANT = 0.03;
const double DENSITY_WHITEDWARF = 0.9;
const double DENSITY_NEUTRONSTAR = 1.0;

//FUEL CONSTANTS
const double INITIAL_FUEL_PER_MASS = 100.0;
const double BROWNDWARF_FUEL_FRACTION = 0.04; // deuterium is ~4% of hydrogen fuel budget
const double BASE_FUEL_BURN_RATE = 0.00025;  // GUI multiplier 1x = this rate

//STELLAR GIANT PHASE
const double GIANT_PHASE_BEGIN = 0.35;      // fuel fraction where expansion begins
const double GIANT_PHASE_END = 0.10;        // fuel fraction where expansion reaches maximum
const double GIANT_PHASE_FUSION_BOOST = 15.0; // max fusion multiplier increase at full expansion

//NEW OBJECT MASS SLIDER
const double MASS_SLIDER_MIN_VALUE = 1;
const double MASS_SLIDER_MAX_VALUE = 4000;

//PLANETTHINGS
const int maxAtmoLayer = 15;
const int minAtmoLayer = 10;
const int brightnessVariance = 8;           //THE VARIANCE OF ATMOSPHERE BRIGHTNESS IN GASGIANTS

// SHIP
const double SHIP_GAS_EJECT_SPEED = 0.06;
const double PROJECTILE_SPEED = 1.5;
const int PROJECTILE_LIFESPAN = 5000;
const int PROJECTILE_COOLDOWN = 40;
const double PROJECTILE_DAMAGE_MASS_LIMIT = 100;
const double PROJECTILE_MAX_CHARGE = 200;
const double PROJECTILE_CHARGE_SPEED = 0.04;
const double TUG_RANGE = 400.0;
const double TUG_STRENGTH = 0.0005;
const double TUG_MASS_LIMIT = 200;
const double TUG_PREFERRED_DISTANCE = 80.0;

//DUST
const double DUST_LIFESPAN_MIN = 40000.0;
const double DUST_LIFESPAN_MAX = 80000.0;
const size_t MAX_N_DUST_PARTICLES = 10000;
// Streams of bodies torn by tides (Space::addStream)
const double STREAM_DUST = 1200.0;          // particles for losing the whole mass, times square root of radius
const double STREAM_DUST_SHARE = 0.7;       // of max_particles; the rest is kept for explosions
const double STREAM_FAR_SIDE = 0.25;        // part that leaves on the side away from the heavy body
const double STREAM_SPEED = 0.4;            // when leaving the body, in its circular speeds
const double STREAM_FREE_RADIUS = 2.5;      // in radii; about where the pull of a shedding body ends
const int DUST_MIN_PHYSICS_SIZE = 15;
// When max_particles is reached, new dust takes the place of old (Space::makeDustRoom)
const double DUST_YOUNG = 2000.0;           // younger dust is never taken
const double DUST_OLD = 10000.0;            // dust in sight is taken only from this age,
const double DUST_SEEN_SHARE = 0.1;         // and at most this part of all dust at a time
const double DUST_TINY = 0.0005;            // of the width of the view: too small to be missed

//COLLISIONS
const int COLLISION_HEAT_MULTIPLIER = 450000;
// What an impact on a world throws up (Space::addEjecta), only seen
const double EJECTA_DUST = 60000.0;         // particles for the energy of the impact
const double EJECTA_DUST_MAX = 2000.0;      // for one impact
const double EJECTA_FAN = 1.1;              // half the angle of the fan, in radians
const int EJECTA_FLASH_TIME = 24;           // updates
const double EJECTA_TEMP = 5000.0;          // of the hottest pieces

//UI
const int UI_SEPERATION_DISTANCE = 3; //SEPERATION OF UI ELEMENTS

//PHYSICS DELTA TIME
const float TIMESTEP_VALUE_START = 5.0;	// at the start, and the play button
const float MAX_TIMESTEP = 75.0;

//ADV IN ORBIT ADDER
const double ADV_ORBIT_ADDER_SELECTED_MARKER_RAD_MULT = 1.4;
const double ADV_ORBIT_ADDER_SELECTED_MARKER_THICKNESS = 2;
const double ADV_ORBIT_ADDER_CENTER_MARKER_RAD = 3;

//LIFE
const double colony_growth_rate = 0.00001;
const double interstellar_growth_rate = 0.0003;
// Colonization cadence (roughly 20% of the original rate: intervals 5x longer).
const int colony_expand_rate = 30000;
const int interstellar_expand_rate = 12500;
const double global_civ_colony_cooldown = 5000.0;
const double global_civ_colony_success_cooldown = 15000.0;
const int interstellar_min_size = 1000;
const double civilization_compact_constant = 500;
const double HABITABLE_WARMTH = 256;                  //WARMTH OF THE PLACE (K, WITHOUT AIR) WHERE A GENERATED SYSTEM HAS ITS HABITABLE WORLD: COLDER, AND IT GETS TOO COLD FOR PEOPLE WHEN LIFE TURNS ITS CO2 INTO OXYGEN
const double HABITABLE_WARMTH_DWARF = 240;            //THE SAME AROUND A BROWN DWARF, WHERE TIDES WARM IT AS WELL
const double BIOMASS_FULL = 95000;                    //BIOMASS OF A PLANET WHOSE LIFE ON LAND IS AS DEVELOPED AS IT CAN BE (3)
const double SEA_FLOOR_COVER_TIME = 110 * 600;        //HOW LONG FULL LIFE ON LAND TAKES TO GROW OVER BARE SEA FLOOR AS LARGE AS THE WHOLE DISC (110 s; 75 s FOR A SEA LIKE EARTH'S). ONLY A LOOK
// Civilizations live from the life on land, which is large multicellular from 2 (PlanetRules::LARGE)
const double TRIBAL_LAND = 2.0;                       //PEOPLE CAN APPEAR FROM HERE,
const double TRIBAL_WAIT = 18000;                     //AFTER THE LAND HAS BEEN LIKE THAT FOR SO LONG (30 s),
const double TRIBAL_MEAN = 18000;                     //AND THEN AFTER SO LONG ON AVERAGE
const double GLOBAL_FALL = 1.5;                       //BELOW THIS A GLOBAL CIVILIZATION FALLS BACK TO TRIBES
const double TRIBAL_FALL = 1.0;                       //AND BELOW THIS THEY DIE OUT
const double TECH_COLONY_SUPPORT_FLOOR = 2000.0;      //TECH CIVS/COLONIES CAN PERSIST ON WORLDS THAT CANNOT NATURALLY SUPPORT LIFE

//GOLDI LOCK ZONE
const double inner_goldi_temp = 323.15;
const double outer_goldi_temp = 223.15;
const int goldi_strength = 25;

//LIGHT
const int LIGHT_NUMBER_OF_VERTECES = 50;

//RNDM SYSTEM GENERATOR
const double MASS_MULTIPLIER = 130;

//BOUND
const int BOUND_MIN_RAD = 200;
const double BOUND_OUTSIDE_INDICATOR_SIZE = 20;
const double BOUND_THICKNESS = 20;
const double START_RADIUS = 8000;
const int BOUND_AUTO_UPDATE_RATE = 10;

//MISSILE
const double MISSILE_START_SPEED = 0.05;
const double MISSILE_MAX_SPEED = 0.4;
const double MISSILE_ACCELERATION = 0.0005;
const double MISSILE_TURN_SPEED = 0.002;
const int MISSILE_LIFESPAN = 3000;
const int MISSILE_LAUNCH_COOLDOWN = 300;
const double MISSILE_DETECTION_RANGE = 5000;

//SHIP SHIELD
const double SHIELD_MAX_ENERGY = 100;
const double SHIELD_DRAIN_EXPLOSION = 15.0;
const double SHIELD_DRAIN_MISSILE = 50.0;
const double SHIELD_RECOVERY_RATE = 0.05;
const int SHIELD_RECOVERY_PAUSE = 3000;

//TEMPERATURE LIMITS
const double MAX_TEMP = 1000000000000.0; // 1 Trillion Kelvin

//EXPLODE PLANET
const float EXPLODE_PLANET_SPEEDMULT_OTHER = 0.05f;

//STARSHINE FADE
const double STARSHINE_FADE_LIFETIME = 250.0;

//DISINTEGRATE PLANET
const double DISINTEGRATE_PLANET_SPEEDMULT = 0.125;
const double BREAKUP_MIN_TEMP = 3000.0;   // of the pieces, for a body that was not heated on the way in
const double BREAKUP_DUST = 60.0;         // particles times radius
const double BREAKUP_DENSER_MIDDLE = 0.6; // of the dust; 0 spreads it evenly from tip to tip
const double BREAKUP_SPEED = 1.0;         // of the pieces at the tips, away from the middle, in speeds of the streams there
// What is seen of clouds, seas, ice and air follows an impact within about this time (time units). Only a look
const double SCENERY_TIME = 150.0;
// On hot ground it follows faster: the time falls from SCENERY_HOT_FROM (surface, K) to this share of it at
// SCENERY_HOT and above, so that no seas or clouds are left on ground that glows
const double SCENERY_HOT_FROM = 550.0;
const double SCENERY_HOT = 850.0;
const double SCENERY_HOT_SHARE = 0.07;
// The light of a torn body fades within about this time, while its pieces begin to shine, and its disc sooner.
// Only seen.
const double TORN_BODY_FADE = 120.0;
const double TORN_DISC_FADE = 40.0;
// Stars and brown dwarfs are hotter inside. What tides lay open looks this much hotter: it lights
// up within about INNER_HEAT_RISE and fades within about INNER_HEAT_TIME. Only seen: the
// temperature of the pieces is not changed.
const double INNER_HEAT = 2500.0;
const double INNER_HEAT_RISE = 120.0;
const double INNER_HEAT_TIME = 2000.0;

// The light around a dust particle grows with the square root of its temperature up to here (K),
// then by at most GLOW_GROWTH_LEFT times the size of the particle
const double GLOW_LEVELS_OFF = 6000.0;
const double GLOW_GROWTH_LEFT = 2.5;
const double MIN_DT_DISINTEGRATE_GRACE_PERIOD = 2000.0;
const double MAX_DT_DISINTEGRATE_GRACE_PERIOD = 15000.0;
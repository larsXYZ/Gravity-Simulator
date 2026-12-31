#include "Life.h"
#include <algorithm>
#include <array>
#include <iterator>
#include <numeric>
#include "rng.h"
#include "composition.h"

namespace {
// The time over which the chance below is counted. Part of the rule, not the speed the game starts at.
constexpr float GLOBAL_CHANCE_TIME = 10.0f;
    constexpr double FULL_LEAN = 1.5;    // times or through normal gravity: from here on the lean is at its most
    constexpr double FAVOUR = 2.5;       // there a favoured word is this much likelier than one that leans the other way

    // How a word leans where gravity is strong and where it is weak: 1 likelier, -1 less likely
    struct Adjective { const char* word; int strong, weak; };
    constexpr Adjective ADJECTIVES[] = {
        { "Flat", 1, -1 }, { "Tall", -1, 1 }, { "Wide", 1, -1 }, { "Slimy", 0, 0 }, { "Scaly", 0, 0 }, { "Small", 1, 0 },
        { "Tiny", 1, 0 }, { "Big", -1, 1 }, { "Bioluminescent", 0, 0 }, { "Spiky", 0, 0 }, { "Armored", 1, -1 },
        { "Transparent", 0, 0 }, { "Hairy", 0, 0 }, { "Glowing", 0, 0 }, { "Soft", -1, 1 }, { "Metallic", 0, 0 },
        { "Rubbery", 0, 0 }, { "Feathered", -1, 1 }, { "Crystalline", 0, 0 }, { "Multi-limbed", 1, 0 }
    };

    // By the number `roll` from 0 to 1
    const char* adjective(double gravity, double roll)
    {
        const double x = std::clamp(std::log(gravity) / std::log(FULL_LEAN), -1.0, 1.0);
        std::array<double, std::size(ADJECTIVES)> weights;
        for (size_t i = 0; i < weights.size(); ++i)
            weights[i] = std::pow(FAVOUR, 0.5 * std::abs(x) * (x > 0 ? ADJECTIVES[i].strong : ADJECTIVES[i].weak));
        double left = roll * std::accumulate(weights.begin(), weights.end(), 0.0);
        size_t i = 0;
        while (i + 1 < weights.size() && left >= weights[i])
            left -= weights[i++];
        return ADJECTIVES[i].word;
    }
}

void Life::setGravity(double mass, double radius) noexcept {
    if (mass > 0 && radius > 0)
        gravity = surfaceGravity(mass, radius);
}

Life::Life() :
    biomass(0),
    naturalLevel(0),
    stage(NONE),
    expand(false),
    timer(0),
    settled(0),
    lifeColor(randomColor())
{
}

Life::Life(int i) :
    id(i),
    biomass(100),
    naturalLevel(0),
    stage(COLONY),
    expand(false),
    timer(0),
    settled(0),
    lifeColor(randomColor())
{
}

void Life::giveId(int i) {
    id = i;
}

void Life::giveCol(sf::Color c) {
    lifeColor = c;
}

// Older files also say where the people live: that part is left out.
void Life::giveDesc(std::string d) {
    for (const char* word : { " in ", " on ", " of ", " by ", " deep ", " near ", " under ", " within ", " inside ",
        " across ", " floating ", " drifting ", " attached " })
        d.resize(std::min((d + " ").find(word), d.size()));
    description = d;
}

void Life::giveCivName(std::string cn) {
    civName = cn;
}

void Life::setLifeLevel(lType level) {
    if (level < NONE) level = NONE;
    if (level > COLONY) level = COLONY;

    if (level < INTELLIGENT_TRIBAL) {
        if (hasCivilization()) endCivilization();
        naturalLevel = level;
        settled = 0;
        return;
    }
    stage = level;

    // Ensure some biomass for the stage
    const double minBiomass = level == INTELLIGENT_TRIBAL ? 2000 : level == INTELLIGENT_GLOBAL ? 5000
        : level == INTELLIGENT_INTERPLANETARY ? 10000 : 100; // Colony starts small
    if (biomass < minBiomass) biomass = minBiomass;

    if (description.empty()) genDesc();
    if (civName.empty()) genCivName();
}

void Life::update(const Homeland& home, double t, double rad, double rate) {
    expand = false;
    naturalLevel = home.level;

    if (stage == NONE) {
        biomass = home.biomass;

        // Large life on land for a while: people
        if (naturalLevel < MULTICELL_COMPLEX || home.land < TRIBAL_LAND) {
            settled = 0;
            return;
        }
        settled += t * rate / home.wait;
        if (settled > TRIBAL_WAIT && happens(t * rate / home.wait / TRIBAL_MEAN))
            setLifeLevel(INTELLIGENT_TRIBAL);
        return;
    }

    if (stage < INTELLIGENT_INTERPLANETARY) {
        // They live from the life on land
        if (home.land < TRIBAL_FALL) {
            endCivilization();
            biomass = home.biomass;
            return;
        }
        if (stage == INTELLIGENT_GLOBAL && home.land < GLOBAL_FALL) {
            stage = INTELLIGENT_TRIBAL;
            return;
        }

        const double change = home.supported - biomass;
        biomass += change * std::min(1.0, change > 0 ? t * rate * 0.0003 : t * 0.01);

        // Interplanetary requires a successful colony ship
        if (stage == INTELLIGENT_TRIBAL && home.land >= TRIBAL_LAND
            && happens((biomass - 3600) / 14000000.0 * rate * t / GLOBAL_CHANCE_TIME))
            stage = INTELLIGENT_GLOBAL;
        return;
    }

    // Interplanetary or colony: their technology keeps them alive also on dead worlds
    const double support = std::max(home.supported, TECH_COLONY_SUPPORT_FLOOR);
    timer += static_cast<int>(t);
    t *= rate;

    double growthRate = (stage == INTELLIGENT_INTERPLANETARY) ? interstellar_growth_rate : colony_growth_rate;
    double natural_growth = t * 0.0003 * (support - biomass);

    if (stage == INTELLIGENT_INTERPLANETARY) {
        if (biomass < civilization_compact_constant * rad) {
            if (natural_growth > t * growthRate)
                biomass += natural_growth;
            else
                biomass += t * growthRate * (civilization_compact_constant * rad * rad * rad - biomass);
        } else {
            biomass += t * growthRate * (civilization_compact_constant * rad - biomass);
        }
    } else {
        if (natural_growth > t * growthRate)
            biomass += natural_growth;
        else
            biomass += t * growthRate * (civilization_compact_constant * rad - biomass);

        if (biomass > interstellar_min_size) stage = INTELLIGENT_INTERPLANETARY;
    }

    int expandRate = (stage == INTELLIGENT_INTERPLANETARY) ? interstellar_expand_rate : colony_expand_rate;
    if (timer > expandRate && rate > 0) {
        expand = true;
        timer = 0;
    }
}

// The people are gone, with their name, colour and id. The natural life goes on.
void Life::endCivilization() {
    if (stage == NONE)
        return;
    stage = NONE;
    id = -1;
    biomass = 0;
    expand = false;
    timer = 0;
    settled = 0;
    description = "";
    civName = "";
    lifeColor = randomColor();
}

bool Life::willExp() const noexcept {
    return expand;
}

// What the people are. Where they live follows from their world: PlanetWords::peoplePlace.
void Life::genDesc() {
    static const std::vector<std::string> creature = { 
        "amphibians", "reptiles", "birds", "mammals", "insects", "snails", 
        "arachnids", "crustaceans", "worms", "fungi-like organisms",
        "slugs", "tentacled beasts", "hexapods"
    };

    // The adjective takes one number of the stream, as if all were equally likely. A copy of the stream
    // shows which number that is, so that the odds can lean without drawing differently.
    const auto pickAdjective = [this] {
        auto copy = simrng::engine();
        const double roll = std::uniform_real_distribution<double>(0, 1)(copy);
        modernRandomWithLimits(0, static_cast<int>(std::size(ADJECTIVES)) - 1);
        return std::string(adjective(gravity, roll));
    };
    description = pickAdjective() + " " +
                 creature[modernRandomWithLimits(0, static_cast<int>(creature.size()) - 1)];
}

void Life::genCivName() {
    static const std::vector<std::string> part1 = { 
        "Gloo", "Ble", "Kri", "Zor", "Pla", "Xi", "Vora", "Sali", "Grom", "Trak", 
        "Mora", "Siv", "Ocr", "Ura", "Zet", "Kla", "Vex", "Dra", "Loo", "Trel"
    };
    static const std::vector<std::string> part2 = { 
        "bi", "to", "a", "i", "e", "u", "o", "ra", "si", "lo", "va", "ne", "mu", "ka"
    };
    static const std::vector<std::string> part3 = { 
        "ans", "oids", "ish", "ites", "ons", "erons", "alians", "ians", "ids", "ods"
    };

    civName = part1[modernRandomWithLimits(0, static_cast<int>(part1.size()) - 1)] + 
              part2[modernRandomWithLimits(0, static_cast<int>(part2.size()) - 1)] + 
              part3[modernRandomWithLimits(0, static_cast<int>(part3.size()) - 1)];
}

lType Life::getTypeEnum() const {
    return static_cast<lType>(dormant && !hasCivilization() ? NONE : getStoredLevel());
}

double Life::getBmass() const {
    return biomass;
}

int Life::getId() const {
    return id;
}

sf::Color Life::getCol() const {
    return lifeColor;
}

const std::string& Life::getDesc() const {
    return description;
}

const std::string& Life::getCivName() const {
    return civName;
}

int Life::modernRandomWithLimits(int min, int max) {
    std::uniform_int_distribution<int> uniform(min, max);
    return uniform(simrng::engine());
}

sf::Color Life::randomColor() {
    // In the order in which the compiler always drew them, for the same random numbers as before.
    const int b = modernRandomWithLimits(0, 255), g = modernRandomWithLimits(0, 255), r = modernRandomWithLimits(0, 255);
    return sf::Color(r, g, b);
}

bool Life::happens(double chance) {
    return chance > 0 && std::uniform_real_distribution<double>(0, 1)(simrng::engine()) < chance;
}

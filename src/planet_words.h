#pragma once
#include <array>
#include <optional>
#include <string>
#include <vector>
#include "CONSTANTS.h"
#include "planet_state.h"

// What Object Info says about a world, in words. Pure: no Space, no graphics. Designed in the project
// Planet-Lab (words.js) and kept close to it.
namespace PlanetWords
{
	// A shown number stays until the true one has moved clearly away from it.
	struct Held { double value; double shown; };

	// The words held for ONE shown body: a word stays until its value has clearly changed. Start a new one
	// for another body; a fresh one gives the words without any holding.
	struct Memory
	{
		std::array<std::optional<int>, Composition::PARTS> part;
		std::vector<int> partOrder, airOrder;
		std::optional<int> anyAir, airTop, airNext, clouds, melt, warm, poles, drowned, glowing, cracks, core, field;
		std::array<std::optional<int>, PLACES> life, dying;
		std::optional<Place> judged;				// the place that lifeIs tells about
		std::optional<int> losing, room, living;
		std::optional<int> lava, heat, cold, air, ice, sea;	// around the people
		std::array<std::optional<Held>, SEAS> cover;
		std::optional<Held> pressure, celsius;
	};

	struct Row { std::string label, value; };

	struct LifeLine { Place place; int level; bool dying, dormant; std::string text; };

	// The window's content below the name. Rows with nothing to say are left out. The value of "Life" has one
	// line for each place.
	struct Info
	{
		std::string about;				// one sentence about this kind of world
		std::vector<Row> top, bottom;
		double celsius = 0;				// the held number of the "Temperature" row
	};

	// One decimal under 10, two under 0.1
	std::string amount(double v);
	const char* partWord(Composition::Part part);
	std::string madeOf(const PlanetState& p, Memory& memory);
	std::string airWords(const PlanetState& p, Memory& memory);		// "" without air
	// One entry for each place with life, the most advanced first; on an asteroid only for the ground, always dormant. warmth: of the place with a star, else 0.
	std::vector<LifeLine> lifeWords(const PlanetState& p, double warmth, Memory& memory);
	// The value of the "Life" row. A civilization (stage) is the top line, in place of the life on land.
	std::string lifeText(const std::vector<LifeLine>& lines, lType stage);
	// The value of the "Life is" row: how the first of these lines gets on. "" without natural life or when it is dormant.
	std::string lifeIs(const PlanetState& p, const std::vector<LifeLine>& lines, double warmth, Memory& memory);
	// Where people live, to go after what they are: "by the shore". stage: of the civilization.
	std::string peoplePlace(const PlanetState& p, double warmth, lType stage, Memory& memory);
	Info info(const PlanetState& p, WorldClass kind, Memory& memory, double warmth, lType stage = NONE);
}

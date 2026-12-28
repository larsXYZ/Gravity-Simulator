#pragma once

#include <vector>

#include "sim_objects/celestial_body.h"

// The body that `target` is seen to orbit, or -1: the one that pulls it hardest,
// except that a moon belongs to its planet even where the star pulls harder.
int findOrbitPartner(const std::vector<Planet>& planets, const Planet& target);

// Keeps showing the same partner while two are about equally strong.
class SteadyPartner
{
public:
	static constexpr double SWITCH_SECONDS = 0.5;

	int get() const { return current; }
	void clear() { current = rival = -1; }
	// `strongest` is the best partner now, `seconds` the time since the last call.
	void update(int strongest, bool currentExists, double seconds);

private:
	int current{ -1 };
	int rival{ -1 };
	double rivalSeconds{ 0.0 };
};

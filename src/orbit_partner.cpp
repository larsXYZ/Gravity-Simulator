#include "orbit_partner.h"

#include <algorithm>
#include <cmath>

int findOrbitPartner(const std::vector<Planet>& planets, const Planet& target)
{
	auto usable = [&](const Planet& p) { return p.getId() != target.getId() && !p.isMarkedForRemoval(); };
	auto pullOf = [&](const Planet& p) {
		const double d = p.getDist(target);
		return p.getMass() / std::max(d * d, 0.01);
	};

	const Planet* strongest = nullptr;
	for (const Planet& p : planets)
		if (usable(p) && p.getMass() > 0.0 && (!strongest || pullOf(p) > pullOf(*strongest)))
			strongest = &p;
	if (!strongest)
		return -1;

	// A moon: bound to a planet and well inside its Hill sphere. Orbits last up to about half of
	// it; further out are bodies that only pass by, like neighbours in an asteroid belt.
	const Planet* planet = nullptr;
	for (const Planet& p : planets)
	{
		if (!usable(p) || &p == strongest || p.getMass() < target.getMass() || p.getMass() >= strongest->getMass())
			continue;
		const double distance = p.getDist(target);
		const double hillRadius = p.getDist(*strongest) * std::cbrt(p.getMass() / (3.0 * strongest->getMass()));
		const double speed = std::hypot(p.getxv() - target.getxv(), p.getyv() - target.getyv());
		const bool bound = 0.5 * speed * speed * distance < G * (p.getMass() + target.getMass());
		if (distance < 0.6 * hillRadius && bound && (!planet || pullOf(p) > pullOf(*planet)))
			planet = &p;
	}
	return (planet ? planet : strongest)->getId();
}

void SteadyPartner::update(int strongest, bool currentExists, double seconds)
{
	if (!currentExists || strongest == -1)
	{
		current = strongest;
		rival = -1;
		return;
	}
	if (strongest == current)
	{
		rival = -1;
		return;
	}
	if (strongest != rival)
	{
		rival = strongest;
		rivalSeconds = 0.0;
		return;
	}
	rivalSeconds += seconds;
	if (rivalSeconds >= SWITCH_SECONDS)
	{
		current = rival;
		rival = -1;
	}
}

#pragma once

#include <array>
#include <vector>

// The five Lagrange points of two bodies. Maths only; drawn by LagrangeLayer
// (visualization.cpp).
namespace lagrange
{
	struct Body
	{
		double x{ 0 }, y{ 0 };
		double xv{ 0 }, yv{ 0 };
		double mass{ 0 };
		double radius{ 0 };
	};

	struct Point
	{
		double x{ 0 }, y{ 0 };
		// Away from the centre the pair turns around (length 1). The orbit runs across it.
		double outX{ 1 }, outY{ 0 };
		// Direction in which a label is out of the way (length 1).
		double labelX{ 0 }, labelY{ 0 };
		// Distance to the nearest surface of the pair, negative inside a body.
		double clearance{ 0 };
		// Light bodies stay here for long. Never true for L1, L2 and L3.
		bool stable{ false };
		// 1: as good as exact. 0: the point means nothing (orbit far from circular,
		// other bodies pull too strongly, or it lies inside one of the pair).
		double confidence{ 0 };
	};

	// L4 and L5 hold light bodies when the heavy body has more than about 25 times
	// the mass of the other one.
	bool holdsAtL4(double primaryMass, double secondaryMass);

	// L1..L5 in that order. The primary is the heavier body.
	std::array<Point, 5> points(const Body& primary, const Body& secondary, const std::vector<Body>& others = {});

	double eccentricity(const Body& a, const Body& b);
}

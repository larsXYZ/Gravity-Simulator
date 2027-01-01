#include "lagrange.h"

#include <algorithm>
#include <cmath>
#include <complex>

#include "CONSTANTS.h"

namespace lagrange
{
	namespace
	{
		using Vec = std::complex<double>; // x + iy; multiplying by i turns a vector by 90 degrees

		Vec position(const Body& b) { return { b.x, b.y }; }
		Vec velocity(const Body& b) { return { b.xv, b.yv }; }

		// Net pull along the line through both bodies, in the frame turning with them.
		// Units: distance 1, total mass 1, centre of mass at 0, so the primary is at
		// -mu and the secondary at 1 - mu.
		double pullOnAxis(double x, double mu)
		{
			const double a = x + mu;
			const double b = x - (1.0 - mu);
			return x - (1.0 - mu) * a / std::pow(std::abs(a), 3) - mu * b / std::pow(std::abs(b), 3);
		}

		// The pull only grows from low to high x between two bodies, so there is one zero.
		double zeroOnAxis(double low, double high, double mu)
		{
			for (int i = 0; i < 60; ++i)
			{
				const double middle = 0.5 * (low + high);
				(pullOnAxis(middle, mu) < 0.0 ? low : high) = middle;
			}
			return 0.5 * (low + high);
		}

		double smoothstep(double from, double to, double value)
		{
			const double t = std::clamp((value - from) / (to - from), 0.0, 1.0);
			return t * t * (3.0 - 2.0 * t);
		}

		// Never closer than `softening`, so a small body resting at a point does not count as a disturbance.
		Vec pull(const std::vector<Body>& bodies, Vec at, double softening)
		{
			Vec sum = 0.0;
			for (const Body& body : bodies)
			{
				const Vec d = position(body) - at;
				sum += G * body.mass * d / std::pow(std::max(std::abs(d), softening), 3);
			}
			return sum;
		}
	}

	bool holdsAtL4(double primaryMass, double secondaryMass)
	{
		const double total = primaryMass + secondaryMass;
		return total * total > 27.0 * primaryMass * secondaryMass;
	}

	double eccentricity(const Body& a, const Body& b)
	{
		const Vec r = position(b) - position(a);
		const Vec v = velocity(b) - velocity(a);
		const double spin = (std::conj(r) * v).imag();
		return std::abs(Vec(0, -1) * v * spin / (G * (a.mass + b.mass)) - r / std::abs(r));
	}

	std::array<Point, 5> points(const Body& primary, const Body& secondary, const std::vector<Body>& others)
	{
		std::array<Point, 5> result;
		const double total = primary.mass + secondary.mass;
		const Vec r = position(secondary) - position(primary);
		const double distance = std::abs(r);
		if (!(total > 0.0) || !(distance > 0.0))
			return result;

		const double mu = secondary.mass / total;
		const Vec center = position(primary) + mu * r;
		const double turning = (std::conj(r) * (velocity(secondary) - velocity(primary))).imag() < 0.0 ? -1.0 : 1.0;

		const double edge = 1e-9;
		const double corner = 0.5 * std::sqrt(3.0) * turning; // positive is ahead in the orbit
		const Vec places[5] = {
			zeroOnAxis(-mu + edge, 1.0 - mu - edge, mu),
			zeroOnAxis(1.0 - mu + edge, 2.0, mu),
			zeroOnAxis(-2.0, -mu - edge, mu),
			{ 0.5 - mu, corner },
			{ 0.5 - mu, -corner },
		};
		const Vec behind = Vec(0, -turning);

		const double circular = 1.0 - smoothstep(0.05, 0.8, eccentricity(primary, secondary));
		const double softening = 0.1 * distance;
		const Vec sharedPull = (1.0 - mu) * pull(others, position(primary), softening)
			+ mu * pull(others, position(secondary), softening);
		const double pairPull = G * total / (distance * distance);

		for (int i = 0; i < 5; ++i)
		{
			const Vec at = center + places[i] * r;
			const Vec out = (i < 3 ? Vec(1.0) : places[i] / std::abs(places[i])) * r / distance; // L1 can be at the centre
			const Vec label = (i == 0 ? behind : places[i] / std::abs(places[i])) * r / distance;
			Point& p = result[i];
			p.x = at.real();
			p.y = at.imag();
			p.outX = out.real();
			p.outY = out.imag();
			p.labelX = label.real();
			p.labelY = label.imag();
			p.clearance = std::min(std::abs(at - position(primary)) - primary.radius,
				std::abs(at - position(secondary)) - secondary.radius);
			p.stable = i >= 3 && holdsAtL4(primary.mass, secondary.mass);

			// What pulls the whole pair along does no harm, only the difference does.
			const double disturbance = std::abs(pull(others, at, softening) - sharedPull) / pairPull;
			const double undisturbed = 1.0 - smoothstep(-2.0, 0.0, std::log10(std::max(disturbance, 1e-9)));
			p.confidence = p.clearance > 0.0 ? circular * undisturbed : 0.0;
		}
		return result;
	}
}

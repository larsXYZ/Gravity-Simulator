// Colony ships: choosing a target, planning the transfer, flying and drawing.
#include "space.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace {

// ---- Colony-ship orbital transfer planner -------------------------------
// Ships fly a real gravity trajectory around the dominant primary (usually the
// star, or a shared parent planet for moons).  A 2D Lambert transfer is chosen
// at launch / after leaving the source gravity well, and a gentle receding-
// horizon correction keeps the unpowered conic on target.  This replaces the
// old straight-line lead pursuit, whose heliocentric velocity was unrelated
// to the energy actually needed to reach the target orbit.

constexpr double colonyShipTimeout = 80000.0;
constexpr double colonyGuidanceInterval = 200.0;
constexpr double colonyMaxSteerAccel = 0.00025;
constexpr double colonyTimeCostWeight = 3.0e-6;
constexpr double colonyMinExcessFactor = 0.10; // min v_inf = 0.1 * vEsc
constexpr int colonyPredictMaxSteps = 20000;
constexpr int colonyPredictMaxBodies = 10;
constexpr int colonyScanSamples = 200;

struct ColonyPredictBody
{
	int id;
	double x, y, vx, vy, mass;
};

struct ColonyPredictSample
{
	double t;
	double rx, ry; // target relative to central body
};

struct ColonyTargetTrack
{
	bool valid{false};
	int targetId{-1};
	int centralId{-1};
	double dt{0.0};
	double maxT{0.0};
	std::vector<ColonyPredictSample> samples;
	double centralX{0.0}, centralY{0.0}, centralVx{0.0}, centralVy{0.0};
	double mu{0.0};
	bool ccw{true};
};

struct ColonyLambertResult
{
	bool valid{false};
	double v1x{0.0}, v1y{0.0};
};

struct ColonyPlan
{
	bool valid{false};
	int centralId{-1};
	double tof{0.0};
	double cost{std::numeric_limits<double>::max()};
	sf::Vector2f desiredInertial{0.f, 0.f};
};

int colonyFindPlanetIdx(const std::vector<Planet>& planets, int id)
{
	for (size_t i = 0; i < planets.size(); ++i)
		if (planets[i].getId() == id) return static_cast<int>(i);
	return -1;
}

int colonyDominantAttractor(const std::vector<Planet>& planets, sf::Vector2f pos, int excludeId)
{
	int best = -1;
	double bestAccel = -1.0;
	for (size_t i = 0; i < planets.size(); ++i)
	{
		const Planet& p = planets[i];
		if (p.isMarkedForRemoval() || p.getId() == excludeId || !(p.getMass() > 0.0)) continue;
		const double dx = static_cast<double>(p.getPosition().x) - pos.x;
		const double dy = static_cast<double>(p.getPosition().y) - pos.y;
		const double d2 = std::max(dx * dx + dy * dy, 1e-6);
		const double acc = G * p.getMass() / d2;
		if (acc > bestAccel)
		{
			bestAccel = acc;
			best = static_cast<int>(i);
		}
	}
	return best;
}

void colonyBuildParentChain(const std::vector<Planet>& planets, int startId,
	std::vector<int>& chain, int maxDepth = 8)
{
	chain.clear();
	int cur = startId;
	for (int d = 0; d < maxDepth && cur >= 0; ++d)
	{
		if (std::find(chain.begin(), chain.end(), cur) != chain.end()) break;
		chain.push_back(cur);
		const int idx = colonyFindPlanetIdx(planets, cur);
		if (idx < 0) break;
		const int pidx = colonyDominantAttractor(planets, planets[idx].getPosition(), cur);
		if (pidx < 0) break;
		// A body is only a "parent" if it is actually more massive than the
		// child.  Otherwise the most massive star would get the nearest planet
		// as its parent, creating bogus hierarchy cycles/ties.
		if (planets[pidx].getMass() <= planets[idx].getMass() * 1.05) break;
		cur = planets[pidx].getId();
	}
}

// Lowest common ancestor of the source and target in the gravitational
// hierarchy: a shared parent planet for sibling moons, the star for planets.
int colonyFindCommonCentral(const std::vector<Planet>& planets, int sourceId, int targetId)
{
	std::vector<int> a, b;
	colonyBuildParentChain(planets, sourceId, a);
	colonyBuildParentChain(planets, targetId, b);
	int best = -1;
	int bestScore = std::numeric_limits<int>::max();
	for (size_t i = 0; i < a.size(); ++i)
		for (size_t j = 0; j < b.size(); ++j)
			if (a[i] == b[j])
			{
				const int score = static_cast<int>(i + j);
				if (score < bestScore)
				{
					bestScore = score;
					best = a[i];
				}
			}
	return best;
}

std::vector<int> colonyCollectPredictorIds(const std::vector<Planet>& planets,
	int targetId, int centralId)
{
	std::vector<int> ids;
	auto add = [&](int id) {
		if (id < 0) return;
		const int idx = colonyFindPlanetIdx(planets, id);
		if (idx < 0) return;
		if (planets[idx].isMarkedForRemoval() || !(planets[idx].getMass() > 0.0)) return;
		if (std::find(ids.begin(), ids.end(), id) == ids.end()) ids.push_back(id);
	};
	add(targetId);
	add(centralId);
	std::vector<int> chain;
	colonyBuildParentChain(planets, targetId, chain, 6);
	for (int id : chain) add(id);
	colonyBuildParentChain(planets, centralId, chain, 4);
	for (int id : chain) add(id);

	std::vector<int> order;
	for (size_t i = 0; i < planets.size(); ++i)
	{
		if (planets[i].isMarkedForRemoval() || !(planets[i].getMass() > 0.0)) continue;
		order.push_back(static_cast<int>(i));
	}
	std::sort(order.begin(), order.end(), [&](int ia, int ib) {
		if (planets[ia].getMass() != planets[ib].getMass())
			return planets[ia].getMass() > planets[ib].getMass();
		return planets[ia].getId() < planets[ib].getId();
	});
	for (int idx : order)
	{
		if (static_cast<int>(ids.size()) >= colonyPredictMaxBodies) break;
		add(planets[idx].getId());
	}
	return ids;
}

// Predicts the target's motion relative to the primary for the next maxT time
// units using a small mutual-gravity N-body subset (target, its parent chain,
// central and the heaviest perturbers).  This keeps moon phase and binary
// motion accurate instead of assuming a simple fixed Kepler orbit.
bool colonyBuildTargetTrack(const std::vector<Planet>& planets,
	int targetId, int centralId, double maxT, double timestep,
	ColonyTargetTrack& track)
{
	track = ColonyTargetTrack();
	if (!(maxT > 0.0)) return false;
	const int tIdx = colonyFindPlanetIdx(planets, targetId);
	const int cIdx = colonyFindPlanetIdx(planets, centralId);
	if (tIdx < 0 || cIdx < 0) return false;
	const Planet& target = planets[tIdx];
	const Planet& central = planets[cIdx];
	if (target.isMarkedForRemoval() || central.isMarkedForRemoval()) return false;
	if (!(central.getMass() > 0.0)) return false;

	track.targetId = targetId;
	track.centralId = centralId;
	track.centralX = central.getPosition().x;
	track.centralY = central.getPosition().y;
	track.centralVx = central.getVelocity().x;
	track.centralVy = central.getVelocity().y;
	track.mu = G * central.getMass();

	const double rtx = static_cast<double>(target.getPosition().x) - track.centralX;
	const double rty = static_cast<double>(target.getPosition().y) - track.centralY;
	const double vtx = static_cast<double>(target.getVelocity().x) - track.centralVx;
	const double vty = static_cast<double>(target.getVelocity().y) - track.centralVy;
	const double h = rtx * vty - rty * vtx;
	track.ccw = (std::abs(h) > 1e-12) ? (h >= 0.0) : true;

	const std::vector<int> ids = colonyCollectPredictorIds(planets, targetId, centralId);
	if (ids.size() < 2) return false;
	std::vector<ColonyPredictBody> bodies;
	bodies.reserve(ids.size());
	int tLocal = -1, cLocal = -1;
	for (size_t k = 0; k < ids.size(); ++k)
	{
		const int idx = colonyFindPlanetIdx(planets, ids[k]);
		if (idx < 0) continue;
		const Planet& p = planets[idx];
		bodies.push_back({ p.getId(),
			p.getPosition().x, p.getPosition().y,
			p.getVelocity().x, p.getVelocity().y,
			p.getMass() });
		const int local = static_cast<int>(bodies.size()) - 1;
		if (p.getId() == targetId) tLocal = local;
		if (p.getId() == centralId) cLocal = local;
	}
	if (tLocal < 0 || cLocal < 0) return false;

	const double baseDt = std::max(1e-3, static_cast<double>(timestep));
	const double dt = std::max(baseDt, maxT / static_cast<double>(colonyPredictMaxSteps));
	const int steps = std::max(1, static_cast<int>(std::ceil(maxT / dt)));
	track.dt = dt;
	track.maxT = steps * dt;

	std::vector<double> ax(bodies.size(), 0.0), ay(bodies.size(), 0.0);
	auto computeAccels = [&]() {
		std::fill(ax.begin(), ax.end(), 0.0);
		std::fill(ay.begin(), ay.end(), 0.0);
		for (size_t i = 0; i < bodies.size(); ++i)
		{
			for (size_t j = 0; j < bodies.size(); ++j)
			{
				if (i == j) continue;
				const double dx = bodies[j].x - bodies[i].x;
				const double dy = bodies[j].y - bodies[i].y;
				const double d2 = std::max(dx * dx + dy * dy, 1e-6);
				const double invD3 = 1.0 / (d2 * std::sqrt(d2));
				const double f = G * bodies[j].mass * invD3;
				ax[i] += f * dx;
				ay[i] += f * dy;
			}
		}
	};
	computeAccels();
	track.samples.reserve(static_cast<size_t>(steps) + 1);
	track.samples.push_back({ 0.0, bodies[tLocal].x - bodies[cLocal].x,
		bodies[tLocal].y - bodies[cLocal].y });
	const double halfDt = 0.5 * dt;
	for (int step = 0; step < steps; ++step)
	{
		for (size_t i = 0; i < bodies.size(); ++i)
		{
			bodies[i].vx += ax[i] * halfDt;
			bodies[i].vy += ay[i] * halfDt;
			bodies[i].x += bodies[i].vx * dt;
			bodies[i].y += bodies[i].vy * dt;
		}
		computeAccels();
		for (size_t i = 0; i < bodies.size(); ++i)
		{
			bodies[i].vx += ax[i] * halfDt;
			bodies[i].vy += ay[i] * halfDt;
		}
		const double rx = bodies[tLocal].x - bodies[cLocal].x;
		const double ry = bodies[tLocal].y - bodies[cLocal].y;
		if (!std::isfinite(rx) || !std::isfinite(ry)) return false;
		track.samples.push_back({ (step + 1) * dt, rx, ry });
	}
	track.valid = true;
	return true;
}

bool colonyTrackAt(const ColonyTargetTrack& track, double T, double& rx, double& ry)
{
	if (!track.valid || track.samples.empty() || T < 0.0) return false;
	const double u = T / track.dt;
	int i = static_cast<int>(std::floor(u));
	double frac = u - i;
	if (i < 0) { i = 0; frac = 0.0; }
	if (i >= static_cast<int>(track.samples.size()) - 1)
	{
		i = static_cast<int>(track.samples.size()) - 1;
		frac = 0.0;
	}
	const ColonyPredictSample& a = track.samples[i];
	if (frac <= 0.0 || i + 1 >= static_cast<int>(track.samples.size()))
	{
		rx = a.rx;
		ry = a.ry;
	}
	else
	{
		const ColonyPredictSample& b = track.samples[i + 1];
		rx = a.rx + (b.rx - a.rx) * frac;
		ry = a.ry + (b.ry - a.ry) * frac;
	}
	return std::isfinite(rx) && std::isfinite(ry);
}

double colonyStumpffC(double z)
{
	if (z > 1e-8)
	{
		const double s = std::sqrt(z);
		return (1.0 - std::cos(s)) / z;
	}
	if (z < -1e-8)
	{
		const double s = std::sqrt(-z);
		return (std::cosh(s) - 1.0) / (-z);
	}
	return 0.5 - z / 24.0 + z * z / 720.0;
}

double colonyStumpffS(double z)
{
	if (z > 1e-8)
	{
		const double s = std::sqrt(z);
		return (s - std::sin(s)) / (s * s * s);
	}
	if (z < -1e-8)
	{
		const double s = std::sqrt(-z);
		return (std::sinh(s) - s) / (s * s * s);
	}
	return 1.0 / 6.0 - z / 120.0 + z * z / 5040.0;
}

// Zero-revolution 2D Lambert solver (universal variables).
bool colonyLambert(double r1x, double r1y, double r2x, double r2y,
	double tof, double mu, bool ccw, ColonyLambertResult& out)
{
	out = ColonyLambertResult();
	if (!(tof > 0.0) || !(mu > 0.0)) return false;
	const double r1m = std::hypot(r1x, r1y);
	const double r2m = std::hypot(r2x, r2y);
	if (!(r1m > 1e-9) || !(r2m > 1e-9)) return false;
	double cosd = (r1x * r2x + r1y * r2y) / (r1m * r2m);
	cosd = std::clamp(cosd, -1.0, 1.0);
	const double cross = r1x * r2y - r1y * r2x;
	double dtheta = std::acos(cosd);
	if ((ccw && cross < 0.0) || (!ccw && cross > 0.0)) dtheta = 2.0 * PI - dtheta;
	const double sinD = std::sin(dtheta);
	if (std::abs(sinD) < 1e-7 || std::abs(1.0 - cosd) < 1e-12) return false;
	const double A = sinD * std::sqrt(r1m * r2m / (1.0 - cosd));

	auto tofAt = [&](double z, double& tOut) -> bool {
		const double c = colonyStumpffC(z);
		const double s = colonyStumpffS(z);
		if (!(c > 1e-14) || !std::isfinite(c) || !(s > 0.0) || !std::isfinite(s)) return false;
		const double y = r1m + r2m + A * (z * s - 1.0) / std::sqrt(c);
		if (!(y > 0.0) || !std::isfinite(y)) return false;
		const double x = std::sqrt(y / c);
		tOut = (x * x * x * s + A * std::sqrt(y)) / std::sqrt(mu);
		return std::isfinite(tOut);
	};

	double t0 = 0.0;
	if (!tofAt(0.0, t0)) return false;

	double zlo = 0.0, zhi = 0.0;
	bool negativeBranch = tof < t0;
	if (negativeBranch)
	{
		double z = 0.0;
		double step = 0.25;
		bool found = false;
		for (int it = 0; it < 80; ++it)
		{
			const double zc = z - step;
			if (zc < -1e6) break;
			double tc = 0.0;
			const bool ok = tofAt(zc, tc);
			if (!ok || tc <= tof)
			{
				zlo = zc;
				zhi = z;
				found = true;
				break;
			}
			z = zc;
			step *= 1.35;
		}
		if (!found) return false;
	}
	else
	{
		const double zmax = 4.0 * PI * PI - 1e-7;
		double z = 0.0;
		double step = 0.25;
		bool found = false;
		for (int it = 0; it < 120; ++it)
		{
			const double zn = std::min(zmax, z + step);
			double tn = 0.0;
			const bool ok = tofAt(zn, tn);
			if (ok && tn >= tof)
			{
				zlo = z;
				zhi = zn;
				found = true;
				break;
			}
			z = zn;
			step *= 1.2;
			if (z >= zmax - 1e-9) break;
		}
		if (!found) return false;
	}

	// Bisection on z (invalid y is treated as T=0 on the hyperbolic branch).
	for (int it = 0; it < 90; ++it)
	{
		const double zm = 0.5 * (zlo + zhi);
		double tm = 0.0;
		const bool ok = tofAt(zm, tm);
		if (!ok)
		{
			if (negativeBranch) zlo = zm;
			else zhi = zm;
			continue;
		}
		if (tm < tof) zlo = zm;
		else zhi = zm;
		if (std::abs(tm - tof) <= 1e-8 * std::max(1.0, tof)) break;
	}
	const double z = 0.5 * (zlo + zhi);
	const double c = colonyStumpffC(z);
	const double s = colonyStumpffS(z);
	if (!(c > 1e-14)) return false;
	const double y = r1m + r2m + A * (z * s - 1.0) / std::sqrt(c);
	if (!(y > 0.0) || !std::isfinite(y)) return false;
	const double f = 1.0 - y / r1m;
	const double g = A * std::sqrt(y / mu);
	if (!std::isfinite(f) || !std::isfinite(g) || std::abs(g) < 1e-12) return false;
	out.v1x = (r2x - f * r1x) / g;
	out.v1y = (r2y - f * r1y) / g;
	if (!std::isfinite(out.v1x) || !std::isfinite(out.v1y)) return false;
	out.valid = true;
	return true;
}

// Reject transfer conics whose periapsis dives into the primary (or straight
// through it), so ships no longer launch onto star-impacting orbits.
bool colonyOrbitClearsPrimary(double r1x, double r1y, double v1x, double v1y,
	double mu, double primaryRadius)
{
	const double r = std::hypot(r1x, r1y);
	const double v2 = v1x * v1x + v1y * v1y;
	if (!(r > 1e-9) || !std::isfinite(v2)) return false;
	const double energy = 0.5 * v2 - mu / r;
	const double h = r1x * v1y - r1y * v1x;
	const double e2 = 1.0 + 2.0 * energy * h * h / (mu * mu);
	const double e = std::sqrt(std::max(0.0, e2));
	const double p = h * h / mu;
	const double rp = p / (1.0 + e);
	return std::isfinite(rp) && rp > primaryRadius * 1.15;
}

struct ColonyScanParams
{
	double maxT{colonyShipTimeout};
	double minT{0.0};
	double timeWeight{colonyTimeCostWeight};
	sf::Vector2f refVel{0.f, 0.f}; // source vel (launch cost) or ship vel (correction cost)
};

ColonyPlan colonyScanTransfer(const std::vector<Planet>& planets,
	const ColonyTargetTrack& track, sf::Vector2f r1, const ColonyScanParams& params)
{
	ColonyPlan best;
	if (!track.valid) return best;
	const int cIdx = colonyFindPlanetIdx(planets, track.centralId);
	if (cIdx < 0) return best;
	const double primaryRadius = planets[cIdx].getRadius();
	const double maxT = std::min(params.maxT, track.maxT);
	if (!(maxT > 0.0)) return best;
	const double minT = std::max(1.0, std::min(
		params.minT > 0.0 ? params.minT : 40.0, maxT * 0.5));
	const int n = colonyScanSamples;
	if (!(maxT > minT)) return best;
	const double ratio = std::pow(maxT / minT, 1.0 / static_cast<double>(n - 1));

	for (int k = 0; k < n; ++k)
	{
		const double T = (k == n - 1) ? maxT : minT * std::pow(ratio, k);
		double r2x = 0.0, r2y = 0.0;
		if (!colonyTrackAt(track, T, r2x, r2y)) continue;
		if (std::hypot(r2x, r2y) < 1e-6) continue;
		ColonyLambertResult lam;
		if (!colonyLambert(r1.x, r1.y, r2x, r2y, T, track.mu, track.ccw, lam)) continue;
		if (!colonyOrbitClearsPrimary(r1.x, r1.y, lam.v1x, lam.v1y, track.mu, primaryRadius))
			continue;
		const double speedRelCentral = std::hypot(lam.v1x, lam.v1y);
		if (!std::isfinite(speedRelCentral) || speedRelCentral > 50.0) continue;
		const sf::Vector2f desired(
			static_cast<float>(track.centralVx + lam.v1x),
			static_cast<float>(track.centralVy + lam.v1y));
		const double dvx = static_cast<double>(desired.x) - params.refVel.x;
		const double dvy = static_cast<double>(desired.y) - params.refVel.y;
		const double cost = std::hypot(dvx, dvy) + params.timeWeight * T;
		if (cost < best.cost)
		{
			best.valid = true;
			best.centralId = track.centralId;
			best.tof = T;
			best.cost = cost;
			best.desiredInertial = desired;
		}
	}
	return best;
}

// Integrates the target track and solves a fixed time-of-flight Lambert
// correction from the ship's current state (receding-horizon guidance).
bool colonyGuidanceVelocity(const std::vector<Planet>& planets,
	int targetId, int centralId, sf::Vector2f shipPos, double tof, double timestep,
	sf::Vector2f& desiredInertial)
{
	if (!(tof > 1e-3)) return false;
	ColonyTargetTrack track;
	if (!colonyBuildTargetTrack(planets, targetId, centralId, tof, timestep, track))
		return false;
	double r2x = 0.0, r2y = 0.0;
	if (!colonyTrackAt(track, tof, r2x, r2y)) return false;
	const double r1x = static_cast<double>(shipPos.x) - track.centralX;
	const double r1y = static_cast<double>(shipPos.y) - track.centralY;
	ColonyLambertResult lam;
	if (!colonyLambert(r1x, r1y, r2x, r2y, tof, track.mu, track.ccw, lam))
		return false;
	const int cIdx = colonyFindPlanetIdx(planets, centralId);
	if (cIdx < 0) return false;
	if (!colonyOrbitClearsPrimary(r1x, r1y, lam.v1x, lam.v1y, track.mu, planets[cIdx].getRadius()))
		return false;
	desiredInertial = sf::Vector2f(
		static_cast<float>(track.centralVx + lam.v1x),
		static_cast<float>(track.centralVy + lam.v1y));
	return true;
}

void colonySetSteeringToward(sf::Vector2f shipVel, sf::Vector2f desiredInertial,
	double horizon, sf::Vector2f& steerAccelOut)
{
	sf::Vector2f dv = desiredInertial - shipVel;
	horizon = std::max(horizon, 1.0);
	sf::Vector2f accel(dv.x / static_cast<float>(horizon), dv.y / static_cast<float>(horizon));
	const double mag = std::hypot(accel.x, accel.y);
	if (mag > colonyMaxSteerAccel && mag > 0.0)
	{
		const float scale = static_cast<float>(colonyMaxSteerAccel / mag);
		accel.x *= scale;
		accel.y *= scale;
	}
	if (!std::isfinite(accel.x) || !std::isfinite(accel.y)) accel = { 0.f, 0.f };
	steerAccelOut = accel;
}

} // namespace

int Space::findBestPlanetByRef(const Planet& query_planet)
{
	return findBestPlanetByPosition(query_planet.getPosition(), query_planet.getId());
}

int Space::findBestPlanetByPosition(sf::Vector2f queryPos, int queryId)
{
	// Colony target: the CLOSEST colonizable world (rocky or terrestrial, not a gas cloud,
	// life below civilization level) that no ship is already heading to.
	// Technological colonies can settle any solid world, even ones that
	// cannot naturally support life.
	int ind = -1;
	double nearest = std::numeric_limits<double>::max();

	for (size_t i = 0; i < planets.size(); i++)
	{
		const BodyType type = planets[i].getType();
		if ((type == ROCKY || type == TERRESTRIAL) && !planets[i].isCloud())
		{
			const int nr = planets[i].getLife().getTypeEnum();
			if (nr >= 4) continue;
			if (planets[i].getId() == queryId) continue;
			bool alreadyTargeted = false;
			for (const auto& ship : colony_ships)
				if (ship.targetId == planets[i].getId()) { alreadyTargeted = true; break; }
			if (alreadyTargeted) continue;
			const double dx = (double)planets[i].getPosition().x - queryPos.x;
			const double dy = (double)planets[i].getPosition().y - queryPos.y;
			const double dist2 = dx * dx + dy * dy;
			if (dist2 < nearest)
			{
				nearest = dist2;
				ind = i;
			}
		}
	}

	return ind;
}

bool Space::launchColonyShip(Planet& source)
{
	if (colony_ships.size() >= 16) return false;
	const int idx = findBestPlanetByRef(source);
	if (idx < 0) return false;

	const Planet& target = planets[idx];
	const sf::Vector2f srcPos = source.getPosition();
	const sf::Vector2f srcVel = source.getVelocity();
	const sf::Vector2f tgtPos = target.getPosition();
	const sf::Vector2f tgtVel = target.getVelocity();

	sf::Vector2f toTgt = tgtPos - srcPos;
	const double toLen = std::hypot(toTgt.x, toTgt.y);
	if (toLen < 1e-6) return false;
	toTgt = sf::Vector2f(toTgt.x / static_cast<float>(toLen),
		toTgt.y / static_cast<float>(toLen));
	const double launchR = std::max(source.getRadius() * 3.0, 0.01);
	const double vEsc = std::sqrt(2.0 * G * source.getMass() / launchR);

	ColonyShip ship;
	ship.pos = srcPos + toTgt * static_cast<float>(launchR);
	ship.vel = srcVel;

	ship.civId = source.getLife().getId();
	ship.sourceId = source.getId();
	ship.targetId = target.getId();
	ship.civName = source.getLife().getCivName();
	ship.civDesc = source.getLife().getDesc();
	ship.color = source.getLife().getCol();
	ship.launchedAt = curr_time;
	ship.guiding = false;
	ship.needsPlan = false;
	ship.directMode = false;
	ship.centralId = -1;
	ship.arrivalTime = 0.0;
	ship.nextGuidanceTime = 0.0;
	ship.steerAccel = { 0.f, 0.f };

	const int centralId = colonyFindCommonCentral(planets, source.getId(), target.getId());
	bool planned = false;
	if (centralId >= 0 && centralId != target.getId())
	{
		ColonyTargetTrack track;
		if (colonyBuildTargetTrack(planets, target.getId(), centralId,
			std::max(1.0, colonyShipTimeout - 8000.0), timestep, track))
		{
			const bool localPrimary = (centralId == source.getId());
			sf::Vector2f launchPos = ship.pos;
			sf::Vector2f launchDir = toTgt;
			ColonyPlan plan;
			if (localPrimary)
			{
				ColonyScanParams params;
				params.maxT = colonyShipTimeout - 8000.0;
				params.minT = 20.0;
				params.refVel = srcVel;
				const sf::Vector2f r1 = launchPos - sf::Vector2f(
					static_cast<float>(track.centralX), static_cast<float>(track.centralY));
				plan = colonyScanTransfer(planets, track, r1, params);
				if (plan.valid)
				{
					ship.pos = launchPos;
					ship.vel = plan.desiredInertial;
					ship.centralId = centralId;
					ship.arrivalTime = curr_time + plan.tof;
					ship.guiding = true;
					ship.nextGuidanceTime = curr_time;
					planned = true;
				}
			}
			else
			{
				// Iterate launch-point direction so the radial hyperbolic
				// escape direction matches the transfer's v_inf vector.
				launchDir = toTgt;
				for (int iter = 0; iter < 4; ++iter)
				{
					launchPos = srcPos + launchDir * static_cast<float>(launchR);
					ColonyScanParams params;
					params.maxT = colonyShipTimeout - 8000.0;
					params.minT = 40.0;
					params.refVel = srcVel;
					const sf::Vector2f r1 = launchPos - sf::Vector2f(
						static_cast<float>(track.centralX), static_cast<float>(track.centralY));
					plan = colonyScanTransfer(planets, track, r1, params);
					if (!plan.valid) break;
					const sf::Vector2f vInf = plan.desiredInertial - srcVel;
					const double vm = std::hypot(vInf.x, vInf.y);
					if (vm < 1e-9) break;
					const sf::Vector2f newDir(vInf.x / static_cast<float>(vm),
						vInf.y / static_cast<float>(vm));
					const float dot = newDir.x * launchDir.x + newDir.y * launchDir.y;
					launchDir = newDir;
					if (dot > 0.99995f) break;
				}
				if (plan.valid)
				{
					launchPos = srcPos + launchDir * static_cast<float>(launchR);
					const sf::Vector2f r1 = launchPos - sf::Vector2f(
						static_cast<float>(track.centralX), static_cast<float>(track.centralY));
					ColonyScanParams params;
					params.maxT = colonyShipTimeout - 8000.0;
					params.minT = 40.0;
					params.refVel = srcVel;
					plan = colonyScanTransfer(planets, track, r1, params);
				}
				if (plan.valid)
				{
					const sf::Vector2f vInf = plan.desiredInertial - srcVel;
					const double vInfMag = std::hypot(vInf.x, vInf.y);
					const double vInfEff = std::max(vInfMag, colonyMinExcessFactor * vEsc);
					const double launchRelSpeed = std::sqrt(vEsc * vEsc + vInfEff * vInfEff);
					ship.pos = launchPos;
					ship.vel = srcVel + launchDir * static_cast<float>(launchRelSpeed);
					ship.centralId = centralId;
					ship.arrivalTime = curr_time + plan.tof;
					ship.guiding = false;
					ship.nextGuidanceTime = 0.0;
					planned = true;
				}
			}
		}
	}

	if (!planned)
	{
		// Fallback: closest approach straight burn (old behavior), with the
		// direct pursuit guidance below.  Used only when no common primary or
		// Lambert planning is impossible (e.g. satellite of the target).
		const double dist0 = toLen;
		double speed = std::clamp(dist0 / 3000.0, 0.15, 8.0) * 0.5;
		speed = std::max(speed, 1.05 * vEsc);
		ship.pos = srcPos + toTgt * static_cast<float>(launchR);
		ship.vel = srcVel + toTgt * static_cast<float>(speed);
		ship.centralId = -1;
		ship.arrivalTime = 0.0;
		ship.guiding = true;
		ship.directMode = true;
		ship.nextGuidanceTime = curr_time;
	}

	colony_ships.push_back(ship);
	return true;
}

//COLONIZATION — by colony ship (gravity-flown, may miss), not teleport.
void Space::launchColonyShips()
{
	for (auto& planet : planets)
	{
		if (planet.getLife().willExp())
			launchColonyShip(planet);
	}
	// Global civs (level 5) also attempt launches on a cooldown; a successful
	// arrival upgrades the source to interplanetary (level 6) in updateColonyShips.
	if (config.life_rate <= 0.0)
		return; // nothing develops, so no new ships
	for (auto& planet : planets)
	{
		if (planet.getLife().getTypeEnum() == INTELLIGENT_GLOBAL)
		{
			double& nextLaunch = colony_launch_cooldown[planet.getId()];
			if (curr_time >= nextLaunch)
				nextLaunch = curr_time + (launchColonyShip(planet)
					? global_civ_colony_success_cooldown : global_civ_colony_cooldown);
		}
	}
}

void Space::updateColonyShips()
{
	const double dt = timestep;
	for (size_t i = 0; i < colony_ships.size(); )
	{
		ColonyShip& ship = colony_ships[i];

		// Retarget if the destination vanished or developed its own civilization.
		{
			Planet* currentTarget = findPlanetPtr(ship.targetId);
			if (!currentTarget || currentTarget->isCloud() || static_cast<int>(currentTarget->getLife().getTypeEnum()) >= 4)
			{
				const int newIdx = findBestPlanetByPosition(ship.pos, -1);
				if (newIdx >= 0 && planets[newIdx].getId() != ship.targetId)
				{
					ship.targetId = planets[newIdx].getId();
					ship.centralId = -1;
					ship.arrivalTime = 0.0;
					ship.nextGuidanceTime = 0.0;
					ship.steerAccel = { 0.f, 0.f };
					ship.directMode = false;
					ship.guiding = true;
					ship.needsPlan = true;
				}
			}
		}

		Planet* target = findPlanetPtr(ship.targetId);
		if (target)
		{
			// Mid-flight replan (retarget or failed/expired transfer).
			if (ship.needsPlan && !ship.directMode)
			{
				ship.needsPlan = false;
				ship.guiding = true;
				const double remaining = colonyShipTimeout - (curr_time - ship.launchedAt) - 2000.0;
				int centralId = colonyFindCommonCentral(planets, ship.sourceId, ship.targetId);
				if (centralId < 0) centralId = ship.centralId;
				bool planned = false;
				if (centralId >= 0 && centralId != ship.targetId && remaining > 50.0)
				{
					ColonyTargetTrack track;
					if (colonyBuildTargetTrack(planets, ship.targetId, centralId,
						remaining, timestep, track))
					{
						ColonyScanParams params;
						params.maxT = remaining;
						params.minT = 20.0;
						params.refVel = ship.vel;
						const sf::Vector2f r1 = ship.pos - sf::Vector2f(
							static_cast<float>(track.centralX), static_cast<float>(track.centralY));
						ColonyPlan plan = colonyScanTransfer(planets, track, r1, params);
						if (plan.valid)
						{
							ship.centralId = centralId;
							ship.arrivalTime = curr_time + plan.tof;
							ship.nextGuidanceTime = curr_time;
							colonySetSteeringToward(ship.vel, plan.desiredInertial, colonyGuidanceInterval, ship.steerAccel);
							planned = true;
						}
					}
				}
				if (!planned)
				{
					ship.directMode = true;
					ship.centralId = -1;
				}
			}

			// Stay unpowered inside the source gravity well; once clear, re-plan
			// from the real post-escape state so any departure slop is removed.
			if (!ship.guiding && !ship.directMode)
			{
				bool clear = true;
				if (const Planet* src = findPlanetPtr(ship.sourceId))
				{
					if (ship.centralId != src->getId())
					{
						const double dSrc = std::hypot(
							ship.pos.x - src->getPosition().x,
							ship.pos.y - src->getPosition().y);
						double clearDist = src->getRadius() * 12.0;
						if (const Planet* cen = findPlanetPtr(ship.centralId))
						{
							const double rSc = std::hypot(
								src->getPosition().x - cen->getPosition().x,
								src->getPosition().y - cen->getPosition().y);
							if (rSc > 1e-3 && cen->getMass() > 0.0 && src->getMass() > 0.0)
							{
								const double ratioDist = rSc * std::sqrt(
									src->getMass() / (0.35 * cen->getMass()));
								clearDist = std::max(clearDist, ratioDist);
							}
						}
						clear = dSrc > clearDist;
					}
				}
				if (clear)
				{
					ship.guiding = true;
					ship.needsPlan = true;
				}
			}

			if (ship.directMode)
			{
				// Fallback direct pursuit: lead the target and close in.
				const sf::Vector2f tpos = target->getPosition();
				const sf::Vector2f tvel = target->getVelocity();
				double relSpeed = std::hypot(ship.vel.x - tvel.x, ship.vel.y - tvel.y);
				if (relSpeed < 0.05) relSpeed = 0.05;
				sf::Vector2f aim = tpos;
				for (int it = 0; it < 2; ++it)
				{
					const double tt = std::hypot(aim.x - ship.pos.x, aim.y - ship.pos.y) / relSpeed;
					aim = sf::Vector2f(tpos.x + tvel.x * static_cast<float>(tt),
						tpos.y + tvel.y * static_cast<float>(tt));
				}
				sf::Vector2f dir = aim - ship.pos;
				const double dLen = std::hypot(dir.x, dir.y);
				if (dLen > 1e-6)
				{
					dir = sf::Vector2f(dir.x / static_cast<float>(dLen),
						dir.y / static_cast<float>(dLen));
					const sf::Vector2f desired = tvel + dir * static_cast<float>(relSpeed);
					colonySetSteeringToward(ship.vel, desired, colonyGuidanceInterval, ship.steerAccel);
				}
			}
			else if (ship.guiding)
			{
				if (curr_time >= ship.nextGuidanceTime)
				{
					const double remaining = ship.arrivalTime - curr_time;
					bool guided = false;
					if (remaining > 30.0 && ship.centralId >= 0)
					{
						sf::Vector2f desired;
						if (colonyGuidanceVelocity(planets, ship.targetId, ship.centralId,
							ship.pos, remaining, timestep, desired))
						{
							ship.nextGuidanceTime = curr_time + colonyGuidanceInterval;
							colonySetSteeringToward(ship.vel, desired, colonyGuidanceInterval, ship.steerAccel);
							guided = true;
						}
					}
					if (!guided)
					{
						// Transfer expired or guidance failed: replan from the
						// current state (bounded by the ship's remaining time).
						const double timeLeft = colonyShipTimeout - (curr_time - ship.launchedAt) - 2000.0;
						if (timeLeft > 50.0 && ship.centralId >= 0)
						{
							ColonyTargetTrack track;
							if (colonyBuildTargetTrack(planets, ship.targetId, ship.centralId,
								timeLeft, timestep, track))
							{
								ColonyScanParams params;
								params.maxT = timeLeft;
								params.minT = 20.0;
								params.refVel = ship.vel;
								const sf::Vector2f r1 = ship.pos - sf::Vector2f(
									static_cast<float>(track.centralX), static_cast<float>(track.centralY));
								ColonyPlan plan = colonyScanTransfer(planets, track, r1, params);
								if (plan.valid)
								{
									ship.arrivalTime = curr_time + plan.tof;
									ship.nextGuidanceTime = curr_time + colonyGuidanceInterval;
									colonySetSteeringToward(ship.vel, plan.desiredInertial, colonyGuidanceInterval, ship.steerAccel);
									guided = true;
								}
							}
						}
						if (!guided)
						{
							ship.directMode = true;
							ship.centralId = -1;
							ship.nextGuidanceTime = curr_time;
						}
					}
				}
			}
		}

		// Apply gentle steering thrust (can change energy, unlike the old
		// speed-preserving turn), then gravity from all planets.
		if (ship.guiding || ship.directMode)
		{
			ship.vel.x += ship.steerAccel.x * dt;
			ship.vel.y += ship.steerAccel.y * dt;
		}
		const sf::Vector2f prevPos = ship.pos;
		for (const auto& planet : planets)
		{
			const double dx = (double)planet.getPosition().x - ship.pos.x;
			const double dy = (double)planet.getPosition().y - ship.pos.y;
			const double dist2 = std::max(dx * dx + dy * dy, 0.01);
			const double dist = std::sqrt(dist2);
			const double factor = G * planet.getMass() / (dist2 * dist);
			ship.vel.x += (float)(dx * factor * dt);
			ship.vel.y += (float)(dy * factor * dt);
		}
		ship.pos.x += ship.vel.x * (float)dt;
		ship.pos.y += ship.vel.y * (float)dt;

		if (iteration % 3 == 0)
			addParticle(ship.pos, ship.vel * 0.1f, 1.0, 250.0, 900.0);

		bool done = false;
		const bool departed = (curr_time - ship.launchedAt) > 500.0;
		const double segX = ship.pos.x - prevPos.x;
		const double segY = ship.pos.y - prevPos.y;
		const double segLen2 = segX * segX + segY * segY;
		for (auto& planet : planets)
		{
			const double px = planet.getPosition().x;
			const double py = planet.getPosition().y;
			const double hitR = planet.getRadius() + 2.0;
			// Swept point-to-segment check so high timesteps cannot tunnel
			// through small targets.
			double tSeg = 0.0;
			if (segLen2 > 1e-12)
			{
				tSeg = ((px - prevPos.x) * segX + (py - prevPos.y) * segY) / segLen2;
				tSeg = std::clamp(tSeg, 0.0, 1.0);
			}
			const double cx = prevPos.x + segX * tSeg;
			const double cy = prevPos.y + segY * tSeg;
			const double dx = px - cx;
			const double dy = py - cy;
			if (dx * dx + dy * dy >= hitR * hitR) continue;
			if (!departed && planet.getId() == ship.sourceId) continue;

			const BodyType planetType = planet.getType();
			const bool colonizable =
				(planetType == ROCKY || planetType == TERRESTRIAL) && !planet.isCloud() &&
				static_cast<int>(planet.getLife().getTypeEnum()) < 4;
			if (colonizable)
			{
				planet.colonize(ship.civId, ship.color, ship.civDesc, ship.civName);
				// A global civ that reaches another world becomes interplanetary.
				if (Planet* src = findPlanetPtr(ship.sourceId))
				{
					if (src->getLife().getTypeEnum() == INTELLIGENT_GLOBAL)
						src->setLifeLevel(INTELLIGENT_INTERPLANETARY);
				}
			}
			else
			{
				addExplosion(ship.pos, 12, ship.vel, 16);
			}
			done = true;
			break;
		}

		// Ships that reach nothing within the extended transfer window explode.
		if (!done && curr_time - ship.launchedAt > colonyShipTimeout)
		{
			addExplosion(ship.pos, 8, ship.vel, 12);
			done = true;
		}
		if (!done && bound.isActive() && bound.isOutside(ship.pos)) done = true;

		if (done)
		{
			colony_ships[i] = std::move(colony_ships.back());
			colony_ships.pop_back();
		}
		else
		{
			++i;
		}
	}
}

void Space::drawColonyShips(sf::RenderTarget& window, float zoom)
{
	for (const auto& ship : colony_ships)
	{
		const float len = std::max(1.2f, 3.0f * zoom);
		const float wid = len * 0.4f;
		sf::ConvexShape hull(3);
		hull.setPoint(0, sf::Vector2f(len, 0));
		hull.setPoint(1, sf::Vector2f(-len * 0.6f, -wid));
		hull.setPoint(2, sf::Vector2f(-len * 0.6f, wid));
		hull.setPosition(ship.pos);
		hull.setRotation((float)(std::atan2(ship.vel.y, ship.vel.x) * 57.29578));
		hull.setFillColor(ship.color);
		window.draw(hull);
	}
}

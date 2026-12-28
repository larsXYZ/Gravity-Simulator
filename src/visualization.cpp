#include "visualization.h"
#include "space.h"
#include "diagnostics.h"
#include "orbit_path.h"
#include "roche_limit.h"
#include "ribbon.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <deque>
#include <iomanip>
#include <sstream>
#include <unordered_set>

namespace
{
	// Unified layer indicator panel: one compact white box listing every active
	// layer title on its own tight line, sized to fit the longest title and
	// anchored to the bottom-right icon cluster via LayerContext insets.
	constexpr float kIndicatorTextSize = 11.0f;
	constexpr float kIndicatorLineHeight = 14.0f;
	constexpr float kIndicatorPadding = 6.0f;
	constexpr int kRefreshStrideFrames = 3; // Rebuild field meshes at most every 3 frames while running.

	// --- gravity vector field tuning ----------------------------------------
	// Arrow grid resolution follows the shared visualization density setting
	// (LayerContext::gridSize(), ~33x25 arrows at 800x600 at the default density).
	// Arrow geometry in screen pixels (constant on-screen size regardless of zoom).
	// Total arrow length is varied slightly by log10(|g|) between min and max.
	constexpr float kGravityVectorMinLengthPx = 5.0f;
	constexpr float kGravityVectorMaxLengthPx = 10.0f;
	constexpr float kGravityVectorHeadLengthPx = 3.0f;
	constexpr float kGravityVectorHeadHalfWidthPx = 1.8f;
	constexpr sf::Uint8 kGravityVectorAlpha = 215;

	// Direction -> hue color wheel (0..1 hue, saturation, value, alpha).
	sf::Color hsvColor(float h, float s, float v, sf::Uint8 alpha)
	{
		h -= std::floor(h);
		const float h6 = h * 6.0f;
		const int sector = static_cast<int>(h6) % 6;
		const float f = h6 - std::floor(h6);
		const float p = v * (1.0f - s);
		const float q = v * (1.0f - s * f);
		const float t = v * (1.0f - s * (1.0f - f));
		float r = 0.0f, g = 0.0f, b = 0.0f;
		switch (sector)
		{
		case 0: r = v; g = t; b = p; break;
		case 1: r = q; g = v; b = p; break;
		case 2: r = p; g = v; b = t; break;
		case 3: r = p; g = q; b = v; break;
		case 4: r = t; g = p; b = v; break;
		default: r = v; g = p; b = q; break;
		}
		return sf::Color(
			static_cast<sf::Uint8>(r * 255.0f),
			static_cast<sf::Uint8>(g * 255.0f),
			static_cast<sf::Uint8>(b * 255.0f),
			alpha);
	}

	sf::Color gravityDirectionColor(float ux, float uy)
	{
		constexpr float kTwoPi = 6.28318530717958647692f;
		float hue = std::atan2(uy, ux) / kTwoPi;
		if (hue < 0.0f) hue += 1.0f;
		return hsvColor(hue, 0.78f, 1.0f, kGravityVectorAlpha);
	}

	// --- small drawing / formatting helpers ---------------------------------

	struct ColorStop
	{
		float t;
		sf::Color color;
	};

	sf::Color sampleGradient(const std::vector<ColorStop>& stops, float t)
	{
		t = std::clamp(t, 0.0f, 1.0f);
		if (stops.empty()) return sf::Color::White;
		if (t <= stops.front().t) return stops.front().color;
		if (t >= stops.back().t) return stops.back().color;
		for (size_t i = 1; i < stops.size(); ++i)
		{
			if (t <= stops[i].t)
			{
				const ColorStop& a = stops[i - 1];
				const ColorStop& b = stops[i];
				const float span = b.t - a.t;
				const float f = span > 0.0f ? (t - a.t) / span : 0.0f;
				auto lerpChannel = [f](sf::Uint8 x, sf::Uint8 y)
				{
					return static_cast<sf::Uint8>(std::lround(static_cast<float>(x) + (static_cast<float>(y) - x) * f));
				};
				return sf::Color(
					lerpChannel(a.color.r, b.color.r),
					lerpChannel(a.color.g, b.color.g),
					lerpChannel(a.color.b, b.color.b),
					255);
			}
		}
		return stops.back().color;
	}

	const sf::Color kIndicatorTextColor(0, 0, 0, 255);

	inline void hashMix(std::size_t& h, std::uint64_t v)
	{
		h ^= static_cast<std::size_t>(v) + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2);
	}

	inline std::uint64_t doubleBits(double v)
	{
		std::uint64_t b = 0;
		std::memcpy(&b, &v, sizeof(b));
		return b;
	}

	// --- gravity potential gradient -----------------------------------------

	const std::vector<ColorStop>& gravityStops()
	{
		static const std::vector<ColorStop> stops = {
			{ 0.00f, sf::Color(10, 14, 48) },    // weak potential: deep indigo
			{ 0.25f, sf::Color(28, 60, 140) },   // blue
			{ 0.50f, sf::Color(20, 140, 170) },  // teal
			{ 0.75f, sf::Color(110, 205, 100) }, // green
			{ 1.00f, sf::Color(255, 238, 140) }, // deep well: pale yellow
		};
		return stops;
	}

	// --- steady-state temperature gradient (log scale 20 K .. 50,000 K) ----

	constexpr double kTempMinK = 20.0;
	constexpr double kTempMaxK = 50000.0;
	// Habitable band endpoints shared with the goldilocks zone / HZ rings:
	// outer_goldi_temp = 223.15 K (cold edge), inner_goldi_temp = 323.15 K (warm edge).
	constexpr double kHabitableColdK = outer_goldi_temp;
	constexpr double kHabitableWarmK = inner_goldi_temp;

	float temperatureToNormalized(double kelvin)
	{
		if (!(kelvin > 0.0)) return 0.0f;
		const double lo = std::log10(kTempMinK);
		const double hi = std::log10(kTempMaxK);
		return static_cast<float>(std::clamp((std::log10(kelvin) - lo) / (hi - lo), 0.0, 1.0));
	}

	const std::vector<ColorStop>& temperatureStops()
	{
		static const std::vector<ColorStop> stops = []()
		{
			const std::pair<double, sf::Color> kelvinStops[] = {
				{ kTempMinK,        sf::Color(8, 10, 34) },      // 20 K: deep navy
				{ 45.0,             sf::Color(18, 36, 96) },     // cold blue
				{ 90.0,             sf::Color(28, 86, 168) },    // blue
				{ 160.0,            sf::Color(36, 150, 200) },   // cyan-blue
				{ 195.0,            sf::Color(46, 205, 170) },   // cyan-green (below cold edge)
				{ kHabitableColdK,  sf::Color(70, 228, 100) },   // habitable edge (223.15 K)
				{ 298.0,            sf::Color(160, 255, 90) },   // habitable core (bright lime)
				{ kHabitableWarmK,  sf::Color(245, 235, 90) },   // habitable edge (yellow)
				{ 450.0,            sf::Color(255, 165, 50) },   // orange
				{ 800.0,            sf::Color(245, 90, 40) },    // red-orange
				{ 1600.0,           sf::Color(225, 45, 90) },    // hot red
				{ 5000.0,           sf::Color(205, 90, 230) },   // magenta
				{ 15000.0,          sf::Color(225, 170, 255) },  // violet-white
				{ kTempMaxK,        sf::Color(255, 250, 255) },  // white-hot
			};
			std::vector<ColorStop> out;
			out.reserve(std::size(kelvinStops));
			for (const auto& [kelvin, color] : kelvinStops)
				out.push_back({ temperatureToNormalized(kelvin), color });
			return out;
		}();
		return stops;
	}

	// --- layer: gravity potential heatmap -----------------------------------

	class GravityPotentialLayer final : public HeatmapFieldLayer
	{
	public:
		const char* id() const override { return "layer_gravity"; }
		const char* displayName() const override { return "Gravity Potential"; }
		bool isEnabled(const SimConfig& c) const override { return c.layer_gravity; }
		void setEnabled(SimConfig& c, bool e) const override { c.layer_gravity = e; }


	protected:
		bool computeSamples(const LayerContext& ctx, int cols, int rows,
			const sf::FloatRect& worldBounds, std::vector<float>& outRaw) override
		{
			struct MassSource { double x, y, gMass, softening; };
			std::vector<MassSource> sources;
			const auto& planets = ctx.space.getPlanets();
			sources.reserve(planets.size());
			for (const auto& p : planets)
			{
				const double mass = p.getMass();
				if (!(mass > 0.0)) continue;
				const sf::Vector2f pos = p.getPosition();
				sources.push_back({
					pos.x, pos.y,
					G * mass,
					std::max(p.getRadius(), 1.0)
				});
			}
			if (sources.empty()) return false;

			const int stride = cols + 1;
			for (int gy = 0; gy <= rows; ++gy)
			{
				const double wy = worldBounds.top + static_cast<double>(worldBounds.height) * gy / rows;
				for (int gx = 0; gx <= cols; ++gx)
				{
					const double wx = worldBounds.left + static_cast<double>(worldBounds.width) * gx / cols;
					double psi = 0.0;
					for (const auto& s : sources)
					{
						const double dx = wx - s.x;
						const double dy = wy - s.y;
						const double d = std::max(std::sqrt(dx * dx + dy * dy), s.softening);
						psi += s.gMass / d;
					}
					outRaw[static_cast<size_t>(gy) * stride + gx] =
						psi > 1e-30 ? static_cast<float>(std::log10(psi)) : -12.0f;
				}
			}
			return true;
		}

		void computeRange(const std::vector<float>& raw) override
		{
			float lo = raw.front();
			float hi = raw.front();
			for (const float v : raw)
			{
				lo = std::min(lo, v);
				hi = std::max(hi, v);
			}
			// Keep a minimum dynamic range so a nearly uniform field does not
			// amplify numerical noise into full-contrast bands.
			constexpr float kMinSpan = 0.5f;
			if (hi - lo < kMinSpan)
			{
				const float mid = 0.5f * (lo + hi);
				lo = mid - 0.5f * kMinSpan;
				hi = mid + 0.5f * kMinSpan;
			}
			rangeLo_ = lo;
			rangeHi_ = hi;
		}

		float normalize(float rawValue) const override
		{
			const float span = rangeHi_ - rangeLo_;
			return span > 1e-6f ? (rawValue - rangeLo_) / span : 0.0f;
		}

		sf::Color colorForNormalized(float t) const override
		{
			return sampleGradient(gravityStops(), t);
		}
	};

	// --- shared spatial heat sampling ---------------------------------------

	struct HeatSource { double x, y, energy, radius; };

	// Collect heat-emitting bodies with their per-second thermal output. Shared
	// by the temperature and habitability field layers so both see the same
	// emitters and energies. The radius is kept so field sampling can clamp the
	// distance to the emitter's surface: inside a body the field stays at the
	// surface value instead of spiking at d=1, keeping the field continuous
	// across the body's silhouette (no single-sample transparent/hot blink when
	// a grid point crosses a small world).
	std::vector<HeatSource> gatherHeatSources(const Space& space)
	{
		std::vector<HeatSource> sources;
		const auto& planets = space.getPlanets();
		sources.reserve(planets.size());
		for (const auto& p : planets)
		{
			if (!p.emitsHeat()) continue;
			const double e = p.giveThermalEnergy(1);
			if (!(e > 0.0)) continue;
			const sf::Vector2f pos = p.getPosition();
			sources.push_back({ pos.x, pos.y, e, std::max(p.getRadius(), 1.0) });
		}
		return sources;
	}

	// --- layer: steady-state temperature heatmap ----------------------------

	class TemperatureLayer final : public HeatmapFieldLayer
	{
	public:
		const char* id() const override { return "layer_temp"; }
		const char* displayName() const override { return "Temperature"; }
		bool isEnabled(const SimConfig& c) const override { return c.layer_temperature; }
		void setEnabled(SimConfig& c, bool e) const override { c.layer_temperature = e; }


	protected:
		bool computeSamples(const LayerContext& ctx, int cols, int rows,
			const sf::FloatRect& worldBounds, std::vector<float>& outRaw) override
		{
			const std::vector<HeatSource> sources = gatherHeatSources(ctx.space);
			if (sources.empty()) return false;

			// Sim heat transport: absorbed flux at distance d is
			// tempConstTwo * E / max(d, 1); linear cooling is SBconst * T,
			// so the steady-state ambient temperature is
			// T_eq(x) = (tempConstTwo / SBconst) * sum_j E_j / max(dist(x, j), r_j, 1).
			// Clamping the distance to the emitter radius keeps the field continuous
			// at its surface (no d=1 hot spike for sample points inside a body).
			// (Atmosphere greenhouse and body self-heating are per-body terms and
			// intentionally not part of this ambient spatial field.)
			const double fluxToTemp = tempConstTwo / SBconst;
			const int stride = cols + 1;
			for (int gy = 0; gy <= rows; ++gy)
			{
				const double wy = worldBounds.top + static_cast<double>(worldBounds.height) * gy / rows;
				for (int gx = 0; gx <= cols; ++gx)
				{
					const double wx = worldBounds.left + static_cast<double>(worldBounds.width) * gx / cols;
					double flux = 0.0;
					for (const auto& s : sources)
					{
						const double dx = wx - s.x;
						const double dy = wy - s.y;
						const double d = std::max(std::max(std::sqrt(dx * dx + dy * dy), s.radius), 1.0);
						flux += s.energy / d;
					}
					const double kelvin = fluxToTemp * flux;
					outRaw[static_cast<size_t>(gy) * stride + gx] =
						kelvin > 1e-6 ? static_cast<float>(std::log10(kelvin)) : -6.0f;
				}
			}
			return true;
		}

		void computeRange(const std::vector<float>& raw) override
		{
			(void)raw;
			rangeLo_ = static_cast<float>(std::log10(kTempMinK));
			rangeHi_ = static_cast<float>(std::log10(kTempMaxK));
		}

		float normalize(float rawValue) const override
		{
			return std::clamp((rawValue - rangeLo_) / (rangeHi_ - rangeLo_), 0.0f, 1.0f);
		}

		sf::Color colorForNormalized(float t) const override
		{
			return sampleGradient(temperatureStops(), t);
		}

		// Slightly more transparent than the gravity field so the bright warm
		// band does not overwhelm the planets and star sprites drawn on top.
		sf::Uint8 fieldAlpha() const override { return 135; }
	};

	// --- layer: habitability heatmap ----------------------------------------
	//
	// Spatial field showing the UNION of possible habitability at each point of
	// the simulation area for a hypothetical TERRESTRIAL planet over every
	// attainable atmosphere A in [0, maxAtmo] (0..600 kPa):
	//   T_eq(x) = ambient equilibrium temperature (same model as TemperatureLayer)
	//   T_body(x, A) = T_eq(x) * (1 + greenHouseEffectMult * A)  (game's greenhouse model)
	//   supportedBiomass(A) = 100000 / (1 + LIFE_PREFERRED_TEMP_MULTIPLIER*(T_body-298)^2
	//                                       + LIFE_PREFERRED_ATMO_MULTIPLIER*(A-300)^2) - 5000
	// A region counts as habitable if ANY atmosphere would support life there, so
	// at each point we take max_{A in [0, maxAtmo]} supportedBiomass(A) (clamped >= 0,
	// normalized by 95000). The denominator is a convex quadratic in A, so the
	// maximizing atmosphere is found analytically and clamped to the valid range:
	//   a = T_eq * greenHouseEffectMult, b = T_eq - 298
	//   A* = clamp((M_atmo*300 - M_temp*a*b) / (M_temp*a^2 + M_atmo), 0, maxAtmo)
	// This is O(1) per sample after the flux sum and exact (no atmosphere sampling loop).
	// The resulting normalized biomass is strongly peaked near T_eq ~ 240 K (where
	// greenhouse warming with A = 300 reaches 298 K) with a long, low-biomass
	// fringe; normalize() applies a log compression so that whole possible region
	// is visible (transparent = uninhabitable, translucent orange/yellow fringe,
	// greener/brighter = strongly habitable).

	const std::vector<ColorStop>& habitabilityStops()
	{
		static const std::vector<ColorStop> stops = {
			{ 0.00f, sf::Color(120, 20, 24) },   // uninhabitable: dark red
			{ 0.25f, sf::Color(200, 60, 30) },   // red-orange
			{ 0.50f, sf::Color(235, 140, 35) },  // orange
			{ 0.72f, sf::Color(235, 215, 65) },  // yellow
			{ 0.88f, sf::Color(130, 225, 75) },  // yellow-green
			{ 1.00f, sf::Color(40, 240, 95) },   // highly habitable: bright green
		};
		return stops;
	}

	class HabitabilityLayer final : public HeatmapFieldLayer
	{
	public:
		const char* id() const override { return "layer_habitability"; }
		const char* displayName() const override { return "Habitability"; }
		bool isEnabled(const SimConfig& c) const override { return c.layer_habitability; }
		void setEnabled(SimConfig& c, bool e) const override { c.layer_habitability = e; }


	protected:
		bool computeSamples(const LayerContext& ctx, int cols, int rows,
			const sf::FloatRect& worldBounds, std::vector<float>& outRaw) override
		{
			const std::vector<HeatSource> sources = gatherHeatSources(ctx.space);
			if (sources.empty()) return false;

			const double fluxToTemp = tempConstTwo / SBconst;
			const double preferredTemp = static_cast<double>(LIFE_PREFERRED_TEMP);
			const double preferredAtmo = static_cast<double>(LIFE_PREFERRED_ATMO);
			const double maxAtmoD = static_cast<double>(maxAtmo);
			const double tempMult = LIFE_PREFERRED_TEMP_MULTIPLIER;
			const double atmoMult = LIFE_PREFERRED_ATMO_MULTIPLIER;
			const double greenhouse = greenHouseEffectMult;
			constexpr double kMaxSupportedBiomass = 100000.0;
			constexpr double kBiomassFloor = 5000.0;
			constexpr double kBiomassNorm = kMaxSupportedBiomass - kBiomassFloor; // 95000

			const int stride = cols + 1;
			for (int gy = 0; gy <= rows; ++gy)
			{
				const double wy = worldBounds.top + static_cast<double>(worldBounds.height) * gy / rows;
				for (int gx = 0; gx <= cols; ++gx)
				{
					const double wx = worldBounds.left + static_cast<double>(worldBounds.width) * gx / cols;
					double flux = 0.0;
					for (const auto& s : sources)
					{
						const double dx = wx - s.x;
						const double dy = wy - s.y;
						// Same surface-clamped distance as the Temperature layer: inside a
						// body the ambient field stays at its surface value instead of
						// jumping at d=1 and making a grid point blink transparent/habitable.
						const double d = std::max(std::max(std::sqrt(dx * dx + dy * dy), s.radius), 1.0);
						flux += s.energy / d;
					}
					const double tEq = fluxToTemp * flux;
					double normalized = 0.0;
					// Any T_eq beyond ~1e5 K is hopelessly uninhabitable; cap to keep
					// the analytic quadratic well-conditioned (and avoid overflow).
					if (std::isfinite(tEq) && tEq >= 0.0 && tEq <= 1.0e5)
					{
						// Minimize the biomass denominator over atmosphere A in [0, maxAtmo]:
						//   a = T_eq * greenhouse, b = T_eq - preferredTemp
						//   d/dA [tempMult*(b + a*A)^2 + atmoMult*(A - preferredAtmo)^2] = 0
						//   => A* = (atmoMult*preferredAtmo - tempMult*a*b)
						//           / (tempMult*a^2 + atmoMult)
						const double a = tEq * greenhouse;
						const double b = tEq - preferredTemp;
						const double denomA = tempMult * a * a + atmoMult;
						double bestAtmo = denomA > 0.0
							? (atmoMult * preferredAtmo - tempMult * a * b) / denomA
							: preferredAtmo;
						bestAtmo = std::clamp(bestAtmo, 0.0, maxAtmoD);
						const double tBody = tEq * (1.0 + greenhouse * bestAtmo);
						const double dt = tBody - preferredTemp;
						const double da = bestAtmo - preferredAtmo;
						const double denominator =
							1.0 + tempMult * dt * dt + atmoMult * da * da;
						if (std::isfinite(denominator) && denominator > 0.0)
						{
							double biomass = kMaxSupportedBiomass / denominator - kBiomassFloor;
							if (biomass < 0.0 || !std::isfinite(biomass)) biomass = 0.0;
							normalized = std::clamp(biomass / kBiomassNorm, 0.0, 1.0);
						}
					}
					outRaw[static_cast<size_t>(gy) * stride + gx] = static_cast<float>(normalized);
				}
			}
			return true;
		}

		void computeRange(const std::vector<float>& raw) override
		{
			(void)raw;
			rangeLo_ = 0.0f;
			rangeHi_ = 1.0f;
		}

		float normalize(float rawValue) const override
		{
			// Log-compress normalized biomass: the atmosphere-union envelope has a
			// sharp peak at the ideal T_eq and a wide low-biomass fringe, and a
			// linear mapping would hide that fringe as flat dark red. log10(1 + 999n)/3
			// maps 0 -> 0 (uninhabitable), small positive -> visible orange/yellow,
			// 1 -> 1, preserving the red/orange/yellow/green gradient's meaning.
			const float n = std::clamp(rawValue, 0.0f, 1.0f);
			if (n <= 0.0f) return 0.0f;
			return std::clamp(std::log10(1.0f + 999.0f * n) / 3.0f, 0.0f, 1.0f);
		}

		sf::Color colorForNormalized(float t) const override
		{
			sf::Color c = sampleGradient(habitabilityStops(), t);
			// Inhospitable regions are transparent; only the relevant habitable
			// fringe/core is drawn, fading in smoothly to translucent green.
			const float fade = std::clamp((t - 0.08f) / 0.52f, 0.0f, 1.0f);
			const float smooth = fade * fade * (3.0f - 2.0f * fade);
			c.a = static_cast<sf::Uint8>(std::lround(155.0f * smooth));
			return c;
		}

		sf::Uint8 fieldAlpha() const override { return 140; }
		bool usesOwnColorAlpha() const override { return true; }
	};

	// --- layer: gravity acceleration vector arrows --------------------------

	// Draws a dense field of small arrows showing the direction a test body
	// would accelerate ("fall") at each point of the visible view:
	//   g(x) = sum_j G * m_j * (p_j - x) / max(|p_j - x|, softening_j)^3
	// Sampling is cached in world space and only rebuilt when the view changes
	// (immediately, even while paused) or when body motion/structure changes
	// (throttled to every kRefreshStrideFrames frames while running).
	class GravityVectorsLayer final : public IVisualizationLayer
	{
	public:
		const char* id() const override { return "layer_gravity_vectors"; }
		const char* displayName() const override { return "Gravity Vectors"; }
		bool isEnabled(const SimConfig& c) const override { return c.layer_gravity_vectors; }
		void setEnabled(SimConfig& c, bool e) const override { c.layer_gravity_vectors = e; }


		void update(const LayerContext& ctx) override
		{
			if (!isEnabled(ctx.space.config))
			{
				cacheValid_ = false;
				framesSinceRebuild_ = 0;
				return;
			}

			++framesSinceRebuild_;

			const auto& planets = ctx.space.getPlanets();
			const sf::Vector2f center = ctx.worldView.getCenter();
			const sf::Vector2f size = ctx.worldView.getSize();

			// Grid size from the shared visualization density setting (also catches
			// window resizes and slider changes via the cached cols/rows comparison).
			const VizGridSize grid = ctx.gridSize();
			const int cols = grid.cols;
			const int rows = grid.rows;

			// Structure key: body set / ids / masses / radii.
			std::size_t structHash = 1469598103934665603ull;
			// Dynamics key: positions.
			std::size_t dynamicsHash = 1469598103934665603ull;
			hashMix(structHash, planets.size());
			hashMix(dynamicsHash, planets.size());
			for (const auto& p : planets)
			{
				hashMix(structHash, static_cast<std::uint64_t>(p.getId()));
				hashMix(structHash, doubleBits(p.getMass()));
				hashMix(structHash, doubleBits(p.getRadius()));

				const sf::Vector2f pos = p.getPosition();
				hashMix(dynamicsHash, doubleBits(pos.x));
				hashMix(dynamicsHash, doubleBits(pos.y));
			}

			const bool firstOrWasInvalid = !cacheValid_;
			const bool viewChanged = center != cachedCenter_ || size != cachedSize_;
			const bool gridChanged = cols != cachedCols_ || rows != cachedRows_;
			const bool structureChanged = structHash != cachedStructHash_;
			const bool dynamicsChanged = dynamicsHash != cachedDynamicsHash_;

			if (!firstOrWasInvalid && !viewChanged && !gridChanged && !structureChanged)
			{
				if (!dynamicsChanged) return; // Nothing moved: keep cached mesh (works while paused).
				if (framesSinceRebuild_ < kRefreshStrideFrames) return; // Throttle rebuilds while running.
			}

			rebuild(ctx, center, size, cols, rows, structHash, dynamicsHash);
		}

		// Drawn on the window after bloom/discs so arrows stay crisp and visible
		// over planet sprites (window is in world view here).
		void drawOverlay(const LayerContext& ctx) override
		{
			if (!isEnabled(ctx.space.config) || !cacheValid_ || mesh_.getVertexCount() == 0)
				return;
			ctx.window.draw(mesh_);
		}

	private:
		struct MassSource { double x, y, gMass, radius, softening; };
		struct ArrowSample { float x, y, ux, uy, logMag; };

		void rebuild(const LayerContext& ctx, const sf::Vector2f& center, const sf::Vector2f& size,
			int cols, int rows, std::size_t structHash, std::size_t dynamicsHash)
		{
			cacheValid_ = true;
			framesSinceRebuild_ = 0;
			cachedCenter_ = center;
			cachedSize_ = size;
			cachedCols_ = cols;
			cachedRows_ = rows;
			cachedStructHash_ = structHash;
			cachedDynamicsHash_ = dynamicsHash;

			mesh_.clear();
			if (!(size.x > 0.0f) || !(size.y > 0.0f)) return;

			std::vector<MassSource> sources;
			const auto& planets = ctx.space.getPlanets();
			sources.reserve(planets.size());
			for (const auto& p : planets)
			{
				const double mass = p.getMass();
				if (!(mass > 0.0)) continue;
				const sf::Vector2f pos = p.getPosition();
				const double radius = p.getRadius();
				sources.push_back({
					pos.x, pos.y,
					G * mass,
					radius,
					std::max(radius, 1.0)
				});
			}
			if (sources.empty()) return; // No bodies: nothing to draw.

			const float worldLeft = center.x - size.x * 0.5f;
			const float worldTop = center.y - size.y * 0.5f;
			const float dx = size.x / static_cast<float>(cols);
			const float dy = size.y / static_cast<float>(rows);

			std::vector<ArrowSample> arrows;
			arrows.reserve(static_cast<size_t>(cols) * static_cast<size_t>(rows));

			for (int gy = 0; gy < rows; ++gy)
			{
				const double wy = static_cast<double>(worldTop) + (gy + 0.5) * static_cast<double>(dy);
				for (int gx = 0; gx < cols; ++gx)
				{
					const double wx = static_cast<double>(worldLeft) + (gx + 0.5) * static_cast<double>(dx);

					bool insideBody = false;
					for (const auto& s : sources)
					{
						const double sx = wx - s.x;
						const double sy = wy - s.y;
						if (sx * sx + sy * sy < s.radius * s.radius)
						{
							insideBody = true;
							break;
						}
					}
					if (insideBody) continue; // Skip points inside bodies so sprites stay readable.

					double ax = 0.0, ay = 0.0;
					for (const auto& s : sources)
					{
						const double rx = s.x - wx; // Acceleration points toward the mass.
						const double ry = s.y - wy;
						const double dist = std::sqrt(rx * rx + ry * ry);
						const double d = std::max(dist, s.softening);
						const double invD3 = s.gMass / (d * d * d);
						ax += rx * invD3;
						ay += ry * invD3;
					}
					const double mag = std::sqrt(ax * ax + ay * ay);
					if (!(mag > 0.0) || !std::isfinite(mag)) continue;

					arrows.push_back({
						static_cast<float>(wx),
						static_cast<float>(wy),
						static_cast<float>(ax / mag),
						static_cast<float>(ay / mag),
						static_cast<float>(std::log10(mag))
					});
				}
			}
			if (arrows.empty()) return;

			// Log-magnitude range used to modulate arrow length slightly.
			float lo = arrows.front().logMag;
			float hi = arrows.front().logMag;
			for (const auto& a : arrows)
			{
				lo = std::min(lo, a.logMag);
				hi = std::max(hi, a.logMag);
			}
			constexpr float kMinLogSpan = 1.0f; // Keep uniform fields from amplifying noise.
			if (hi - lo < kMinLogSpan)
			{
				const float mid = 0.5f * (lo + hi);
				lo = mid - 0.5f * kMinLogSpan;
				hi = mid + 0.5f * kMinLogSpan;
			}

			// World units per screen pixel so arrows keep a constant small size.
			const float worldPerPixel = size.x / static_cast<float>(std::max(ctx.screenWidth, 1u));

			mesh_ = sf::VertexArray(sf::PrimitiveType::Lines, arrows.size() * 6);
			size_t vi = 0;
			for (const auto& a : arrows)
			{
				const float t = std::clamp((a.logMag - lo) / (hi - lo), 0.0f, 1.0f);
				const float lenPx = kGravityVectorMinLengthPx
					+ (kGravityVectorMaxLengthPx - kGravityVectorMinLengthPx) * t;
				const float halfLen = 0.5f * lenPx * worldPerPixel;
				const float headLen = kGravityVectorHeadLengthPx * worldPerPixel;
				const float headHalfW = kGravityVectorHeadHalfWidthPx * worldPerPixel;

				const sf::Vector2f dir(a.ux, a.uy);
				const sf::Vector2f origin(a.x, a.y);
				const sf::Vector2f tip = origin + dir * halfLen;
				const sf::Vector2f tail = origin - dir * halfLen;
				const sf::Vector2f back = tip - dir * headLen;
				const sf::Vector2f perp(-dir.y, dir.x);
				const sf::Vector2f wing1 = back + perp * headHalfW;
				const sf::Vector2f wing2 = back - perp * headHalfW;

				const sf::Color arrowColor = gravityDirectionColor(a.ux, a.uy);
				mesh_[vi++] = sf::Vertex(tail, arrowColor);
				mesh_[vi++] = sf::Vertex(tip, arrowColor);
				mesh_[vi++] = sf::Vertex(tip, arrowColor);
				mesh_[vi++] = sf::Vertex(wing1, arrowColor);
				mesh_[vi++] = sf::Vertex(tip, arrowColor);
				mesh_[vi++] = sf::Vertex(wing2, arrowColor);
			}
		}

		sf::VertexArray mesh_{ sf::PrimitiveType::Lines };
		bool cacheValid_{ false };
		sf::Vector2f cachedCenter_{};
		sf::Vector2f cachedSize_{};
		int cachedCols_{ 0 };
		int cachedRows_{ 0 };
		std::size_t cachedStructHash_{ 0 };
		std::size_t cachedDynamicsHash_{ 0 };
		int framesSinceRebuild_{ 0 };
	};

	// --- layer: life drawing (rings, civ connections) -----------------------

	class LifeDrawingLayer final : public IVisualizationLayer
	{
	public:
		const char* id() const override { return "layer_life"; }
		const char* displayName() const override { return "Life"; }
		bool isEnabled(const SimConfig& c) const override { return c.layer_life; }
		void setEnabled(SimConfig& c, bool e) const override { c.layer_life = e; }

		void update(const LayerContext&) override {}

		void drawOverlay(const LayerContext& ctx) override
		{
			const auto& planets = ctx.space.getPlanets();
			// Life rings for every living world (same visuals the info panel uses).
			for (const auto& p : planets)
				ctx.space.drawLifeVisuals(ctx.window, p);

			// One connection MST per civilization (interplanetary stage and up).
			std::unordered_set<int> drawnCivs;
			for (const auto& p : planets)
			{
				if (p.getLife().getTypeEnum() < 6) continue;
				const int civId = p.getLife().getId();
				if (drawnCivs.insert(civId).second)
					ctx.space.drawCivConnections(ctx.window, p, false);
			}
		}

	};

	// --- layer: all-body trails ---------------------------------------------
	//
	// Keeps a separate per-body world-space polyline for every body currently
	// in the scene. Points are appended at a fixed angular step around each
	// body's strongest attractor (~1 degree per segment), so long orbital
	// histories stay smooth regardless of orbit size or timestep; nothing is
	// appended while paused. Histories are seeded from the body's current
	// position, pruned when ids disappear, and discarded when
	// Space::getSimEpoch() changes (reset/load).
	class TrailsLayer final : public IVisualizationLayer
	{
	public:
		const char* id() const override { return "layer_trails"; }
		const char* displayName() const override { return "Trails"; }
		bool isEnabled(const SimConfig& c) const override { return c.layer_trails; }
		void setEnabled(SimConfig& c, bool e) const override { c.layer_trails = e; }

		// The body in Object Info has a cyan trail of its last updates, whether the layer is on or not.
		bool isVisible(const LayerContext& ctx) const override
		{
			return isEnabled(ctx.space.config) || ctx.space.getObjectInfo().is_active();
		}

		void update(const LayerContext& ctx) override
		{
			const int epoch = ctx.space.getSimEpoch();
			if (epoch != epoch_)
			{
				clearAll();
				epoch_ = epoch;
				lastIteration_ = -1;
			}
			// Iteration counter went backwards without an epoch bump: restart.
			if (lastIteration_ >= 0 && ctx.iteration < lastIteration_)
			{
				clearAll();
				lastIteration_ = -1;
			}
			updateSelected(ctx);

			if (!isEnabled(ctx.space.config))
			{
				dirty_ = dirty_ || !trails_.empty();
				trails_.clear();
				lastIteration_ = -1;
				return;
			}

			const auto& planets = ctx.space.getPlanets();
			// Drop histories for bodies that were destroyed/merged/removed.
			if (!trails_.empty())
			{
				std::unordered_set<int> alive;
				alive.reserve(planets.size() * 2 + 1);
				for (const auto& p : planets) alive.insert(p.getId());
				for (auto it = trails_.begin(); it != trails_.end(); )
				{
					if (!alive.count(it->first))
					{
						it = trails_.erase(it);
						dirty_ = true;
					}
					else ++it;
				}
			}

			// Seed bodies seen for the first time with one point (no line yet).
			for (const auto& p : planets)
			{
				auto it = trails_.find(p.getId());
				if (it == trails_.end())
				{
					BodyTrail t;
					t.color = trailColorForBody(p);
					t.points.push_back(p.getPosition());
					t.lastPoint = p.getPosition();
					trails_.emplace(p.getId(), std::move(t));
					dirty_ = true;
				}
				else if (it->second.points.empty())
				{
					it->second.points.push_back(p.getPosition());
					it->second.lastPoint = p.getPosition();
					it->second.color = trailColorForBody(p);
					dirty_ = true;
				}
			}

			if (lastIteration_ < 0)
			{
				lastIteration_ = ctx.iteration;
				return;
			}
			if (ctx.iteration == lastIteration_)
				return; // Paused or no simulation advance this frame.
			dirty_ = true; // the ribbons end at the bodies

			// Adaptive point cap keeps total vertex work bounded for crowded scenes.
			const int bodyCount = std::max(static_cast<int>(planets.size()), 1);
			const size_t maxPoints = static_cast<size_t>(
				std::clamp(kTrailPointBudget / bodyCount,
					static_cast<int>(kTrailMinPoints), static_cast<int>(kTrailMaxPoints)));

			for (const auto& p : planets)
			{
				auto it = trails_.find(p.getId());
				if (it == trails_.end()) continue;
				BodyTrail& t = it->second;
				const sf::Vector2f pos = p.getPosition();
				const float dx = pos.x - t.lastPoint.x;
				const float dy = pos.y - t.lastPoint.y;

				// Record a point once the body has swept ~1 degree around its
				// attractor. This keeps segments smooth and lets trails span many
				// orbits without exploding on fast inner orbits or tiny moons.
				float stepThreshold = kTrailMinStep;
				if (const Planet* attractor = ctx.space.findPlanetPtr(p.getStrongestAttractorId()))
				{
					const float orbitR = std::hypot(pos.x - attractor->getx(), pos.y - attractor->gety());
					if (orbitR > 1.0f)
						stepThreshold = std::max(stepThreshold, orbitR * kTrailAngleStep);
				}
				if (dx * dx + dy * dy > stepThreshold * stepThreshold)
				{
					t.points.push_back(pos);
					t.lastPoint = pos;
					while (t.points.size() > maxPoints) t.points.pop_front();
					t.color = trailColorForBody(p); // stars change color as they cool
					dirty_ = true;
				}
			}
			lastIteration_ = ctx.iteration;
		}

		// Under the bodies, so that black holes bend the trails too.
		void drawScene(const LayerContext& ctx) override
		{
			if (dirty_ || zoom_ != ctx.zoom) rebuildRibbons(ctx);
			ctx.scene->draw(ribbons_);
		}


	private:
		struct BodyTrail
		{
			std::deque<sf::Vector2f> points;
			sf::Vector2f lastPoint{};
			sf::Color color{ 220, 220, 225 };
		};

		static constexpr int kTrailPointBudget = 60000; // total points across all bodies
		static constexpr size_t kTrailMinPoints = 128;
		static constexpr size_t kTrailMaxPoints = 6000;
		static constexpr float kTrailMinStep = 0.01f;
		static constexpr float kTrailWidthPx = 1.6f; // on the screen, at any zoom
		// The trail of the selected body: covers its line of the layer.
		static constexpr float kSelectedWidthPx = 3.0f;
		static constexpr int kSelectedLifetime = 1200; // in updates of the simulation
		static constexpr int kSelectedInterval = 10;
		inline static const sf::Color kSelectedColor{ 0, 255, 255, 200 };
		// ~1 degree of orbit per trail segment (2*pi/360).
		static constexpr float kTrailAngleStep = 0.0174533f;

		static sf::Color trailColorForBody(const Planet& p)
		{
			sf::Color c;
			switch (p.getType())
			{
			case STAR: c = p.getStarCol(); break;
			case WHITEDWARF: c = sf::Color(215, 225, 255); break;
			case NEUTRONSTAR: c = sf::Color(170, 205, 255); break;
			case BLACKHOLE: c = sf::Color(175, 175, 195); break;
			case BROWNDWARF: c = sf::Color(215, 135, 95); break;
			case GASGIANT: c = sf::Color(225, 200, 150); break;
			case TERRESTRIAL: c = sf::Color(130, 185, 235); break;
			case ROCKY:
			default: c = sf::Color(195, 185, 175); break;
			}
			// Soften toward neutral gray-white so trails stay subtle.
			auto soften = [](sf::Uint8 v, int neutral)
			{
				return static_cast<sf::Uint8>((static_cast<int>(v) + 3 * neutral) / 4);
			};
			return sf::Color(soften(c.r, 235), soften(c.g, 240), soften(c.b, 250));
		}

		void clearAll()
		{
			if (!trails_.empty() || !selected_.empty() || ribbons_.getVertexCount() != 0)
			{
				trails_.clear();
				selected_.clear();
				ribbons_.clear();
				dirty_ = false;
			}
		}

		void updateSelected(const LayerContext& ctx)
		{
			const ObjectInfo& info = ctx.space.getObjectInfo();
			const Planet* body = ctx.space.findPlanetPtr(info.get_target_id());
			if (!body || selection_ != info.getSelectionNumber())
			{
				dirty_ = dirty_ || !selected_.empty();
				selected_.clear();
				selection_ = info.getSelectionNumber();
			}
			if (!body || (!selected_.empty() && ctx.iteration == selectedIteration_))
				return;
			selectedIteration_ = ctx.iteration;
			if (selected_.empty() || ctx.iteration >= selected_.back().iteration + kSelectedInterval)
				selected_.push_back({ body->getPosition(), ctx.iteration });
			while (selected_.front().iteration + kSelectedLifetime < ctx.iteration)
				selected_.pop_front();
			dirty_ = true;
		}

		void rebuildRibbons(const LayerContext& ctx)
		{
			ribbons_.clear();
			for (const auto& body : ctx.space.getPlanets())
			{
				const auto found = trails_.find(body.getId());
				if (found == trails_.end()) continue;
				const BodyTrail& t = found->second;
				const std::size_t n = t.points.size() + 1; // and where the body is now
				appendRibbon(ribbons_, n, 0.5f * kTrailWidthPx * ctx.zoom,
					[&](std::size_t i) { return i < t.points.size() ? t.points[i] : body.getPosition(); },
					[&](std::size_t i) { return withAlpha(t.color, 200.0 * std::pow(static_cast<double>(i) / (n - 1), 0.65)); });
			}
			if (const Planet* body = ctx.space.findPlanetPtr(ctx.space.getObjectInfo().get_target_id()))
				appendRibbon(ribbons_, selected_.empty() ? 0 : selected_.size() + 1, 0.5f * kSelectedWidthPx * ctx.zoom,
					[&](std::size_t i) { return i < selected_.size() ? selected_[i].position : body->getPosition(); },
					[&](std::size_t i)
					{
						const int age = i < selected_.size() ? ctx.iteration - selected_[i].iteration : 0;
						return withAlpha(kSelectedColor, kSelectedColor.a * (1.0 - static_cast<double>(age) / kSelectedLifetime));
					});
			zoom_ = ctx.zoom;
			dirty_ = false;
		}

		struct SelectedPoint
		{
			sf::Vector2f position;
			int iteration;
		};
		std::deque<SelectedPoint> selected_;
		int selection_{ 0 };
		int selectedIteration_{ -1 };
		std::unordered_map<int, BodyTrail> trails_;
		sf::VertexArray ribbons_{ sf::PrimitiveType::TriangleStrip };
		float zoom_{ 0.0f };
		int lastIteration_{ -1 };
		int epoch_{ -1 };
		bool dirty_{ false };
	};

	// --- thin lines, as wide on screen at every zoom --------------------------

	using Vec2d = sf::Vector2<double>;

	float fade(float value, float from, float to)
	{
		return std::clamp((value - from) / (to - from), 0.0f, 1.0f);
	}

	// Window pixels of places in the world.
	struct PixelView
	{
		Vec2d corner, screen;
		double pixelsPerUnit;

		explicit PixelView(const sf::RenderTarget& target)
			: corner(target.getView().getCenter() - target.getView().getSize() * 0.5f)
			, screen(target.getSize())
			, pixelsPerUnit(screen.x / target.getView().getSize().x)
		{
		}
		Vec2d operator()(Vec2d world) const { return (world - corner) * pixelsPerUnit; }
	};

	void drawPixels(sf::RenderTarget& target, const sf::Drawable& shapes, const sf::BlendMode& blend = sf::BlendAlpha)
	{
		const sf::View previousView = target.getView();
		target.setView(sf::View(sf::FloatRect(sf::Vector2f(), sf::Vector2f(target.getSize()))));
		target.draw(shapes, blend);
		target.setView(previousView);
	}

	// Full colour in the middle and clear at `width` to both sides, which looks as
	// wide as `width` at any angle.
	void appendSoftLine(sf::VertexArray& triangles, sf::Vector2f a, sf::Vector2f b, float width, sf::Color color)
	{
		const sf::Vector2f d = b - a;
		const float length = std::hypot(d.x, d.y);
		if (!(length > 0.0f)) return;
		const sf::Color clear(color.r, color.g, color.b, 0);
		for (const float edge : { -width, width })
		{
			const sf::Vector2f side = sf::Vector2f(-d.y, d.x) * (edge / length);
			for (const auto& [corner, c] : { std::pair{ a, color }, { b, color }, { b + side, clear },
				{ a, color }, { b + side, clear }, { a + side, clear } })
				triangles.append(sf::Vertex(corner, c));
		}
	}

	// The curve at(from) .. at(to) in pixels, in as many straight parts as it needs to look
	// round. Parts outside the screen are left out, so its size does not matter.
	template <typename Curve>
	void appendCurve(sf::VertexArray& triangles, const Curve& at, double from, double to, Vec2d screen, sf::Color color)
	{
		const auto append = [&](const auto& self, double t0, Vec2d a, double t1, Vec2d b, int depth) -> void {
			const double middle = (t0 + t1) / 2;
			const Vec2d m = at(middle);
			const double bend = std::hypot(m.x - (a.x + b.x) / 2, m.y - (a.y + b.y) / 2);
			const double margin = 4 * bend + 2;
			if (std::max(a.x, b.x) < -margin || std::min(a.x, b.x) > screen.x + margin ||
				std::max(a.y, b.y) < -margin || std::min(a.y, b.y) > screen.y + margin)
				return;
			if (bend < 0.1 || depth == 0)
				return appendSoftLine(triangles, sf::Vector2f(a), sf::Vector2f(b), 1.0f, color);
			self(self, t0, a, middle, m, depth - 1);
			self(self, middle, m, t1, b, depth - 1);
		};
		constexpr int parts = 32;
		for (int i = 0; i < parts; ++i)
		{
			const double t0 = from + (to - from) * i / parts, t1 = from + (to - from) * (i + 1) / parts;
			append(append, t0, at(t0), t1, at(t1), 40);
		}
	}

	// --- layer: orbit of the body in Object Info ----------------------------

	class OrbitLayer final : public IVisualizationLayer
	{
	public:
		const char* id() const override { return "layer_orbit"; }
		const char* displayName() const override { return "Orbit"; }
		bool isEnabled(const SimConfig& c) const override { return c.layer_orbit; }
		void setEnabled(SimConfig& c, bool e) const override { c.layer_orbit = e; }

		void update(const LayerContext&) override {}

		bool isExact(const LayerContext& ctx) const override { return ctx.space.getObjectInfo().getPartnerId() != -1; }

		// Under the bodies, which hide it where they are.
		void drawScene(const LayerContext& ctx) override
		{
			const Planet* target = ctx.space.findPlanetPtr(ctx.space.getObjectInfo().get_target_id());
			const Planet* partner = ctx.space.findPlanetPtr(ctx.space.getObjectInfo().getPartnerId());
			if (!target || !partner) return;

			const Vec2d at(target->getPosition()), other(partner->getPosition());
			const double total = target->getMass() + partner->getMass();
			const double share = partner->getMass() / total; // of the distance, up to the common centre
			const Vec2d center = at + (other - at) * share;

			const PixelView toPixels(*ctx.scene);
			const Vec2d fromCenter = toPixels(center) - toPixels.screen * 0.5;
			const double reach = (std::hypot(fromCenter.x, fromCenter.y) + std::hypot(toPixels.screen.x, toPixels.screen.y))
				/ toPixels.pixelsPerUnit / share;
			const OrbitPath path = orbitPath(at - other, Vec2d(target->getVelocity() - partner->getVelocity()), total, reach);
			if (path.size == 0.0) return;
			// A tiny path would be a dot.
			const float alpha = path.closed ? 170.0f * fade(static_cast<float>(path.size * share * toPixels.pixelsPerUnit), 3.0f, 10.0f) : 170.0f;

			sf::VertexArray lines(sf::PrimitiveType::Triangles);
			appendCurve(lines, [&](double t) { return toPixels(center + path.at(t) * share); }, -path.end, path.end,
				toPixels.screen, sf::Color(kColor.r, kColor.g, kColor.b, static_cast<sf::Uint8>(alpha)));
			drawPixels(*ctx.scene, lines, ctx.exactBlend);
		}

	private:
		inline static const sf::Color kColor{ 190, 215, 240 };
	};

	// --- layer: Roche limit of the pair in Object Info, and of a body being placed ---

	sf::Color dangerColor(const CelestialBody& heavy)
	{
		return heavy.isMagnetar() ? sf::Color(190, 110, 255) : sf::Color(255, 140, 0);
	}

	class RocheLayer final : public IVisualizationLayer
	{
	public:
		const char* id() const override { return "layer_roche"; }
		const char* displayName() const override { return "Roche limit"; }
		bool isEnabled(const SimConfig& c) const override { return c.layer_roche; }
		void setEnabled(SimConfig& c, bool e) const override { c.layer_roche = e; }

		void update(const LayerContext&) override {}

		bool isExact(const LayerContext& ctx) const override { return isPlacing(ctx) || ctx.space.getObjectInfo().getPartnerId() != -1; }

		// Under the bodies.
		void drawScene(const LayerContext& ctx) override
		{
			if (isPlacing(ctx) && drawPlacing(ctx, *ctx.placedBody))
				return;
			const Planet* target = ctx.space.findPlanetPtr(ctx.space.getObjectInfo().get_target_id());
			const Planet* partner = ctx.space.findPlanetPtr(ctx.space.getObjectInfo().getPartnerId());
			if (!target || !partner) return;
			// Whichever is torn. At most one of the two can tear the other.
			const PixelView toPixels(*ctx.scene);
			auto area = dangerArea(toPixels, *target, *partner);
			if (!area)
				area = dangerArea(toPixels, *partner, *target);
			if (area)
				draw(ctx, { *area }, area->center);
		}

	private:
		static bool isPlacing(const LayerContext& ctx) { return ctx.placedBody && ctx.space.config.gravity_enabled; }

		// In screen pixels.
		struct Area
		{
			Vec2d center;
			double breakup, shedding;
			sf::Color color;
		};

		// Around every body that would tear the new one, and around the new one when it would tear
		// the body in Object Info. False when there is none of either.
		bool drawPlacing(const LayerContext& ctx, const CelestialBody& placed)
		{
			const PixelView toPixels(*ctx.scene);
			std::vector<Area> areas;
			bool any = false;
			const auto add = [&](const CelestialBody& victim, const CelestialBody& heavy) {
				const auto area = dangerArea(toPixels, victim, heavy);
				if (!area) return;
				any = true;
				// Too small to see, hidden under its own body, or outside the view.
				const double dx = area->center.x - std::clamp(area->center.x, 0.0, toPixels.screen.x);
				const double dy = area->center.y - std::clamp(area->center.y, 0.0, toPixels.screen.y);
				if (area->shedding >= 2.0 && area->shedding > heavy.getRadius() * toPixels.pixelsPerUnit
					&& std::hypot(dx, dy) < area->shedding + 1.0)
					areas.push_back(*area);
			};
			for (const Planet& heavy : ctx.space.getPlanets())
				add(placed, heavy);
			if (const Planet* selected = ctx.space.findPlanetPtr(ctx.space.getObjectInfo().get_target_id()))
				add(*selected, placed);
			draw(ctx, areas, toPixels(Vec2d()));
			return any;
		}

		// Around the heavy body: where the victim would shed mass, and stronger where it would be torn apart.
		static std::optional<Area> dangerArea(const PixelView& toPixels, const CelestialBody& victim, const CelestialBody& heavy)
		{
			const auto zones = RocheLimit::zonesFor(victim, heavy);
			if (zones.breakup <= 0.0) return std::nullopt;
			return Area{ toPixels(Vec2d(heavy.getPosition())), zones.breakup * toPixels.pixelsPerUnit,
				zones.shedding * toPixels.pixelsPerUnit, dangerColor(heavy) };
		}

		// Lightly tinted and hatched, crosswise where it is torn apart. Where areas overlap, each
		// of the four sorts of shapes counts once, so that they do not add up; for that the lines
		// of all of them have to lie on the same grid, through `anchor`.
		void draw(const LayerContext& ctx, const std::vector<Area>& areas, Vec2d anchor)
		{
			sf::RenderTarget& target = *ctx.scene;
			const Vec2d screen(target.getSize());
			for (sf::VertexArray& shapes : sorts_)
			{
				shapes.setPrimitiveType(sf::PrimitiveType::Triangles);
				shapes.clear(); // keeps the memory
			}
			for (const Area& a : areas)
			{
				const sf::Color color = a.color;
				appendDisc(sorts_[0], a.center, a.shedding, sf::Color(color.r, color.g, color.b, 12));
				appendDisc(sorts_[1], a.center, a.breakup, sf::Color(color.r, color.g, color.b, 29));
				appendHatching(sorts_[2], a.center, a.shedding, anchor, screen, 1, color);
				appendHatching(sorts_[3], a.center, a.breakup, anchor, screen, -1, color);
			}

			const sf::Vector2u size = target.getSize();
			if (areas.size() > 1 && union_.getSize() != size && !union_.create(size.x, size.y))
				diag::warn("Roche limit", "Overlapping areas add up: no render texture");
			const bool merge = areas.size() > 1 && union_.getSize() == size;
			for (const sf::VertexArray& shapes : sorts_)
			{
				if (shapes.getVertexCount() == 0) continue;
				if (!merge)
				{
					drawPixels(target, shapes, ctx.exactBlend);
					continue;
				}
				union_.clear(sf::Color::Transparent);
				union_.draw(shapes, sf::BlendMode(sf::BlendMode::One, sf::BlendMode::One, sf::BlendMode::Max));
				union_.display();
				drawPixels(target, sf::Sprite(union_.getTexture()), ctx.exactBlend);
			}
		}

		std::array<sf::VertexArray, 4> sorts_;
		sf::RenderTexture union_;

		// The edge fades over one pixel, so that it is smooth.
		static void appendDisc(sf::VertexArray& triangles, Vec2d center, double radius, sf::Color color)
		{
			const sf::Color clear(color.r, color.g, color.b, 0);
			const int corners = std::clamp(static_cast<int>(8 * std::sqrt(radius)), 24, 20000);
			const double inner = std::max(radius - 0.5, 0.0), outer = radius + 0.5;
			const sf::Vector2f middle(center);
			sf::Vector2f in(center + Vec2d(inner, 0)), out(center + Vec2d(outer, 0));
			for (int i = 1; i <= corners; ++i)
			{
				const double angle = 2 * PI * i / corners;
				const Vec2d direction(std::cos(angle), std::sin(angle));
				const sf::Vector2f nextIn(center + direction * inner), nextOut(center + direction * outer);
				for (const auto& [place, c] : { std::pair{ middle, color }, { in, color }, { nextIn, color },
					{ in, color }, { out, clear }, { nextOut, clear },
					{ in, color }, { nextOut, clear }, { nextIn, color } })
					triangles.append(sf::Vertex(place, c));
				in = nextIn;
				out = nextOut;
			}
		}

		// Slanted lines inside a circle, one of them through `anchor`.
		static void appendHatching(sf::VertexArray& triangles, Vec2d center, double radius, Vec2d anchor, Vec2d screen, int slant, sf::Color color)
		{
			constexpr double gap = 9.0;
			color.a = 60;
			const Vec2d along = Vec2d(1, slant) / std::sqrt(2.0), across(-along.y, along.x);
			const Vec2d middle = screen * 0.5 - center;
			const double view = std::hypot(screen.x, screen.y) / 2;
			const double there = middle.x * across.x + middle.y * across.y, here = middle.x * along.x + middle.y * along.y;
			const double shift = std::fmod((anchor - center).x * across.x + (anchor - center).y * across.y, gap);
			const int first = static_cast<int>(std::ceil((std::max(-radius, there - view) - shift) / gap));
			const int last = static_cast<int>(std::floor((std::min(radius, there + view) - shift) / gap));
			for (int i = first; i <= last; ++i)
			{
				const double off = shift + i * gap, half = std::sqrt(radius * radius - off * off);
				const double from = std::max(-half, here - view), to = std::min(half, here + view);
				if (from < to)
					appendSoftLine(triangles, sf::Vector2f(center + across * off + along * from),
						sf::Vector2f(center + across * off + along * to), 1.0f, color);
			}
		}
	};

	// --- layer: Lagrange points of the pair in Object Info ------------------

	class LagrangeLayer final : public IVisualizationLayer
	{
	public:
		LagrangeLayer() { fontLoaded_ = diag::loadAppFont(font_); }

		const char* id() const override { return "layer_lagrange"; }
		const char* displayName() const override { return "Lagrange points"; }
		bool isEnabled(const SimConfig& c) const override { return c.layer_lagrange; }
		void setEnabled(SimConfig& c, bool e) const override { c.layer_lagrange = e; }

		void update(const LayerContext&) override {}

		void drawOverlay(const LayerContext& ctx) override
		{
			const auto pair = ctx.space.getObjectInfo().lagrangePair(ctx.space);
			if (!pair) return;

			const sf::Vector2f screen(static_cast<float>(ctx.screenWidth), static_cast<float>(ctx.screenHeight));
			const float pixelsPerUnit = screen.x / ctx.worldView.getSize().x;
			const sf::Vector2f viewCorner = ctx.worldView.getCenter() - ctx.worldView.getSize() * 0.5f;

			// Seen from far away the five would pile up on the pair.
			const float pairFade = fade(static_cast<float>(pair->distance) * pixelsPerUnit, 30.0f, 70.0f);

			sf::VertexArray shapes(sf::PrimitiveType::Triangles);
			std::vector<sf::Text> labels;
			for (int i = 0; i < 5; ++i)
			{
				const lagrange::Point& p = pair->points[i];
				const float room = fade(static_cast<float>(p.clearance) * pixelsPerUnit, 3.0f, 9.0f);
				const float strength = pairFade * room * static_cast<float>(p.confidence);
				if (strength < 0.02f) continue;

				const sf::Vector2f at = (sf::Vector2f(static_cast<float>(p.x), static_cast<float>(p.y)) - viewCorner) * pixelsPerUnit;
				if (at.x < -40.0f || at.y < -40.0f || at.x > screen.x + 40.0f || at.y > screen.y + 40.0f) continue;

				const auto alpha = [strength](float full) { return static_cast<sf::Uint8>(full * strength); };
				const sf::Vector2f out(static_cast<float>(p.outX), static_cast<float>(p.outY));
				appendCross(shapes, at, out, kArm + 1.0f, 2.0f, sf::Color(0, 0, 0, alpha(150.0f))); // keeps it readable on heatmaps
				appendCross(shapes, at, out, kArm, 1.0f, sf::Color(kCrossColor.r, kCrossColor.g, kCrossColor.b, alpha(255.0f)));

				if (!fontLoaded_) continue;
				// Drawn at half size: stays sharp while it moves by parts of a pixel.
				sf::Text label("L" + std::to_string(i + 1), font_, 2 * kTextSize);
				label.setScale(0.5f, 0.5f);
				label.setFillColor(sf::Color(kLabelColor.r, kLabelColor.g, kLabelColor.b, alpha(200.0f)));
				label.setOutlineColor(sf::Color(0, 0, 0, alpha(110.0f)));
				label.setOutlineThickness(2.0f);
				const sf::FloatRect box = label.getLocalBounds();
				label.setOrigin(box.left + box.width * 0.5f, box.top + box.height * 0.5f);
				label.setPosition(at + sf::Vector2f(static_cast<float>(p.labelX), static_cast<float>(p.labelY)) * kLabelDistance);
				labels.push_back(label);
			}

			const sf::View previousView = ctx.window.getView();
			ctx.window.setView(sf::View(sf::FloatRect(0.0f, 0.0f, screen.x, screen.y)));
			ctx.window.draw(shapes);
			for (const sf::Text& label : labels)
				ctx.window.draw(label);
			ctx.window.setView(previousView);
		}

	private:
		// Screen pixels, whatever the zoom.
		static constexpr float kArm = 7.0f;
		static constexpr float kLabelDistance = 18.0f;
		static constexpr unsigned int kTextSize = 11;
		inline static const sf::Color kCrossColor{ 255, 40, 40 };
		inline static const sf::Color kLabelColor{ 190, 215, 240 };

		// One line along `axis` and one across it.
		static void appendCross(sf::VertexArray& shapes, sf::Vector2f center, sf::Vector2f axis, float arm, float width, sf::Color color)
		{
			const sf::Vector2f across(-axis.y, axis.x);
			appendSoftLine(shapes, center - axis * arm, center + axis * arm, width, color);
			appendSoftLine(shapes, center - across * arm, center + across * arm, width, color);
		}

		sf::Font font_;
		bool fontLoaded_{ false };
	};
}

// --- Roche limit rings --------------------------------------------------------

void drawTidalRings(sf::RenderTarget& target, const CelestialBody& victim, const CelestialBody& heavy, sf::Uint8 alpha)
{
	const auto zones = RocheLimit::zonesFor(victim, heavy);
	const PixelView toPixels(target);
	const Vec2d center = toPixels(Vec2d(heavy.getPosition()));
	const sf::Color color = dangerColor(heavy);
	sf::VertexArray lines(sf::PrimitiveType::Triangles);
	const auto append_ring = [&](double radius, sf::Uint8 ring_alpha) {
		const double pixels = radius * toPixels.pixelsPerUnit;
		appendCurve(lines, [&](double t) { return center + Vec2d(std::cos(t), std::sin(t)) * pixels; }, 0.0, 2 * PI,
			toPixels.screen, sf::Color(color.r, color.g, color.b, ring_alpha));
	};
	if (zones.breakup > 0.0)
		append_ring(zones.breakup, alpha);
	if (zones.shedding > zones.breakup) // magnetars have no shedding zone
		append_ring(zones.shedding, static_cast<sf::Uint8>(alpha * 0.4));
	drawPixels(target, lines);
}

// --- visualization grid sizing ----------------------------------------------

float vizCellSizePx(int density)
{
	const int d = std::clamp(density, VIZ_DENSITY_MIN, VIZ_DENSITY_MAX);
	// Default (50) -> 24 px cells; 25 units coarser doubles the cell size,
	// 25 units denser halves it. Covers 96 px (0) down to 6 px (100).
	const float t = static_cast<float>(d - VIZ_DENSITY_DEFAULT) / 25.0f;
	return 24.0f * std::pow(2.0f, -t);
}

VizGridSize vizGridSize(unsigned int screenWidth, unsigned int screenHeight, int density)
{
	const unsigned int sw = std::max(screenWidth, 1u);
	const unsigned int sh = std::max(screenHeight, 1u);
	const float cell = vizCellSizePx(density);
	VizGridSize grid;
	grid.cols = std::clamp(static_cast<int>(std::lround(sw / cell)), 6, 200);
	grid.rows = std::clamp(static_cast<int>(std::lround(sh / cell)), 5, 150);
	return grid;
}

// --- HeatmapFieldLayer ------------------------------------------------------

void HeatmapFieldLayer::update(const LayerContext& ctx)
{
	if (!isEnabled(ctx.space.config))
	{
		cacheValid_ = false;
		framesSinceRebuild_ = 0;
		return;
	}

	++framesSinceRebuild_;

	const auto& planets = ctx.space.getPlanets();
	if (planets.empty() && !cacheValid_)
	{
		// Still run through rebuild once so "No bodies"/"No heat sources" legend state is set.
	}

	// View key (camera center + size): panning/zooming refreshes immediately.
	const sf::Vector2f center = ctx.worldView.getCenter();
	const sf::Vector2f size = ctx.worldView.getSize();

	// Structure key: planet set / ids / masses / radii / types, plus sampling
	// grid inputs (density + screen size) so moving the density slider forces
	// an immediate resample/redraw even while paused.
	const int density = std::clamp(ctx.vizDensity, VIZ_DENSITY_MIN, VIZ_DENSITY_MAX);
	std::size_t structHash = 1469598103934665603ull;
	hashMix(structHash, static_cast<std::uint64_t>(density));
	hashMix(structHash, static_cast<std::uint64_t>(ctx.screenWidth));
	hashMix(structHash, static_cast<std::uint64_t>(ctx.screenHeight));
	// Dynamics key: positions plus emitted thermal power (temperature changes
	// the heat field even for a body that is not moving).
	std::size_t dynamicsHash = 1469598103934665603ull;
	hashMix(structHash, planets.size());
	hashMix(dynamicsHash, planets.size());
	for (const auto& p : planets)
	{
		hashMix(structHash, static_cast<std::uint64_t>(p.getId()));
		hashMix(structHash, static_cast<std::uint64_t>(p.getType()));
		hashMix(structHash, doubleBits(p.getMass()));
		hashMix(structHash, doubleBits(p.getRadius()));

		const sf::Vector2f pos = p.getPosition();
		hashMix(dynamicsHash, doubleBits(pos.x));
		hashMix(dynamicsHash, doubleBits(pos.y));
		if (p.emitsHeat())
			hashMix(dynamicsHash, doubleBits(p.giveThermalEnergy(1)));
	}

	const bool firstOrWasInvalid = !cacheValid_;
	const bool viewChanged = center != cachedCenter_ || size != cachedSize_;
	const bool structureChanged = structHash != cachedStructHash_;
	const bool densityChanged = density != cachedDensity_;
	const bool dynamicsChanged = dynamicsHash != cachedDynamicsHash_;

	if (!firstOrWasInvalid && !viewChanged && !structureChanged && !densityChanged)
	{
		if (!dynamicsChanged) return; // Nothing moved: keep the cached mesh (works while paused).
		if (framesSinceRebuild_ < kRefreshStrideFrames) return; // Throttle rebuilds while running.
	}

	rebuild(ctx, center, size, structHash, dynamicsHash);
}

void HeatmapFieldLayer::rebuild(const LayerContext& ctx, const sf::Vector2f& center,
	const sf::Vector2f& size, std::size_t structHash, std::size_t dynamicsHash)
{
	cacheValid_ = true;
	framesSinceRebuild_ = 0;
	cachedCenter_ = center;
	cachedSize_ = size;
	cachedStructHash_ = structHash;
	cachedDynamicsHash_ = dynamicsHash;
	cachedDensity_ = std::clamp(ctx.vizDensity, VIZ_DENSITY_MIN, VIZ_DENSITY_MAX);

	// Sampling grid derived from the shared viz density (default ~24 px cells),
	// clamped so extreme slider/high-DPI combinations stay bounded.
	const VizGridSize grid = vizGridSize(ctx.screenWidth, ctx.screenHeight, ctx.vizDensity);
	gridCols_ = grid.cols;
	gridRows_ = grid.rows;

	const sf::FloatRect worldBounds(
		center.x - size.x * 0.5f,
		center.y - size.y * 0.5f,
		size.x,
		size.y);

	const size_t sampleCount = static_cast<size_t>(gridCols_ + 1) * static_cast<size_t>(gridRows_ + 1);
	raw_.assign(sampleCount, 0.0f);
	hasData_ = size.x > 0.0f && size.y > 0.0f && computeSamples(ctx, gridCols_, gridRows_, worldBounds, raw_);

	mesh_.clear();
	if (!hasData_) return;

	computeRange(raw_);
	if (rangeHi_ - rangeLo_ < 1e-6f) rangeHi_ = rangeLo_ + 1e-6f;

	mesh_ = sf::VertexArray(sf::PrimitiveType::Quads, static_cast<size_t>(gridCols_) * gridRows_ * 4);
	const float dx = worldBounds.width / static_cast<float>(gridCols_);
	const float dy = worldBounds.height / static_cast<float>(gridRows_);
	const int stride = gridCols_ + 1;

	auto cornerVertex = [&](int gx, int gy) -> sf::Vertex
	{
		const float rawValue = raw_[static_cast<size_t>(gy) * stride + gx];
		sf::Color color = colorForNormalized(normalize(rawValue));
		if (!usesOwnColorAlpha())
			color.a = fieldAlpha();
		return sf::Vertex({ worldBounds.left + gx * dx, worldBounds.top + gy * dy }, color);
	};

	size_t vi = 0;
	for (int gy = 0; gy < gridRows_; ++gy)
	{
		for (int gx = 0; gx < gridCols_; ++gx)
		{
			mesh_[vi++] = cornerVertex(gx, gy);
			mesh_[vi++] = cornerVertex(gx + 1, gy);
			mesh_[vi++] = cornerVertex(gx + 1, gy + 1);
			mesh_[vi++] = cornerVertex(gx, gy + 1);
		}
	}
}

void HeatmapFieldLayer::drawScene(const LayerContext& ctx)
{
	if (!isEnabled(ctx.space.config) || !cacheValid_ || !hasData_ || mesh_.getVertexCount() == 0)
		return;
	ctx.scene->draw(mesh_, ctx.exactBlend);
}

// --- VisualizationManager ---------------------------------------------------

bool IVisualizationLayer::isVisible(const LayerContext& ctx) const
{
	return isEnabled(ctx.space.config);
}

VisualizationManager::VisualizationManager()
{
	legendFontLoaded_ = diag::loadAppFont(legendFont_);

	addLayer(std::make_unique<GravityPotentialLayer>());
	addLayer(std::make_unique<TemperatureLayer>());
	addLayer(std::make_unique<GravityVectorsLayer>());
	addLayer(std::make_unique<LifeDrawingLayer>());
	addLayer(std::make_unique<TrailsLayer>());
	addLayer(std::make_unique<HabitabilityLayer>());
	addLayer(std::make_unique<OrbitLayer>());
	addLayer(std::make_unique<RocheLayer>());
	addLayer(std::make_unique<LagrangeLayer>());
}

void VisualizationManager::addLayer(std::unique_ptr<IVisualizationLayer> layer)
{
	if (layer) layers_.push_back(std::move(layer));
}

void VisualizationManager::update(const LayerContext& ctx)
{
	// Always dispatch update: layers check isEnabled() themselves so a layer
	// that was toggled off can release its cached state (e.g. trails).
	for (auto& layer : layers_)
		layer->update(ctx);
}

void VisualizationManager::drawScene(const LayerContext& ctx)
{
	for (auto& layer : layers_)
	{
		if (layer->isVisible(ctx))
			layer->drawScene(ctx);
	}
}

bool VisualizationManager::hasExact(const LayerContext& ctx) const
{
	return std::any_of(layers_.begin(), layers_.end(),
		[&](const auto& layer) { return layer->isVisible(ctx) && layer->isExact(ctx); });
}

void VisualizationManager::drawExact(LayerContext& ctx, sf::RenderTexture& exact)
{
	exact.clear(sf::Color::Black);
	exact.setView(ctx.worldView);
	LayerContext exactCtx = ctx;
	exactCtx.scene = &exact;
	for (auto& layer : layers_)
	{
		if (layer->isVisible(ctx) && layer->isExact(ctx))
			layer->drawScene(exactCtx);
	}
	exact.display();

	// Colours as always. In alpha these layers count as background, over what is under them.
	ctx.exactBlend = sf::BlendMode(sf::BlendMode::SrcAlpha, sf::BlendMode::OneMinusSrcAlpha, sf::BlendMode::Add,
		sf::BlendMode::Zero, sf::BlendMode::OneMinusSrcAlpha, sf::BlendMode::Add);
}

void VisualizationManager::drawOverlay(const LayerContext& ctx)
{
	for (auto& layer : layers_)
	{
		if (layer->isVisible(ctx))
			layer->drawOverlay(ctx);
	}
}

void VisualizationManager::drawLegends(const LayerContext& ctx)
{
	if (!legendFontLoaded_) return;

	// Collect the titles of every active layer, comma-separated on one line
	// (dynamic list: any future layer registered with the manager shows up
	// automatically via displayName()).
	std::string joined;
	for (const auto& layer : layers_)
	{
		if (!layer->isEnabled(ctx.space.config)) continue;
		const char* name = layer->displayName();
		if (!name || !*name) continue;
		if (!joined.empty()) joined += ", ";
		joined += name;
	}
	if (joined.empty()) return;

	sf::Text text;
	text.setFont(legendFont_);
	text.setString(joined);
	text.setCharacterSize(static_cast<unsigned int>(kIndicatorTextSize));
	text.setFillColor(kIndicatorTextColor);
	const sf::FloatRect bounds = text.getLocalBounds();

	// Size the panel tightly around the single joined line.
	const float panelWidth = std::ceil(bounds.left + bounds.width + kIndicatorPadding * 2.0f);
	const float panelHeight = std::ceil(kIndicatorLineHeight + kIndicatorPadding * 2.0f);

	const float right = static_cast<float>(ctx.screenWidth) - ctx.layerIndicatorRightInset;
	const float bottom = static_cast<float>(ctx.screenHeight) - ctx.layerIndicatorBottomInset;
	float left = std::round(right - panelWidth);
	float top = std::round(bottom - panelHeight);
	// Keep the panel on-screen on very narrow windows.
	left = std::max(left, 2.0f);
	top = std::max(top, 2.0f);

	const sf::View previousView = ctx.window.getView();
	ctx.window.setView(ctx.window.getDefaultView());

	// Match the opaque near-white TGUI window style used by the rest of the app.
	sf::RectangleShape panel({ panelWidth, panelHeight });
	panel.setPosition(left, top);
	panel.setFillColor(sf::Color(245, 245, 245, 255));
	panel.setOutlineColor(sf::Color(0, 0, 0, 255));
	panel.setOutlineThickness(1.0f);
	ctx.window.draw(panel);

	const float x = left + kIndicatorPadding - bounds.left;
	const float y = top + kIndicatorPadding + (kIndicatorLineHeight - bounds.height) * 0.5f - bounds.top;
	text.setPosition(std::round(x), std::round(y));
	ctx.window.draw(text);

	ctx.window.setView(previousView);
}

#include "visualization.h"
#include "space.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <deque>
#include <iomanip>
#include <sstream>
#include <unordered_set>

namespace
{
	constexpr float kLegendWidth = 208.0f;
	constexpr float kLegendBottomMargin = 40.0f;
	constexpr float kLegendSpacing = 6.0f;
	constexpr int kRefreshStrideFrames = 3; // Rebuild field meshes at most every 3 frames while running.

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

	void drawText(sf::RenderWindow& window, const sf::Font& font, const std::string& text,
		unsigned int size, sf::Color color, float x, float y, bool alignRight = false)
	{
		sf::Text t;
		t.setFont(font);
		t.setString(text);
		t.setCharacterSize(size);
		t.setFillColor(color);
		const sf::FloatRect bounds = t.getLocalBounds();
		if (alignRight)
			x -= bounds.left + bounds.width;
		else
			x -= bounds.left;
		t.setPosition(std::round(x), std::round(y));
		window.draw(t);
	}

	void drawGradientBar(sf::RenderTarget& target, float x, float y, float w, float h,
		const std::vector<ColorStop>& stops)
	{
		constexpr int kSlices = 64;
		sf::VertexArray quads(sf::PrimitiveType::Quads, kSlices * 4);
		for (int i = 0; i < kSlices; ++i)
		{
			const float t0 = static_cast<float>(i) / kSlices;
			const float t1 = static_cast<float>(i + 1) / kSlices;
			const sf::Color c0 = sampleGradient(stops, t0);
			const sf::Color c1 = sampleGradient(stops, t1);
			const float x0 = x + t0 * w;
			const float x1 = x + t1 * w;
			sf::Vertex* q = &quads[i * 4];
			q[0] = sf::Vertex({ x0, y }, c0);
			q[1] = sf::Vertex({ x1, y }, c1);
			q[2] = sf::Vertex({ x1, y + h }, c1);
			q[3] = sf::Vertex({ x0, y + h }, c0);
		}
		target.draw(quads);
	}

	std::string formatScientific(double v)
	{
		if (!(v > 0.0) || !std::isfinite(v)) return "-";
		std::ostringstream oss;
		oss << std::scientific << std::setprecision(1) << v;
		return oss.str();
	}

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
	constexpr double kHabitableColdK = 273.15; // matches inner/outer goldilocks constants
	constexpr double kHabitableWarmK = 323.15;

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
				{ 230.0,            sf::Color(46, 205, 170) },   // cyan-green
				{ kHabitableColdK,  sf::Color(70, 228, 100) },   // habitable edge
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

		float legendHeight() const override { return 60.0f; }

		void drawLegend(sf::RenderWindow& window, const sf::Font& font,
			const sf::Vector2f& topLeft, float width) const override
		{
			drawText(window, font, "Gravity Potential (log |phi|)", 12, sf::Color(235, 240, 250),
				topLeft.x + 10.0f, topLeft.y + 7.0f);
			const float barX = topLeft.x + 10.0f;
			const float barY = topLeft.y + 25.0f;
			const float barW = width - 20.0f;
			drawGradientBar(window, barX, barY, barW, 11.0f, gravityStops());
			if (hasData_)
			{
				const double lo = std::pow(10.0, static_cast<double>(rangeLo_));
				const double hi = std::pow(10.0, static_cast<double>(rangeHi_));
				drawText(window, font, formatScientific(lo), 10, sf::Color(200, 210, 225),
					barX, barY + 15.0f);
				drawText(window, font, formatScientific(hi), 10, sf::Color(200, 210, 225),
					barX + barW, barY + 15.0f, true);
			}
			else
			{
				drawText(window, font, "No bodies in scene", 10, sf::Color(170, 180, 195),
					barX, barY + 15.0f);
			}
		}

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

	// --- layer: steady-state temperature heatmap ----------------------------

	class TemperatureLayer final : public HeatmapFieldLayer
	{
	public:
		const char* id() const override { return "layer_temp"; }
		const char* displayName() const override { return "Steady-State Temperature"; }
		bool isEnabled(const SimConfig& c) const override { return c.layer_temperature; }
		void setEnabled(SimConfig& c, bool e) const override { c.layer_temperature = e; }

		float legendHeight() const override { return 86.0f; }

		void drawLegend(sf::RenderWindow& window, const sf::Font& font,
			const sf::Vector2f& topLeft, float width) const override
		{
			drawText(window, font, "Steady-State Temperature", 12, sf::Color(235, 240, 250),
				topLeft.x + 10.0f, topLeft.y + 6.0f);
			drawText(window, font, "ambient equilibrium (model)", 10, sf::Color(170, 180, 195),
				topLeft.x + 10.0f, topLeft.y + 21.0f);

			const float barX = topLeft.x + 10.0f;
			const float barY = topLeft.y + 38.0f;
			const float barW = width - 20.0f;
			drawGradientBar(window, barX, barY, barW, 11.0f, temperatureStops());

			// Highlight the habitable band (273-323 K) on the bar and label it.
			const float tCold = temperatureToNormalized(kHabitableColdK);
			const float tWarm = temperatureToNormalized(kHabitableWarmK);
			sf::RectangleShape habBand({ std::max(2.0f, (tWarm - tCold) * barW), 15.0f });
			habBand.setPosition(std::round(barX + tCold * barW), barY - 2.0f);
			habBand.setFillColor(sf::Color::Transparent);
			habBand.setOutlineColor(sf::Color(120, 255, 140, 230));
			habBand.setOutlineThickness(1.0f);
			window.draw(habBand);

			drawText(window, font, "20 K", 10, sf::Color(200, 210, 225), barX, barY + 15.0f);
			drawText(window, font, "1,000 K", 10, sf::Color(200, 210, 225),
				barX + temperatureToNormalized(1000.0) * barW, barY + 15.0f);
			drawText(window, font, "50,000 K", 10, sf::Color(200, 210, 225),
				barX + barW, barY + 15.0f, true);

			const float habCenterT = temperatureToNormalized(298.0);
			drawText(window, font, "Habitable 273-323 K", 10, sf::Color(130, 255, 150),
				barX + habCenterT * barW - 6.0f, barY + 30.0f);
		}

	protected:
		bool computeSamples(const LayerContext& ctx, int cols, int rows,
			const sf::FloatRect& worldBounds, std::vector<float>& outRaw) override
		{
			struct HeatSource { double x, y, energy; };
			std::vector<HeatSource> sources;
			const auto& planets = ctx.space.getPlanets();
			for (const auto& p : planets)
			{
				if (!p.emitsHeat()) continue;
				const double e = p.giveThermalEnergy(1);
				if (!(e > 0.0)) continue;
				const sf::Vector2f pos = p.getPosition();
				sources.push_back({ pos.x, pos.y, e });
			}
			if (sources.empty()) return false;

			// Sim heat transport: absorbed flux at distance d is
			// tempConstTwo * E / max(d, 1); linear cooling is SBconst * T,
			// so the steady-state ambient temperature is
			// T_eq(x) = (tempConstTwo / SBconst) * sum_j E_j / max(dist(x, j), 1).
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
						const double d = std::max(std::sqrt(dx * dx + dy * dy), 1.0);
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

	// --- layer: life drawing (rings, civ connections) -----------------------

	class LifeDrawingLayer final : public IVisualizationLayer
	{
	public:
		const char* id() const override { return "layer_life"; }
		const char* displayName() const override { return "Life Drawing"; }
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

		float legendHeight() const override { return 36.0f; }

		void drawLegend(sf::RenderWindow& window, const sf::Font& font,
			const sf::Vector2f& topLeft, float width) const override
		{
			(void)width;
			drawText(window, font, "Life Drawing", 12, sf::Color(235, 240, 250),
				topLeft.x + 10.0f, topLeft.y + 6.0f);
			drawText(window, font, "Rings: life, lines: civilizations", 10, sf::Color(170, 180, 195),
				topLeft.x + 10.0f, topLeft.y + 20.0f);
		}
	};

	// --- layer: all-body trails ---------------------------------------------
	//
	// Keeps a separate per-body world-space polyline for every body currently
	// in the scene (the selected-object dotted trail in Space::trail is left
	// untouched). One point is appended per simulation iteration while the sim
	// advances; nothing is appended while paused. Histories are seeded from the
	// body's current position, pruned when ids disappear, and discarded when
	// Space::getSimEpoch() changes (reset/load).
	class TrailsLayer final : public IVisualizationLayer
	{
	public:
		const char* id() const override { return "layer_trails"; }
		const char* displayName() const override { return "Trails"; }
		bool isEnabled(const SimConfig& c) const override { return c.layer_trails; }
		void setEnabled(SimConfig& c, bool e) const override { c.layer_trails = e; }

		void update(const LayerContext& ctx) override
		{
			if (!isEnabled(ctx.space.config))
			{
				clearAll();
				lastIteration_ = -1;
				epoch_ = ctx.space.getSimEpoch();
				return;
			}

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
				// Skip duplicate/jitter points when the body is stationary.
				if (dx * dx + dy * dy > kTrailMinStep * kTrailMinStep)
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

		void drawOverlay(const LayerContext& ctx) override
		{
			if (!isEnabled(ctx.space.config)) return;
			if (dirty_) rebuildSegments();
			if (segments_.getVertexCount() == 0) return;
			ctx.window.draw(segments_);
		}

		float legendHeight() const override { return 36.0f; }

		void drawLegend(sf::RenderWindow& window, const sf::Font& font,
			const sf::Vector2f& topLeft, float width) const override
		{
			(void)width;
			drawText(window, font, "Trails", 12, sf::Color::White,
				topLeft.x + 10.0f, topLeft.y + 6.0f);
			drawText(window, font, "All bodies", 10, sf::Color(210, 210, 210),
				topLeft.x + 10.0f, topLeft.y + 20.0f);
		}

	private:
		struct BodyTrail
		{
			std::deque<sf::Vector2f> points;
			sf::Vector2f lastPoint{};
			sf::Color color{ 220, 220, 225 };
		};

		static constexpr int kTrailPointBudget = 12000; // total points across all bodies
		static constexpr size_t kTrailMinPoints = 64;
		static constexpr size_t kTrailMaxPoints = 400;
		static constexpr float kTrailMinStep = 0.01f;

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
			if (!trails_.empty() || segments_.getVertexCount() != 0)
			{
				trails_.clear();
				segments_.clear();
				dirty_ = false;
			}
		}

		void rebuildSegments()
		{
			std::size_t segmentCount = 0;
			for (const auto& entry : trails_)
			{
				const auto& pts = entry.second.points;
				if (pts.size() >= 2) segmentCount += pts.size() - 1;
			}
			if (segmentCount == 0)
			{
				segments_.clear();
				dirty_ = false;
				return;
			}
			segments_.resize(segmentCount * 2);
			std::size_t vi = 0;
			for (const auto& entry : trails_)
			{
				const BodyTrail& t = entry.second;
				const size_t n = t.points.size();
				if (n < 2) continue;
				const float denom = static_cast<float>(n - 1);
				auto alphaAt = [denom](size_t i)
				{
					const float f = static_cast<float>(i) / denom;
					return static_cast<sf::Uint8>(std::lround(200.0f * std::pow(f, 1.5f)));
				};
				for (size_t i = 0; i + 1 < n; ++i)
				{
					sf::Color c0 = t.color; c0.a = alphaAt(i);
					sf::Color c1 = t.color; c1.a = alphaAt(i + 1);
					segments_[vi++] = sf::Vertex(t.points[i], c0);
					segments_[vi++] = sf::Vertex(t.points[i + 1], c1);
				}
			}
			dirty_ = false;
		}

		std::unordered_map<int, BodyTrail> trails_;
		sf::VertexArray segments_{ sf::PrimitiveType::Lines };
		int lastIteration_{ -1 };
		int epoch_{ -1 };
		bool dirty_{ false };
	};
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

	// Structure key: planet set / ids / masses / radii / types.
	std::size_t structHash = 1469598103934665603ull;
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
	const bool dynamicsChanged = dynamicsHash != cachedDynamicsHash_;

	if (!firstOrWasInvalid && !viewChanged && !structureChanged)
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

	const unsigned int sw = std::max(ctx.screenWidth, 1u);
	const unsigned int sh = std::max(ctx.screenHeight, 1u);
	// ~24 px cells, capped for large/high-DPI windows.
	gridCols_ = std::clamp(static_cast<int>(std::lround(sw / 24.0)), 12, 72);
	gridRows_ = std::clamp(static_cast<int>(std::lround(sh / 24.0)), 10, 44);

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
	ctx.scene.draw(mesh_);
}

// --- VisualizationManager ---------------------------------------------------

VisualizationManager::VisualizationManager()
{
	legendFontLoaded_ = legendFont_.loadFromFile("sansation.ttf");

	addLayer(std::make_unique<GravityPotentialLayer>());
	addLayer(std::make_unique<TemperatureLayer>());
	addLayer(std::make_unique<LifeDrawingLayer>());
	addLayer(std::make_unique<TrailsLayer>());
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
		if (layer->isEnabled(ctx.space.config))
			layer->drawScene(ctx);
	}
}

void VisualizationManager::drawOverlay(const LayerContext& ctx)
{
	for (auto& layer : layers_)
	{
		if (layer->isEnabled(ctx.space.config))
			layer->drawOverlay(ctx);
	}
}

void VisualizationManager::drawLegends(const LayerContext& ctx)
{
	if (!legendFontLoaded_) return;

	const float width = kLegendWidth;
	const float right = static_cast<float>(ctx.screenWidth) - 10.0f;
	float bottom = static_cast<float>(ctx.screenHeight) - kLegendBottomMargin;

	const sf::View previousView = ctx.window.getView();
	ctx.window.setView(ctx.window.getDefaultView());

	for (auto& layer : layers_)
	{
		if (!layer->isEnabled(ctx.space.config)) continue;
		const float height = layer->legendHeight();
		if (height <= 0.0f) continue;

		bottom -= height;
		const sf::Vector2f topLeft(right - width, bottom);

		sf::RectangleShape panel({ width, height });
		panel.setPosition(topLeft);
		panel.setFillColor(sf::Color(10, 12, 18, 190));
		panel.setOutlineColor(sf::Color(150, 160, 180, 150));
		panel.setOutlineThickness(1.0f);
		ctx.window.draw(panel);

		layer->drawLegend(ctx.window, legendFont_, topLeft, width);
		bottom -= kLegendSpacing;
	}

	ctx.window.setView(previousView);
}

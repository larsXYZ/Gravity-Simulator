#pragma once

#include <memory>
#include <string>
#include <vector>
#include <SFML/Graphics.hpp>
#include "sim_config.h"

class Space;
class CelestialBody;
class BloomEffect;

// The breakup limit, and fainter around it the start of the shedding zone.
// Draws nothing when the heavy body cannot tear this victim. Needs a world view.
void drawTidalRings(sf::RenderTarget& target, const CelestialBody& victim, const CelestialBody& heavy, sf::Uint8 alpha);

// Screen-space sampling grid used by spatial visualization layers.
struct VizGridSize
{
	int cols{ 0 };
	int rows{ 0 };
};

// Cell size in pixels for a visualization density value (clamped to
// VIZ_DENSITY_MIN..MAX). 50 -> ~24 px, 25 -> ~48 px, 75 -> ~12 px, 100 -> ~6 px.
float vizCellSizePx(int density);

// Convert (screen size, viz density) into a clamped grid of cells covering the
// screen. Shared by HeatmapFieldLayer and any future grid-sampling layers.
VizGridSize vizGridSize(unsigned int screenWidth, unsigned int screenHeight, int density);

// One picture of the world: from where, how near and onto what. Space::drawWorld draws it, and
// it is handed to every visualization layer.
struct LayerContext
{
	LayerContext(Space& space, sf::RenderTarget& window, BloomEffect& bloom, const sf::View& worldView, float zoom);

	Space& space;
	sf::RenderTarget& window;  // Where the picture ends up; overlays and screen-space legends go here.
	BloomEffect& bloom;        // With textures as large as the picture.
	const sf::View& worldView; // Camera view in world coordinates.
	float zoom;                // World units per pixel.
	sf::RenderTarget* scene{ nullptr }; // Pre-bloom scene target (world view), set by drawWorld; underlay goes here.
	int iteration;
	unsigned int screenWidth;
	unsigned int screenHeight;
	int vizDensity;

	const CelestialBody* placedBody{ nullptr };  // being placed with a tool

	// Placement of the unified screen-space layer indicator panel (the compact
	// white box listing all active layer titles), expressed as insets in pixels
	// from the window's right/bottom edges. Runsim computes these each frame from
	// the live bottom-right icon cluster so the panel hugs the leftmost visible
	// icon (and shares its bottom edge) whether or not the edit pencil is shown.
	float layerIndicatorRightInset{ 109.0f };
	float layerIndicatorBottomInset{ 8.0f };

	// How layers that show values are drawn into the scene, see VisualizationManager::drawExact.
	sf::BlendMode exactBlend{ sf::BlendAlpha };

	// Convenience grid dimensions for layers that sample a screen-space grid.
	VizGridSize gridSize() const
	{
		return vizGridSize(screenWidth, screenHeight, vizDensity);
	}
};

// A visualization layer is an independently toggleable overlay driven by a
// flag in SimConfig. Layers are owned and run by VisualizationManager.
//
// To add a new layer:
//   1. Add a bool flag to SimConfig (e.g. `bool layer_foo{ false };`).
//   2. Implement a new IVisualizationLayer (or derive from HeatmapFieldLayer
//      for spatial scalar fields) in visualization.cpp.
//   3. Register it in VisualizationManager::VisualizationManager().
//   4. Wire the flag to UDP SET/GET in udp_server.cpp, to dumpState/loadState
//      in space_persistence.cpp, and to a checkbox in Space::initSetup()/syncConfigToWidgets().
// Spatial sampling fineness is shared via SimConfig::viz_density and exposed
// to layers as LayerContext::vizDensity / LayerContext::gridSize() (see
// vizGridSize()); include it in cache keys when the grid changes.
class IVisualizationLayer
{
public:
	virtual ~IVisualizationLayer() = default;

	// Stable identifier (matches the config/UDP/persistence key, e.g. "layer_gravity").
	virtual const char* id() const = 0;
	// Human readable name (listed in the unified layer indicator panel).
	virtual const char* displayName() const = 0;
	virtual bool isEnabled(const SimConfig& config) const = 0;
	virtual void setEnabled(SimConfig& config, bool enabled) const = 0;

	// Whether there is something to draw. A layer may show the selected body while it is off.
	virtual bool isVisible(const LayerContext& ctx) const;

	// Called once per frame, before any drawing (also while disabled, so layers
	// can release cached state; check isEnabled before sampling). Recompute
	// caches here.
	virtual void update(const LayerContext& ctx) = 0;
	// World-space underlay drawn into the pre-bloom scene target before the planets.
	virtual void drawScene(const LayerContext& ctx) {}
	// Whether drawScene shows values or places now, which black holes must not bend.
	// Such a layer draws with ctx.exactBlend.
	virtual bool isExact(const LayerContext& ctx) const { return false; }
	// World-space overlay drawn onto the window after bloom/black-hole discs
	// (crisp, on top of planets, in world view).
	virtual void drawOverlay(const LayerContext& ctx) {}
};

// Owns all visualization layers and runs the per-frame hook points.
class VisualizationManager
{
public:
	VisualizationManager();

	void addLayer(std::unique_ptr<IVisualizationLayer> layer);
	const std::vector<std::unique_ptr<IVisualizationLayer>>& layers() const { return layers_; }

	// Frame pipeline hooks (draw hooks are no-ops for disabled layers; update is
	// always dispatched so layers can clear state when toggled off).
	void update(const LayerContext& ctx);
	void drawScene(const LayerContext& ctx);    // scene target, world view, before planets
	// Draws the layers that black holes must not bend into a target of their own as well,
	// which BloomEffect uses to put them right. Sets ctx.exactBlend so that the alpha of
	// the scene becomes how much of them is covered.
	[[nodiscard]] bool hasExact(const LayerContext& ctx) const;
	void drawExact(LayerContext& ctx, sf::RenderTexture& exact);
	void drawOverlay(const LayerContext& ctx);  // window, world view, after bloom/discs
	// Window, default view, screen-space UI: draws one compact panel at the
	// bottom right (left of the icon cluster) listing every active layer's
	// displayName(). Hidden when no layer is active.
	void drawLegends(const LayerContext& ctx);

private:
	std::vector<std::unique_ptr<IVisualizationLayer>> layers_;
	sf::Font legendFont_;
	bool legendFontLoaded_{ false };
};

// Shared base for layers that render a cached, view-aligned scalar-field heatmap.
// Subclasses only supply the sampling formula, value range and color mapping;
// grid layout, change detection/throttling, mesh building and drawing are shared.
class HeatmapFieldLayer : public IVisualizationLayer
{
public:
	void update(const LayerContext& ctx) override;
	void drawScene(const LayerContext& ctx) override;
	bool isExact(const LayerContext& ctx) const override { return isVisible(ctx); }

protected:
	// Fill one raw sample per grid corner, row-major, (cols+1)*(rows+1) values.
	// Returns false when there is nothing to display (e.g. no contributing bodies).
	virtual bool computeSamples(const LayerContext& ctx, int cols, int rows,
		const sf::FloatRect& worldBounds, std::vector<float>& outRaw) = 0;
	// Derive the value range used by normalize() from the raw samples.
	virtual void computeRange(const std::vector<float>& raw) = 0;
	// Map a raw value into [0, 1] using the range computed above.
	virtual float normalize(float rawValue) const = 0;
	// Map a normalized value into a color (alpha is applied by the base class
	// unless usesOwnColorAlpha() is overridden).
	virtual sf::Color colorForNormalized(float t) const = 0;
	virtual sf::Uint8 fieldAlpha() const { return 165; }
	virtual bool usesOwnColorAlpha() const { return false; }

	std::vector<float> raw_;      // last sampled grid (kept for legend/debug)
	sf::VertexArray mesh_{ sf::PrimitiveType::Quads };
	bool hasData_{ false };
	float rangeLo_{ 0.0f };
	float rangeHi_{ 1.0f };

private:
	void rebuild(const LayerContext& ctx, const sf::Vector2f& center, const sf::Vector2f& size,
		std::size_t structHash, std::size_t dynamicsHash);

	bool cacheValid_{ false };
	int cachedDensity_{ -1 };
	sf::Vector2f cachedCenter_{};
	sf::Vector2f cachedSize_{};
	std::size_t cachedStructHash_{ 0 };
	std::size_t cachedDynamicsHash_{ 0 };
	int framesSinceRebuild_{ 0 };
	int gridCols_{ 0 };
	int gridRows_{ 0 };
};

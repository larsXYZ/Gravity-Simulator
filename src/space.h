#pragma once

#include <deque>
#include <vector>
#include <random>
#include <string>
#include <map>
#include <unordered_map>
#include <limits>
#include <optional>
#include <SFML/Graphics.hpp>
#include <SFML/Window.hpp>
#include <TGUI/TGUI.hpp>
#include <TGUI/Backend/SFML-Graphics.hpp>

#include "sim_objects/celestial_body.h"
#include "sim_config.h"
#include "Spaceship.h"
#include "Effect.h"
#include "CONSTANTS.h"
#include "Bound.h"
#include "click_and_drag.h"
#include "camera_director.h"
#include "colony.h"
#include "object_info.h"
#include "object_tracker.h"
#include "system_insight.h"
#include "particles/particle_container.h"
#include "BloomEffect.h"
#include "scenarios.h"
#include "body_renderer.h"

enum class TemperatureUnit
{
	KELVIN,
	CELSIUS,
	FAHRENHEIT
};

struct Missile {
	sf::Vector2f pos;
	sf::Vector2f vel;
	double current_speed;
	int life;
	int owner_id;
	sf::Color color;
};

class DiagnosticsUi;
class VisualizationManager;

class Space
{
public:
	~Space();

private:
	double total_mass{0.0};
	int next_id{0};
	float timestep{ TIMESTEP_VALUE_START };
	double curr_time{ 0.0 };
	int iteration{0};
	int fps{ 0 };
	// Incremented whenever the whole simulation state is replaced (reset/load)
	// so visualization layers can discard stale per-body history.
	int sim_epoch{0};

	// Simulation history for tests and tools (UDP HISTORY), oldest first.
	struct SimEvent { int iteration; double time; const char* kind; int id; const char* type; double mass; int otherId; };
	std::deque<SimEvent> sim_events;
	void recordEvent(const char* kind, const Planet& body, int otherId = -1);

	// Real time spent, for UDP METRICS.
	double update_ms{ 0.0 };
	double draw_ms{ 0.0 };

	struct LifeEvent { std::string text; sf::Color color; int frames{0}; int target_id{-1}; };
	struct LifeSnapshot { int level{0}; int maxLevel{0}; std::string planetName; std::string civName; };
	std::vector<ColonyShip> colony_ships;
	std::unordered_map<int, double> colony_launch_cooldown;
	std::vector<LifeEvent> life_events;
	std::unordered_map<int, LifeSnapshot> life_snapshots;
	std::unordered_map<int, double> life_event_cooldown;
	std::string event_shown[3];
	int hovered_event{ -1 };
    bool is_mouse_on_gui{ false };
	
	SpaceShip ship;
	std::vector<Planet> planets;
	std::vector<Planet> pending_planets;
	std::unique_ptr<IParticleContainer> particles;
	size_t spare_dust = 0; // room made by removing dust that no new dust has taken yet
	sf::FloatRect dust_in_view; // what the last picture showed: dust there is not missed unnoticed
	std::vector<Explosion> explosions;
	std::vector<StarshineFade> starshine_fades;
	std::vector<Missile> missiles;
	Bound bound;
	
	struct HotPlanet
	{
		float x, y;
		double mass;
		double radius;
		int id;
		BodyType type;
		double strongestAttractorMag;
		int strongestAttractorId;
		float mass_cbrt;
		double accumulatedHeat;
		double thermalEnergyOutput;
		double g_mass;
		double radius_sq;
	};
	std::vector<HotPlanet> hot_planets;
	std::vector<sf::Vector2f> accelerations;

	struct CollisionEvent {
		int planetA_idx;
		int planetB_idx;
	};

	struct RocheEvent {
		int planet_idx;
		int heavy_idx;
	};

	// The strongest tidal force on each body, for shedding and for drawing it stretched.
	struct TidalPull {
		int heavy_idx{ -1 };
		double stretch{ 0.0 };
		double shedding_depth{ 0.0 };
		bool heats{ false };
	};
	std::vector<TidalPull> tidal_pulls;

	tgui::TextArea::Ptr simInfo = std::make_shared<tgui::TextArea>();
	tgui::Label::Ptr toolInfo = std::make_shared<tgui::Label>();
	tgui::TextArea::Ptr newPlanetInfo = std::make_shared<tgui::TextArea>();
	tgui::ListBox::Ptr functions = std::make_shared<tgui::ListBox>();
	tgui::Tabs::Ptr temperatureUnitSelector = std::make_shared<tgui::Tabs>();
	tgui::Label::Ptr temperatureUnitLabel = tgui::Label::create();
	tgui::Label::Ptr timeStepLabel = std::make_shared<tgui::Label>();
	tgui::Label::Ptr saveStateInfo = std::make_shared<tgui::Label>();
	tgui::Label::Ptr pausedInfo = std::make_shared<tgui::Label>();
	tgui::Label::Ptr eventLabels[3] = { tgui::Label::create(), tgui::Label::create(), tgui::Label::create() };
	tgui::ComboBox::Ptr objectTypeSelector = std::make_shared<tgui::ComboBox>();
	tgui::Slider::Ptr massSlider = std::make_shared<tgui::Slider>();
	tgui::Slider::Ptr timeStepSlider = std::make_shared<tgui::Slider>();
	tgui::CheckBox::Ptr autoBound = tgui::CheckBox::create("Auto Bound");

	tgui::ChildWindow::Ptr quitDialog = tgui::ChildWindow::create("Quit?");

	tgui::ChildWindow::Ptr optionsMenu = tgui::ChildWindow::create("Options Menu");
	tgui::BitmapButton::Ptr optionsButton = tgui::BitmapButton::create();
	sf::Texture optionsButtonTexture;
	tgui::BitmapButton::Ptr insightButton = tgui::BitmapButton::create();
	sf::Texture insightButtonTexture;
	tgui::BitmapButton::Ptr clearButton = tgui::BitmapButton::create();
	sf::Texture clearButtonTexture;
	bool resetRequested{ false };

	// Scenario menu (scenarios.cpp)
	tgui::BitmapButton::Ptr scenarioButton = tgui::BitmapButton::create();
	sf::Texture scenarioButtonTexture;
	tgui::ChildWindow::Ptr scenarioMenu = tgui::ChildWindow::create("Scenarios");
	tgui::ChildWindow::Ptr scenarioQuestion = tgui::ChildWindow::create("Replace the current simulation?");
	tgui::ChildWindow::Ptr deleteQuestion = tgui::ChildWindow::create();	// its title asks
	std::filesystem::path scenarioToDelete;
	tgui::ScrollablePanel::Ptr scenarioRows = tgui::ScrollablePanel::create();
	tgui::Label::Ptr scenarioDescription = tgui::Label::create();	// of the row under the mouse
	std::optional<Scenario> chosenScenario;		// waiting for the answer to the question
	std::optional<Scenario> requestedScenario;	// started by runSim, like resetRequested
	tgui::Button::Ptr saveScenarioButton = tgui::Button::create("Save as scenario...");
	tgui::ChildWindow::Ptr saveScenarioDialog = tgui::ChildWindow::create("Save as scenario");
	tgui::EditBox::Ptr saveScenarioTitle = tgui::EditBox::create();
	tgui::EditBox::Ptr saveScenarioDescription = tgui::EditBox::create();
	tgui::Label::Ptr saveScenarioMessage = tgui::Label::create();
	tgui::Button::Ptr saveScenarioOk;	// "Save", or "Replace" when the file exists
	bool saveScenarioRequested{ false };
	void saveScenarioFromDialog(const sf::View& view);
	// The options a scenario changed for itself: the user's, and those it put in their place.
	struct ScenarioOptions { SimConfig user; SimConfig scenario; };
	std::optional<ScenarioOptions> scenario_options;
	VisualizationManager* visualizations{ nullptr };	// lives in runSim
	void setupScenarioMenu();
	void fillScenarioMenu(const std::string& scrollTo = "");
	void endScenario();
	// The options without what a scenario has changed. A change by the user during a scenario counts.
	SimConfig userOptions() const;
	void resetTools();
	tgui::CheckBox::Ptr gravityCheckBox = tgui::CheckBox::create("Gravity Enabled");
	tgui::CheckBox::Ptr heatCheckBox = tgui::CheckBox::create("Heat Enabled");
	tgui::CheckBox::Ptr gravityLayerCheckBox = tgui::CheckBox::create("Gravity Potential");
	tgui::CheckBox::Ptr temperatureLayerCheckBox = tgui::CheckBox::create("Temperature");
	tgui::CheckBox::Ptr gravityVectorsLayerCheckBox = tgui::CheckBox::create("Gravity Vectors");
	tgui::CheckBox::Ptr lifeLayerCheckBox = tgui::CheckBox::create("Life");
	tgui::CheckBox::Ptr trailsLayerCheckBox = tgui::CheckBox::create("Trails");
	tgui::CheckBox::Ptr habitabilityLayerCheckBox = tgui::CheckBox::create("Habitability");
	tgui::CheckBox::Ptr orbitLayerCheckBox = tgui::CheckBox::create("Orbit");
	tgui::CheckBox::Ptr rocheLayerCheckBox = tgui::CheckBox::create("Roche limit");
	tgui::CheckBox::Ptr lagrangeLayerCheckBox = tgui::CheckBox::create("Lagrange points");
	tgui::CheckBox::Ptr bloomCheckBox = tgui::CheckBox::create("Bloom");
	tgui::Slider::Ptr vizDensitySlider = tgui::Slider::create();
	tgui::Label::Ptr vizDensityLabel = tgui::Label::create();
	tgui::Slider::Ptr autoBoundSizeSlider = tgui::Slider::create();
	tgui::Label::Ptr autoBoundSizeLabel = tgui::Label::create();
	tgui::Slider::Ptr fuelBurnSlider = tgui::Slider::create();
	tgui::Label::Ptr fuelBurnLabel = tgui::Label::create();
	tgui::Slider::Ptr predBodiesSlider = tgui::Slider::create();
	tgui::Label::Ptr predBodiesLabel = tgui::Label::create();
	tgui::Slider::Ptr predMassRatioSlider = tgui::Slider::create();
	tgui::Label::Ptr predMassRatioLabel = tgui::Label::create();
	tgui::Slider::Ptr predCorridorSlider = tgui::Slider::create();
	tgui::Label::Ptr predCorridorLabel = tgui::Label::create();
	tgui::Slider::Ptr maxParticlesSlider = tgui::Slider::create();
	tgui::Label::Ptr maxParticlesLabel = tgui::Label::create();
	tgui::Button::Ptr diagnosticsButton = tgui::Button::create("Diagnostics...");

	// Created in runSim once the real GUI exists; drives toasts/badge/log window.
	std::unique_ptr<DiagnosticsUi> diagnostics_ui;

	// While true, option widget callbacks update config but do not rewrite
	// options.json (used for programmatic widget <-> config synchronization).
	bool suppress_option_save{ false };

	BloomEffect bloom;
	ShapeBatch shapes;
	BodyRenderer body_renderer{ shapes };

	ClickAndDragHandler click_and_drag_handler;
	ObjectTracker object_tracker;
	ObjectInfo object_info;
	SystemInsight system_insight;

	void nameWidgets();
	void renderMST(sf::RenderTarget& window, const std::vector<size_t>& members);

	// The steps of update(), in the order they run.
	void prepareHotPlanets();
	void findAccelerations();
	void firstKickAndDrift();
	void computeForcesAndContacts(std::vector<CollisionEvent>& collision_events, std::vector<RocheEvent>& roche_events);
	void secondKick();
	void applyContacts(std::vector<CollisionEvent>& collision_events, std::vector<RocheEvent>& roche_events);
	void applyTides();
	void heatByTides(Planet& victim, double stretch) const;
	void addStream(const Planet& victim, const Planet& heavy, double lost_part);
	size_t makeDustRoom(size_t wanted, double share = 1.0);
	void absorbCollidedPlanets(const std::vector<CollisionEvent>& collision_events);
	void killBurntOutStars();
	void launchColonyShips();
	void updateLifeEvents();
	void applyBounds();
	void launchMissiles();
	void updateMissiles();

public:

	explicit Space();
	
	int addPlanet(Planet&& p);
	void flushPlanets();
	void removePlanet(const int id);
	void full_reset(sf::View& view, const sf::RenderWindow & window);

	std::vector<int> disintegratePlanet(Planet planet, const Planet* heavy = nullptr);	/* No reference due to addition of new planets possibly invalidating references */
	std::vector<int> explodePlanet(Planet planet, CelestialBody* remnant = nullptr);	/* No reference due to addition of new planets possibly invalidating references */
	void checkChandrasekharLimit();

	// What "Generate system" makes of a circle. The preview shows it, the generator builds it.
	struct StableSystemPlan
	{
		double radius{ 0.0 };         // everything starts within this distance of the centre
		double starMass{ 0.0 };       // of the centre: a star, in small circles a brown dwarf or a world
		double habitableOrbit{ 0.0 }; // 0 without a habitable world
		double habitableMassMax{ 0.0 };
		double otherMassMax{ 0.0 };
		std::vector<double> orbits;
		int planetCount{ 0 };
		double moonOrbit{ 0.0 };      // of the only moon, when the centre is a world
		double beltInner{ 0.0 };
		double beltOuter{ 0.0 };
		bool hasMoon{ false };        // the habitable world's, or the centre's
		bool hasAsteroidBelt{ false };
	};

	void randomPlanets(int totmass, int antall, double radius, sf::Vector2f pos, sf::Vector2f velocity = {});
	static double protoMass(int totmass, int antall, double radius); // what a proto-system will weigh
	static double clickSystemRadius(); // the smallest complete system, made by a click
	static StableSystemPlan planStableSystem(double starMassHint, int requestedPlanets, double systemRadius);
	void generateStableSystem(double starMass, int numPlanets, double systemRadius, sf::Vector2f pos, sf::Vector2f velocity = {});
	void addExplosion(sf::Vector2f p, double s, sf::Vector2f v, int l);
	void fadeStarshine(const Planet& star);
	void addParticle(sf::Vector2f p, sf::Vector2f v, double s, double lifespan, double initial_temp = 2000.0, double inner_heat = 0.0);
	void updateEffects();
	double matterFallingInto(const Planet& hole) const;
	bool launchColonyShip(Planet& source);
	void updateColonyShips();
	void drawColonyShips(sf::RenderTarget& window);
	void drawEventLink(sf::RenderWindow& window, const sf::View& worldView);
	void giveRings(const Planet & planet, int inner, int outer);
	
	//SIMULATION FUNCTIONS
	void update();
	void step(int n, float dt);
	std::string dumpState(const sf::View* view = nullptr) const;
	bool loadState(const std::string& json, sf::View* view, std::string& err);
	bool saveStateToFile(const std::string& path, const sf::View* view) const;
	bool loadStateFromFile(const std::string& path, sf::View* view, std::string& err);
	enum class ScenarioSave { Saved, Exists, Failed };
	// Into the player's folder. The file is named after the title.
	ScenarioSave saveScenario(const std::string& newTitle, const std::string& description, const sf::View& view,
		bool replace, std::string& err);
	bool startScenario(const Scenario& scenario, sf::View& view, std::string& err);
	std::string lifeEventsText() const;
	// Readouts for tests and tools, as JSON (inspect.cpp).
	std::string metricsJson() const;
	std::string objectJson(const Planet& p) const;
	std::string historyJson(int sinceIteration) const;
	std::string lagrangeJson();
	void runSim(sf::Vector2i window_size, bool fullscreen, int udp_port = 0);
	void drawLifeVisuals(sf::RenderTarget& window, const Planet& p);
	void drawCivConnections(sf::RenderTarget& window, const Planet& p, bool drawIndicatorsOnColonies = false);
	void drawEffects(sf::RenderTarget & window);
	void drawMissiles(sf::RenderTarget& window);
	void drawDust(sf::RenderTarget &window);
	void giveId(Planet &p);
	Planet* findPlanetPtr(int id);
	int findBestPlanetByRef(const Planet& query_planet);
	int findBestPlanetByPosition(sf::Vector2f queryPos, int queryId);
	void update_spaceship();
	double thermalEnergyAtPosition(sf::Vector2f pos);
	sf::Vector3f centerOfMass(const std::vector<int> & object_ids);
	sf::Vector2f centerOfMassVelocity(const std::vector<int> & object_ids);
	sf::Vector2f centerOfMassAll();
	int get_iteration() const;
	int getSimEpoch() const { return sim_epoch; }
	bool auto_bound_active() const;
	bool shipExists() const { return ship.isExist(); }
	const std::vector<Planet>& getPlanets() const { return planets; }
	const ObjectInfo& getObjectInfo() const { return object_info; }
	void syncConfigToWidgets();
	void refreshOptionLabels();
	// Persistent Options-menu settings (%APPDATA%/Gravity-Simulator/options.json).
	void loadOptions();
	void saveOptions();

	SimConfig config;

	// Smooth scripted camera moves (UDP CAM command).
	CameraDirector camera_director;

	void set_ambient_temperature(Planet& planet);
	
	tgui::BitmapButton::Ptr editObjectButton = std::make_shared<tgui::BitmapButton>();
	sf::Texture editButtonTexture;
	bool editPanelOpen = false;

	void hotkeys(sf::Event event, sf::View & view, const sf::RenderWindow & window);
	
	void initSetup();
	void updateInfoBox();
	
	int uniform_random(int min, int max);
	double uniform_random(double min, double max);
	sf::Vector2f random_vector(double magn);
	static double convertStringToDouble(std::string string);
	static std::string temperature_info_string(double temperature_kelvin, TemperatureUnit unit);

	friend class ObjectInfo;
	friend class NewObjectFunction;
	friend class NewObjectInOrbitFunction;
	friend class RemoveObjectFunction;
	friend class AddRingsFunction;
	friend class TrackObjectFunction;
	friend class ShowObjectInfoFunction;
	friend class AdvancedInOrbitFunction;
	friend class ExplodeObjectFunction;
	friend class SpaceShip;
	friend class ObjectTracker;
	friend class CameraDirector;
	friend class SystemInsight;
};

// Pre-made simulations, their menu, and saving your own.
#include "scenarios.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <iterator>
#include <set>
#include <sstream>
#include "diagnostics.h"
#include "space.h"
#include "space_persistence.h"
#include "visualization.h"

namespace
{
	constexpr int MENU_WIDTH = 400;
	constexpr int ROW_HEIGHT = 42;

	std::string utf8(const std::filesystem::path& path)
	{
		const auto text = path.u8string();
		return std::string(text.begin(), text.end());
	}

	std::string lower(std::string text)
	{
		std::transform(text.begin(), text.end(), text.begin(),
			[](unsigned char c) { return static_cast<char>(std::tolower(c)); });
		return text;
	}

	// One line, without spaces around it.
	std::string tidy(std::string text)
	{
		std::replace_if(text.begin(), text.end(), [](unsigned char c) { return c < 0x20; }, ' ');
		const size_t first = text.find_first_not_of(' ');
		return first == std::string::npos ? "" : text.substr(first, text.find_last_not_of(' ') - first + 1);
	}

	// Looks at both ends only: a save file can be several megabytes.
	bool readScenario(const std::filesystem::path& path, Scenario& scenario)
	{
		std::ifstream in(path, std::ios::binary);
		std::string start(64 * 1024, '\0');
		in.read(start.data(), start.size());
		start.resize(static_cast<size_t>(in.gcount()));

		std::string end(16, '\0');
		in.clear();
		in.seekg(0, std::ios::end);
		in.seekg(-std::min<std::streamoff>(in.tellg(), 16), std::ios::end);
		in.read(end.data(), end.size());
		end.resize(static_cast<size_t>(in.gcount()));

		const size_t first = start.find_first_not_of(" \t\r\n"), last = end.find_last_not_of(" \t\r\n");
		if (first == std::string::npos || start[first] != '{' || start.find("\"bodies\"") == std::string::npos
			|| last == std::string::npos || end[last] != '}')
			return false;

		scenario.path = path;
		size_t blockStart, blockEnd;
		const std::string block = jsonBlock(start, "scenario", blockStart, blockEnd)
			? start.substr(blockStart, blockEnd - blockStart) : "";
		jsonStringAt(block, "title", 0, scenario.title);
		jsonStringAt(block, "description", 0, scenario.description);
		scenario.title = tidy(scenario.title);
		scenario.description = tidy(scenario.description);
		if (scenario.title.empty())
		{
			scenario.title = scenario.file();
			std::replace(scenario.title.begin(), scenario.title.end(), '_', ' ');
			if (!scenario.title.empty())
				scenario.title[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(scenario.title[0])));
		}

		double number;
		std::string layers;
		if (jsonNumberAt(block, "order", 0, number) && std::isfinite(number)) scenario.order = number;
		if (jsonNumberAt(block, "names", 0, number)) scenario.names = number != 0.0;
		if (jsonNumberAt(block, "enlarge", 0, number)) scenario.enlarge = std::clamp(static_cast<float>(number), 0.0f, 16.0f);
		if (jsonNumberAt(block, "timestep", 0, number) && std::isfinite(number)) scenario.timestep = static_cast<float>(number);
		if (jsonStringAt(block, "layers", 0, layers)) scenario.layers = layers;
		if (jsonNumberAt(block, "select", 0, number)) scenario.select = std::to_string(static_cast<int>(number));
		else jsonStringAt(block, "select", 0, scenario.select);
		return true;
	}

	void readFolder(const std::filesystem::path& folder, bool builtIn, std::vector<Scenario>& scenarios)
	{
		static std::set<std::filesystem::path> reported;
		const size_t first = scenarios.size();
		std::error_code ec;
		for (std::filesystem::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec))
		{
			std::error_code ignored;
			if (lower(utf8(it->path().extension())) != ".json" || !it->is_regular_file(ignored))
				continue;
			Scenario scenario;
			scenario.builtIn = builtIn;
			if (readScenario(it->path(), scenario))
				scenarios.push_back(scenario);
			else if (reported.insert(it->path()).second)
				diag::warn("Scenarios", "Not a save file: " + utf8(it->path().filename()), utf8(it->path()));
		}
		std::sort(scenarios.begin() + first, scenarios.end(), [builtIn](const Scenario& a, const Scenario& b) {
			if (builtIn && a.order != b.order)
				return a.order < b.order;
			return lower(a.title) < lower(b.title);
		});
	}

	// Letters (also other than English) and digits; everything else becomes a single underscore.
	std::filesystem::path fileNameFor(const std::string& title)
	{
		constexpr size_t longest = 60;
		std::string name;
		for (const unsigned char c : title)
		{
			const bool newLetter = c < 0x80 || c >= 0xC0;	// not the rest of a UTF-8 letter
			if (newLetter && name.size() >= longest)
				break;
			if (c >= 0x80 || std::isalnum(c)) name += static_cast<char>(c);
			else if (!name.empty() && name.back() != '_') name += '_';
		}
		while (!name.empty() && name.back() == '_') name.pop_back();

		static const std::set<std::string> reserved{ "", "con", "prn", "aux", "nul" };
		const std::string l = lower(name);
		const bool port = l.size() >= 4 && l.size() <= 5 && (l.starts_with("com") || l.starts_with("lpt")) && !std::isalpha(static_cast<unsigned char>(l[3]));
		if (reserved.contains(l) || port)
			name = "scenario_" + name;
		return std::filesystem::path(std::u8string(name.begin(), name.end()) + u8".json");
	}

	// Any layer of the game, without "layer_".
	std::string nameOf(const IVisualizationLayer& layer)
	{
		return std::string(layer.id()).substr(std::string("layer_").size());
	}
}

std::string Scenario::file() const
{
	return utf8(path.stem());
}

std::filesystem::path playerScenarioFolder()
{
	return saveStatePath().parent_path() / "scenarios";
}

std::vector<Scenario> readScenarios()
{
	std::vector<Scenario> scenarios;
	readFolder(diag::resolveResourcePath("resources/scenarios"), true, scenarios);
	std::error_code ec;
	std::filesystem::create_directories(playerScenarioFolder(), ec); // so that people can find it
	readFolder(playerScenarioFolder(), false, scenarios);
	return scenarios;
}

const Scenario* findScenario(const std::vector<Scenario>& scenarios, const std::string& name)
{
	const auto match = std::find_if(scenarios.begin(), scenarios.end(), [&](const Scenario& s) {
		return lower(s.title) == lower(name) || lower(s.file()) == lower(name); });
	return match == scenarios.end() ? nullptr : &*match;
}

std::string scenarioListJson(const std::vector<Scenario>& scenarios)
{
	std::ostringstream out;
	out << "[";
	for (const Scenario& s : scenarios)
		out << (&s == &scenarios.front() ? "" : ",") << "{\"title\":\"" << jsonEscape(s.title)
			<< "\",\"description\":\"" << jsonEscape(s.description) << "\",\"file\":\"" << jsonEscape(s.file())
			<< "\",\"folder\":\"" << (s.builtIn ? "built-in" : "player") << "\"}";
	out << "]";
	return out.str();
}

bool Space::startScenario(const Scenario& scenario, sf::View& view, std::string& err)
{
	std::ifstream in(scenario.path, std::ios::binary);
	const std::string json((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
	if (json.empty())
	{
		err = "cannot read " + utf8(scenario.path);
		return false;
	}
	const SimConfig user = userOptions();
	if (!loadState(json, &view, err))
		return false;
	resetTools();

	// Only what belongs to the simulation comes from the file, not e.g. the temperature unit.
	const SimConfig loaded = config;
	config = user;
	config.rng_seed = loaded.rng_seed;
	config.gravity_enabled = loaded.gravity_enabled;
	config.heat_enabled = loaded.heat_enabled;
	config.fuel_burn_rate = loaded.fuel_burn_rate;
	config.autobound = loaded.autobound;
	config.max_particles = loaded.max_particles;

	std::istringstream words(scenario.layers.value_or(""));
	const std::set<std::string> shown{ std::istream_iterator<std::string>(words), {} };
	for (const auto& layer : visualizations->layers())
		layer->setEnabled(config, scenario.layers ? shown.contains(nameOf(*layer)) : layer->isEnabled(loaded));

	// loadState keeps the current timestep.
	double timestep = scenario.timestep.value_or(0.0f);
	const size_t saved = json.find("\"config\"");
	if (!scenario.timestep && saved != std::string::npos)
		jsonNumberAt(json, "timestep", saved, timestep);
	if (timestep > 0.0)
		config.timestep_slider_value = std::min(static_cast<float>(timestep), MAX_TIMESTEP);
	config.paused = false;
	scenario_options = ScenarioOptions{ user, config, scenario.enlarge, scenario.names };
	syncConfigToWidgets();

	const auto selected = std::find_if(planets.begin(), planets.end(), [&](const Planet& p) {
		return p.getName() == scenario.select || std::to_string(p.getId()) == scenario.select; });
	if (selected != planets.end())
		object_info.activate(selected->getId());
	return true;
}

Space::ScenarioSave Space::saveScenario(const std::string& newTitle, const std::string& description,
	const sf::View& view, bool replace, std::string& err)
{
	const std::string title = tidy(newTitle);
	if (title.empty()) { err = "a title is needed"; return ScenarioSave::Failed; }
	if (planets.empty() && pending_planets.empty()) { err = "space is empty"; return ScenarioSave::Failed; }
	flushPlanets();

	const std::filesystem::path path = playerScenarioFolder() / fileNameFor(title);
	std::error_code ec;
	std::filesystem::create_directories(path.parent_path(), ec);
	if (!replace && std::filesystem::exists(path, ec))
	{
		err = utf8(path.filename()) + " exists already";
		return ScenarioSave::Exists;
	}

	std::string layers;
	for (const auto& layer : visualizations->layers())
		if (layer->isEnabled(config))
			layers += (layers.empty() ? "" : " ") + nameOf(*layer);
	std::ostringstream block;
	block << "{\"scenario\":{\"title\":\"" << jsonEscape(title) << "\",\"description\":\"" << jsonEscape(tidy(description))
		<< "\",\"timestep\":" << config.timestep_slider_value << ",\"layers\":\"" << layers
		<< "\"";
	if (scenario_options)
		block << ",\"enlarge\":" << scenario_options->enlarge << ",\"names\":" << (scenario_options->names ? 1 : 0);
	if (object_info.is_active())
		block << ",\"select\":" << object_info.get_target_id();
	block << "},";

	// A failed save must not destroy the old file.
	std::filesystem::path unfinished = path;
	unfinished += ".tmp";
	std::ofstream out(unfinished, std::ios::trunc | std::ios::binary);
	out << block.str() << dumpState(&view).substr(1);
	out.close();
	if (out)
		std::filesystem::rename(unfinished, path, ec);
	if (!out || ec)
	{
		err = "cannot write " + utf8(path);
		std::filesystem::remove(unfinished, ec);
		return ScenarioSave::Failed;
	}
	return ScenarioSave::Saved;
}

SimConfig Space::userOptions() const
{
	SimConfig options = config;
	if (!scenario_options)
		return options;

	const auto restore = [&](auto SimConfig::* option) {
		if (config.*option == scenario_options->scenario.*option)
			options.*option = scenario_options->user.*option;
	};
	restore(&SimConfig::gravity_enabled);
	restore(&SimConfig::heat_enabled);
	restore(&SimConfig::fuel_burn_rate);
	restore(&SimConfig::autobound);
	restore(&SimConfig::max_particles);
	for (const auto& layer : visualizations->layers())
		if (layer->isEnabled(config) == layer->isEnabled(scenario_options->scenario))
			layer->setEnabled(options, layer->isEnabled(scenario_options->user));
	return options;
}

void Space::endScenario()
{
	if (!scenario_options)
		return;
	config = userOptions();
	scenario_options.reset();
	syncConfigToWidgets();
}

// An overview of a planetary system has planets smaller than a pixel. They are drawn
// again as through a magnifying glass, with their rings, until zooming in makes them big enough.
void Space::drawEnlargedBodies(sf::RenderWindow& window, const sf::View& worldView)
{
	if (!scenario_options || (scenario_options->enlarge <= 0.0f && !scenario_options->names))
		return;
	static sf::Font font;
	static const bool hasFont = diag::loadAppFont(font);

	const sf::Vector2f windowSize(window.getSize());
	const float pixelsPerUnit = windowSize.x / worldView.getSize().x;
	struct Drawn { sf::Vector2f pixel; float radius; double mass; };
	std::vector<Drawn> drawn;
	std::vector<sf::FloatRect> names;
	for (const Planet& planet : planets)
	{
		const sf::Vector2f position = planet.getPosition();
		const float bodyRadius = static_cast<float>(planet.getRadius());
		sf::Vector2f pixel = (position - worldView.getCenter()) * pixelsPerUnit + windowSize / 2.0f;
		if (pixel.x < -100 || pixel.y < -100 || pixel.x > windowSize.x + 100 || pixel.y > windowSize.y + 100)
			continue;

		// Lighter ones cannot hold rings.
		const bool rings = planet.getType() == GASGIANT && planet.getMass() >= DUST_MIN_PHYSICS_SIZE;
		float radius = bodyRadius * pixelsPerUnit;
		const float least = scenario_options->enlarge;
		const float smallest = least <= 0.0f ? 0.0f
			: std::clamp(2.4f * std::pow(bodyRadius, 0.7f), least, 16.0f) * windowSize.y / 720.0f;
		if (radius < smallest)
		{
			radius = smallest;
			// A moon stays beside its enlarged planet.
			for (const Drawn& other : drawn)
			{
				if (planet.getMass() * 3 > other.mass)
					continue;
				const sf::Vector2f away = pixel - other.pixel;
				const float distance = std::hypot(away.x, away.y), needed = other.radius + radius + 2.0f;
				if (distance > 0.0f && distance < needed)
					pixel = other.pixel + away * (needed / distance);
			}

			constexpr float seen = 6.0f; // radii, enough for glow and rings
			const float half = radius * seen;
			sf::View glass(position, sf::Vector2f(2, 2) * (bodyRadius * seen));
			glass.setViewport({ (pixel.x - half) / windowSize.x, (pixel.y - half) / windowSize.y,
				2 * half / windowSize.x, 2 * half / windowSize.y });
			window.setView(glass);
			if (rings)
				particles->render_all(window);
			body_renderer.draw(window, planets);	// only what is under the glass, with its light
		}
		drawn.push_back({ pixel, radius, planet.getMass() });
		if (!scenario_options->names || !hasFont || !config.show_gui)
			continue;

		sf::Text name(sf::String::fromUtf8(planet.getName().begin(), planet.getName().end()), font, 12);
		name.setFillColor(sf::Color(190, 190, 190));
		name.setPosition(std::round(pixel.x + radius * (rings && radius == smallest ? 2.6f : 1.0f) + 4), std::round(pixel.y - 8));
		sf::FloatRect box = name.getGlobalBounds();
		box.height += 4;
		// Where bodies are too close together, only the first gets a name.
		if (std::any_of(names.begin(), names.end(), [&](const sf::FloatRect& other) { return other.intersects(box); }))
			continue;
		names.push_back(box);
		window.setView(sf::View(sf::FloatRect({ 0, 0 }, windowSize)));
		window.draw(name);
	}
	window.setView(worldView);
}

void Space::setupScenarioMenu()
{
	scenarioMenu->setVisible(false);
	scenarioMenu->setCloseBehavior(tgui::ChildWindow::CloseBehavior::Hide);
	scenarioRows->setPosition(0, 0);
	scenarioRows->setSize("100%", "100% - 46");
	scenarioRows->getRenderer()->setBackgroundColor(sf::Color::Transparent);
	scenarioRows->getRenderer()->setBorders(0);
	scenarioRows->setVerticalScrollAmount(ROW_HEIGHT);
	scenarioRows->getHorizontalScrollbar()->setPolicy(tgui::Scrollbar::Policy::Never);
	scenarioMenu->add(scenarioRows);
	scenarioButton->onPress([this]() {
		if (!scenarioMenu->isVisible())
			fillScenarioMenu();
		scenarioMenu->setVisible(!scenarioMenu->isVisible());
	});

	const auto addButton = [](const tgui::ChildWindow::Ptr& window, const char* text, const char* name, int x, auto action) {
		auto button = tgui::Button::create(text);
		button->setWidgetName(name);
		button->setPosition(x, "100% - 40");
		button->setSize(75, 30);
		button->onPress(action);
		window->add(button);
		return button;
	};

	scenarioQuestion->setSize(260, 80);
	scenarioQuestion->setPosition("50% - 130", "50% - 40");
	scenarioQuestion->setVisible(false);
	scenarioQuestion->setCloseBehavior(tgui::ChildWindow::CloseBehavior::Hide);
	addButton(scenarioQuestion, "Replace", "scenario_replace", 45, [this]() {
		scenarioQuestion->setVisible(false);
		requestedScenario = chosenScenario;
	});
	addButton(scenarioQuestion, "Cancel", "scenario_cancel", 140, [this]() { scenarioQuestion->setVisible(false); });

	saveScenarioButton->setPosition(10, "100% - 38");
	saveScenarioButton->setSize(145, 28);
	saveScenarioButton->setTextSize(13);
	saveScenarioButton->onPress([this]() {
		saveScenarioTitle->setText("");
		saveScenarioDescription->setText("");
		saveScenarioMessage->setText("");
		saveScenarioOk->setText("Save");
		saveScenarioDialog->setVisible(true);
		saveScenarioDialog->moveToFront();
		saveScenarioTitle->setFocused(true);
	});
	scenarioMenu->add(saveScenarioButton);

	saveScenarioDialog->setClientSize({ 380, 140 });
	saveScenarioDialog->setPosition("50% - 190", "50% - 80");
	saveScenarioDialog->setVisible(false);
	saveScenarioDialog->setCloseBehavior(tgui::ChildWindow::CloseBehavior::Hide);
	const auto addText = [this](const tgui::EditBox::Ptr& box, const char* text, int y, unsigned int longest) {
		auto label = tgui::Label::create(text);
		label->setTextSize(13);
		label->setPosition(10, y + 3);
		label->getRenderer()->setTextColor(sf::Color::Black);
		saveScenarioDialog->add(label);
		box->setPosition(100, y);
		box->setSize(270, 24);
		box->setTextSize(13);
		box->setMaximumCharacters(longest);
		// The question about replacing is for one title, and only the button answers it.
		box->onTextChange([this]() { saveScenarioOk->setText("Save"); saveScenarioMessage->setText(""); });
		box->onReturnKeyPress([this]() { if (saveScenarioOk->getText() == "Save") saveScenarioRequested = true; });
		saveScenarioDialog->add(box);
	};
	addText(saveScenarioTitle, "Title", 10, 200);
	addText(saveScenarioDescription, "Description", 42, 300);
	saveScenarioMessage->setPosition(10, 74);
	saveScenarioMessage->setSize(360, 20);
	saveScenarioMessage->setTextSize(12);
	saveScenarioMessage->getRenderer()->setTextColor(sf::Color::Red);
	saveScenarioDialog->add(saveScenarioMessage);
	saveScenarioOk = addButton(saveScenarioDialog, "Save", "save_scenario_ok", 205, [this]() { saveScenarioRequested = true; });
	addButton(saveScenarioDialog, "Cancel", "save_scenario_cancel", 295, [this]() { saveScenarioDialog->setVisible(false); });
}

void Space::saveScenarioFromDialog(const sf::View& view)
{
	std::string err;
	const std::string title = saveScenarioTitle->getText().toStdString();
	const bool replace = saveScenarioOk->getText() == "Replace";
	switch (saveScenario(title, saveScenarioDescription->getText().toStdString(), view, replace, err))
	{
	case ScenarioSave::Exists:
		saveScenarioMessage->setText(err + ". Replace it?");
		saveScenarioOk->setText("Replace");
		break;
	case ScenarioSave::Failed:
		saveScenarioMessage->setText("Not saved: " + err);
		if (!tidy(title).empty())
		{
			saveStateInfo->setText("Save failed");
			diag::error("Scenarios", "Could not save the scenario", err);
		}
		break;
	case ScenarioSave::Saved:
		saveScenarioDialog->setVisible(false);
		saveStateInfo->setText("Scenario saved");
		diag::info("Scenarios", "Scenario saved", title);
		fillScenarioMenu(utf8(fileNameFor(tidy(title)).stem()));
		break;
	}
}

// Each time the menu opens, so new files appear. Scrolls to the player's file with the given name.
void Space::fillScenarioMenu(const std::string& scrollTo)
{
	scenarioRows->removeAllWidgets();
	const std::vector<Scenario> scenarios = readScenarios();
	int y = 10, target = 0;

	const auto addLabel = [&](const std::string& text, int x, int width, int height) {
		auto label = tgui::Label::create(text);
		label->setTextSize(12);
		label->setPosition(x, y);
		label->setSize(width, height);
		label->setVerticalAlignment(tgui::Label::VerticalAlignment::Center);
		label->getScrollbar()->setPolicy(tgui::Scrollbar::Policy::Never);
		label->getRenderer()->setTextColor(sf::Color::Black);
		scenarioRows->add(label);
		return label;
	};
	// Cut to the width of a button.
	const auto fitted = [&](const tgui::String& text, float width) {
		const auto fits = [&](const tgui::String& t) {
			return tgui::Text::getLineWidth(t, scenarioMenu->getInheritedFont(), 13) <= width;
		};
		tgui::String cut = text;
		while (!cut.empty() && !fits(cut == text ? cut : cut + "..."))
			cut.pop_back();
		return cut == text ? cut : cut + "...";
	};

	if (scenarios.empty())
	{
		addLabel("No scenarios found. Save files in this folder appear here:\n" + utf8(playerScenarioFolder()),
			10, MENU_WIDTH - 30, 80)->setWidgetName("scenarios_empty");
		y += 90;
	}
	for (size_t i = 0; i < scenarios.size(); ++i)
	{
		const Scenario& scenario = scenarios[i];
		if (!scenario.builtIn && (i == 0 || scenarios[i - 1].builtIn))
		{
			addLabel("Your own", 10, 145, 18)->setWidgetName("scenarios_own");
			y += 24;
		}
		if (!scenario.builtIn && lower(scenario.file()) == lower(scrollTo))
			target = y;

		const int width = scenario.description.empty() ? MENU_WIDTH - 35 : 145;
		auto button = tgui::Button::create(fitted(scenario.title, width - 10.0f));
		std::string name = scenario.file();
		std::replace(name.begin(), name.end(), ' ', '_');
		button->setWidgetName("scenario_" + name);
		button->setTextSize(13);
		button->setPosition(10, y);
		button->setSize(width, ROW_HEIGHT - 10);
		button->onPress([this, scenario]() {
			scenarioMenu->setVisible(false);
			if (planets.empty() && pending_planets.empty() && !ship.isExist())
			{
				requestedScenario = scenario;
				return;
			}
			chosenScenario = scenario;
			scenarioQuestion->setVisible(true);
			scenarioQuestion->moveToFront();
		});
		scenarioRows->add(button);
		if (!scenario.description.empty())
			addLabel(scenario.description, 165, MENU_WIDTH - 185, ROW_HEIGHT - 10);
		y += ROW_HEIGHT;
	}

	// Above the icons and the "State saved" message.
	const int room = static_cast<int>(scenarioMenu->getParent()->getSize().y) - 64 - 46 - 30 - 30;
	scenarioMenu->setClientSize({ MENU_WIDTH, 46 + std::min({ y, room, 10 + 10 * ROW_HEIGHT }) });
	scenarioMenu->setPosition("100% - width - 10", "100% - height - 64");
	scenarioRows->setVerticalScrollbarValue(target > 10 ? target - 10 : 0);
	scenarioMenu->moveToFront();
}

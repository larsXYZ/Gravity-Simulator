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
#include "test_mode.h"
#include "visualization.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#endif

namespace
{
	constexpr int MENU_WIDTH = 236;
	constexpr int ROW_HEIGHT = 18;
	constexpr int BELOW_ROWS = 65;	// description and "Save as scenario..."
	constexpr int DELETE_WIDTH = 18;	// at the end of the player's own rows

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

	// To the Recycle Bin, never deleted for good. In test mode into a folder beside the
	// scenarios, so that tests leave the user's bin alone.
	bool recycle(const std::filesystem::path& path, std::string& err)
	{
		std::error_code ec;
		if (!std::filesystem::is_regular_file(path, ec))
		{
			err = "no such file: " + utf8(path);
			return false;
		}
		if (testmode::isEnabled())
		{
			const auto bin = path.parent_path().parent_path() / "recycled";
			std::filesystem::create_directories(bin, ec);
			std::filesystem::path to = bin / path.filename();
			for (int i = 2; std::filesystem::exists(to, ec); ++i)
				to = bin / (std::to_wstring(i) + L"_" + path.filename().wstring());
			std::filesystem::rename(path, to, ec);
			if (ec)
				err = "cannot move " + utf8(path) + ": " + ec.message();
			return !ec;
		}
#ifdef _WIN32
		std::wstring from = std::filesystem::absolute(path, ec).make_preferred().wstring();
		from.push_back(L'\0'); // the list of files ends with two
		SHFILEOPSTRUCTW operation{};
		operation.hwnd = GetActiveWindow();
		operation.wFunc = FO_DELETE;
		operation.pFrom = from.c_str();
		// Windows asks before deleting for good what cannot be recycled.
		operation.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI | FOF_WANTNUKEWARNING;
		const int result = SHFileOperationW(&operation);
		if (result != 0)
		{
			err = "cannot move to the Recycle Bin (code " + std::to_string(result) + "): " + utf8(path);
			return false;
		}
		return true;
#else
		err = "deleting needs a recycle bin";
		return false;
#endif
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
	config.life_rate = loaded.life_rate;
	config.autobound = loaded.autobound;
	config.autobound_size = loaded.autobound_size;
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
	scenario_options = ScenarioOptions{ user, config };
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
	restore(&SimConfig::life_rate);
	restore(&SimConfig::autobound);
	restore(&SimConfig::autobound_size);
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

void Space::setupScenarioMenu()
{
	scenarioMenu->setVisible(false);
	scenarioMenu->setCloseBehavior(tgui::ChildWindow::CloseBehavior::Hide);
	scenarioRows->setPosition(0, 0);
	scenarioRows->setSize("100%", "100% - " + tgui::String(BELOW_ROWS));
	scenarioRows->getRenderer()->setBackgroundColor(sf::Color::Transparent);
	scenarioRows->getRenderer()->setBorders(0);
	scenarioRows->setVerticalScrollAmount(3 * ROW_HEIGHT);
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

	deleteQuestion->setSize(260, 80);
	deleteQuestion->setPosition("50% - 130", "50% - 40");
	deleteQuestion->setVisible(false);
	deleteQuestion->setCloseBehavior(tgui::ChildWindow::CloseBehavior::Hide);
	addButton(deleteQuestion, "Delete", "delete_scenario_ok", 45, [this]() {
		deleteQuestion->setVisible(false);
		std::string err;
		if (!recycle(scenarioToDelete, err))
			diag::error("Scenarios", "Could not delete the scenario", err);
		if (scenarioMenu->isVisible())
		{
			const auto scrolled = scenarioRows->getVerticalScrollbar()->getValue();
			fillScenarioMenu();
			scenarioRows->getVerticalScrollbar()->setValue(scrolled);
		}
	});
	addButton(deleteQuestion, "Cancel", "delete_scenario_cancel", 140, [this]() { deleteQuestion->setVisible(false); });

	scenarioDescription->setPosition(5, "100% - " + tgui::String(BELOW_ROWS - 3));
	scenarioDescription->setSize(MENU_WIDTH - 6, 31);
	scenarioDescription->setTextSize(12);
	scenarioDescription->getRenderer()->setTextColor(sf::Color(90, 90, 90));
	scenarioDescription->getScrollbar()->setPolicy(tgui::Scrollbar::Policy::Never);
	scenarioMenu->add(scenarioDescription);

	saveScenarioButton->setPosition(5, "100% - 27");
	saveScenarioButton->setSize(MENU_WIDTH - 10, 22);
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
	int y = 4, target = 0;
	scenarioDescription->setText("");

	// Cut to the width of a row.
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
		auto label = tgui::Label::create("No scenarios found. Save files in this folder appear here:\n" + utf8(playerScenarioFolder()));
		label->setWidgetName("scenarios_empty");
		label->setTextSize(12);
		label->setPosition(5, y);
		label->setSize(MENU_WIDTH - 10, 100);
		scenarioRows->add(label);
		y += 100;
	}
	// Both kinds in the list: a heading for each, and a thin line between them.
	const bool both = !scenarios.empty() && scenarios.front().builtIn && !scenarios.back().builtIn;
	const auto addHeading = [&](const char* text, const char* name) {
		auto label = tgui::Label::create(text);
		label->setWidgetName(name);
		label->setTextSize(12);
		label->setPosition(5, y);
		label->getRenderer()->setTextColor(sf::Color(130, 130, 130));
		scenarioRows->add(label);
		y += 18;
	};
	if (both)
		addHeading("Included", "scenarios_included");
	std::vector<std::pair<tgui::Button::Ptr, int>> deleteButtons;	// and their rows
	for (size_t i = 0; i < scenarios.size(); ++i)
	{
		const Scenario& scenario = scenarios[i];
		if (!scenario.builtIn && (i == 0 || scenarios[i - 1].builtIn))
		{
			if (both)
			{
				auto line = tgui::Panel::create({ MENU_WIDTH - 26.0f, 1 });
				line->setPosition(5, y + 8);
				line->getRenderer()->setBackgroundColor(sf::Color(190, 190, 190));
				scenarioRows->add(line, "scenarios_line");
				y += 15;
			}
			addHeading("Your own", "scenarios_own");
		}
		if (!scenario.builtIn && lower(scenario.file()) == lower(scrollTo))
			target = y;

		const int besides = scenario.builtIn ? 0 : DELETE_WIDTH;
		auto button = tgui::Button::create(fitted(scenario.title, MENU_WIDTH - 35.0f - besides));
		std::string name = scenario.file();
		std::replace(name.begin(), name.end(), ' ', '_');
		button->setWidgetName("scenario_" + name);
		button->setTextSize(13);
		button->setTextPosition({ "5", "50%" }, { 0.0f, 0.5f });
		button->setPosition(0, y);
		button->setSize(MENU_WIDTH - besides, ROW_HEIGHT);
		// Looks like the list of tools: plain rows, blue under the mouse.
		button->getRenderer()->setBorders(0);
		button->getRenderer()->setBackgroundColor(sf::Color::Transparent);
		button->getRenderer()->setBackgroundColorHover(sf::Color(0, 110, 255));
		button->getRenderer()->setTextColorHover(sf::Color::White);
		button->onMouseEnter([this, text = scenario.description]() { scenarioDescription->setText(text); });
		button->onMouseLeave([this, text = tgui::String(scenario.description)]() {
			if (scenarioDescription->getText() == text) // not yet that of the next row
				scenarioDescription->setText("");
		});
		button->onPress([this, scenario]() {
			scenarioMenu->setVisible(false);
			deleteQuestion->setVisible(false);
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

		if (!scenario.builtIn)
		{
			auto remove = tgui::Button::create("x");
			remove->setWidgetName("delete_scenario_" + name);
			remove->setTextSize(13);
			remove->setSize(DELETE_WIDTH, ROW_HEIGHT);
			remove->getRenderer()->setBorders(0);
			remove->getRenderer()->setBackgroundColor(sf::Color::Transparent);
			remove->getRenderer()->setTextColor(sf::Color(150, 150, 150));
			remove->getRenderer()->setBackgroundColorHover(sf::Color(200, 70, 70));
			remove->getRenderer()->setTextColorHover(sf::Color::White);
			remove->onPress([this, path = scenario.path, title = fitted(scenario.title, 150.0f)]() {
				scenarioToDelete = path;
				scenarioQuestion->setVisible(false);
				deleteQuestion->setTitle("Delete \"" + title + "\"?");
				deleteQuestion->setVisible(true);
				deleteQuestion->moveToFront();
			});
			scenarioRows->add(remove);
			deleteButtons.push_back({ remove, y });
		}
		y += ROW_HEIGHT;
	}

	// Above the icons and the "State saved" message.
	const int room = static_cast<int>(scenarioMenu->getParent()->getSize().y) - 64 - BELOW_ROWS - 60;
	const int height = std::min({ y + 2, room, 16 * ROW_HEIGHT });
	scenarioMenu->setClientSize({ MENU_WIDTH, BELOW_ROWS + height });
	// Left of the scrollbar, when there is one.
	const float right = MENU_WIDTH - (y + 2 > height ? scenarioRows->getVerticalScrollbar()->getWidth() : 0.0f);
	for (const auto& [button, row] : deleteButtons)
		button->setPosition(right - DELETE_WIDTH, row);
	scenarioMenu->setPosition("100% - width - 10", "100% - height - 64");
	scenarioRows->setVerticalScrollbarValue(target > 5 * ROW_HEIGHT ? target - 5 * ROW_HEIGHT : 0);
	scenarioMenu->moveToFront();
}

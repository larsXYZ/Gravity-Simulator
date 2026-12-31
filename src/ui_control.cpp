#include "ui_control.h"
#include "input.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <optional>
#include <set>

namespace
{
	struct NamedWidget
	{
		std::string name;
		tgui::Widget::Ptr widget;
	};

	template <typename T>
	std::shared_ptr<T> as(const tgui::Widget::Ptr& widget)
	{
		return std::dynamic_pointer_cast<T>(widget);
	}

	std::string quoted(const std::string& text)
	{
		std::string out = "\"";
		for (const char c : text)
		{
			if (c == '\n') { out += "\\n"; continue; }
			if (c == '\t') { out += "\\t"; continue; }
			if (c == '"' || c == '\\') out += '\\';
			if (static_cast<unsigned char>(c) >= 0x20) out += c;
		}
		return out + "\"";
	}

	std::string number(double value)
	{
		std::ostringstream out;
		out.precision(9);
		out << value;
		return out.str();
	}

	std::string textOf(const tgui::Widget::Ptr& widget)
	{
		if (const auto button = as<tgui::ButtonBase>(widget)) return button->getText().toStdString();
		if (const auto box = as<tgui::RadioButton>(widget)) return box->getText().toStdString(); // also check boxes
		if (const auto label = as<tgui::Label>(widget)) return label->getText().toStdString();
		if (const auto edit = as<tgui::EditBox>(widget)) return edit->getText().toStdString();
		if (const auto area = as<tgui::TextArea>(widget)) return area->getText().toStdString();
		if (const auto window = as<tgui::ChildWindow>(widget)) return window->getTitle().toStdString();
		return "";
	}

	// What can be chosen in a list, or nothing when it is not a list. A table row
	// is its cells with tabs between them.
	std::optional<std::vector<std::string>> itemsOf(const tgui::Widget::Ptr& widget)
	{
		std::vector<std::string> items;
		if (const auto list = as<tgui::ListBox>(widget))
			for (const auto& item : list->getItems()) items.push_back(item.toStdString());
		else if (const auto combo = as<tgui::ComboBox>(widget))
			for (const auto& item : combo->getItems()) items.push_back(item.toStdString());
		else if (const auto tabs = as<tgui::Tabs>(widget))
			for (size_t i = 0; i < tabs->getTabsCount(); ++i) items.push_back(tabs->getText(i).toStdString());
		else if (const auto table = as<tgui::ListView>(widget))
			for (const auto& row : table->getItemRows())
			{
				std::string cells;
				for (size_t i = 0; i < row.size(); ++i) cells += (i ? "\t" : "") + row[i].toStdString();
				items.push_back(cells);
			}
		else
			return std::nullopt;
		return items;
	}

	int selectedItem(const tgui::Widget::Ptr& widget)
	{
		if (const auto list = as<tgui::ListBox>(widget)) return list->getSelectedItemIndex();
		if (const auto combo = as<tgui::ComboBox>(widget)) return combo->getSelectedItemIndex();
		if (const auto tabs = as<tgui::Tabs>(widget)) return tabs->getSelectedIndex();
		if (const auto table = as<tgui::ListView>(widget)) return table->getSelectedItemIndex();
		return -1;
	}

	std::string valueOf(const tgui::Widget::Ptr& widget)
	{
		if (const auto box = as<tgui::RadioButton>(widget)) return box->isChecked() ? "1" : "0";
		if (const auto picture = as<tgui::Picture>(widget); picture && picture->hasUserData()) // a speed button
			return picture->getUserData<tgui::String>().toStdString();
		if (const auto slider = as<tgui::Slider>(widget)) return number(slider->getValue());
		if (const auto items = itemsOf(widget))
		{
			const int selected = selectedItem(widget);
			return selected >= 0 && selected < static_cast<int>(items->size()) ? (*items)[selected] : "";
		}
		return textOf(widget);
	}

	// By text (a table row also by its first cell), else by number from 0.
	int findItem(const std::vector<std::string>& items, const std::string& wanted)
	{
		for (size_t i = 0; i < items.size(); ++i)
			if (items[i] == wanted || items[i].substr(0, items[i].find('\t')) == wanted)
				return static_cast<int>(i);
		std::istringstream in(wanted);
		int index;
		return in >> index && in.eof() && index >= 0 && index < static_cast<int>(items.size()) ? index : -1;
	}

	// The given name, else one made from the text or the kind of widget.
	std::string nameOf(const tgui::Widget::Ptr& widget)
	{
		std::string name = widget->getWidgetName().toStdString();
		if (!name.empty())
			return name;
		for (const unsigned char c : textOf(widget))
		{
			if (std::isalnum(c)) name += static_cast<char>(std::tolower(c));
			else if (!name.empty() && name.back() != '_') name += '_';
		}
		while (!name.empty() && name.back() == '_') name.pop_back();
		return name.empty() ? tgui::String(widget->getWidgetType()).toLower().toStdString() : name;
	}

	void collect(const std::vector<tgui::Widget::Ptr>& widgets, std::set<std::string>& used, std::vector<NamedWidget>& out)
	{
		for (const auto& widget : widgets)
		{
			if (!widget->isVisible())
				continue;
			const std::string base = nameOf(widget);
			std::string name = base;
			for (int i = 2; !used.insert(name).second; ++i)
				name = base + "_" + std::to_string(i);
			out.push_back({ name, widget });
			if (const auto container = as<tgui::Container>(widget))
				collect(container->getWidgets(), used, out);
		}
	}

	std::string listJson(const std::vector<NamedWidget>& widgets)
	{
		std::string out = "[";
		for (const auto& [name, widget] : widgets)
		{
			const auto position = widget->getAbsolutePosition();
			const auto size = widget->getSize();
			out += out.size() > 1 ? "," : "";
			out += "{\"name\":" + quoted(name) + ",\"kind\":" + quoted(tgui::String(widget->getWidgetType()).toStdString())
				+ ",\"x\":" + number(position.x) + ",\"y\":" + number(position.y)
				+ ",\"width\":" + number(size.x) + ",\"height\":" + number(size.y)
				+ ",\"enabled\":" + (widget->isEnabled() ? "true" : "false")
				+ ",\"text\":" + quoted(textOf(widget)) + ",\"value\":" + quoted(valueOf(widget));
			if (const auto slider = as<tgui::Slider>(widget))
				out += ",\"min\":" + number(slider->getMinimum()) + ",\"max\":" + number(slider->getMaximum());
			if (const auto items = itemsOf(widget))
			{
				out += ",\"items\":[";
				for (size_t i = 0; i < items->size(); ++i)
					out += (i ? "," : "") + quoted((*items)[i]);
				out += "]";
			}
			out += "}";
		}
		return out + "]";
	}

	// Moves the mouse there and clicks, unless something else is in the way.
	std::string click(tgui::Gui& gui, const tgui::Widget::Ptr& widget, tgui::Vector2f position)
	{
		const tgui::Vector2f size = gui.getView().getSize();
		if (position.x < 0 || position.y < 0 || position.x >= size.x || position.y >= size.y)
			return "ERR outside the window";
		if (const auto hit = gui.getWidgetAtPos(position, true))
		{
			const tgui::Widget* w = hit.get();
			while (w && w != widget.get())
				w = w->getParent();
			if (!w)
				return "ERR covered by " + nameOf(hit);
		}

		const auto pixel = gui.mapCoordsToPixel(position);
		input::queueMouseMove({ static_cast<int>(pixel.x), static_cast<int>(pixel.y) });
		input::queueMouseButton(sf::Mouse::Left, true);
		input::queueMouseButton(sf::Mouse::Left, false);
		return "OK";
	}

	std::string clickWidget(tgui::Gui& gui, const tgui::Widget::Ptr& widget)
	{
		return click(gui, widget, widget->getAbsolutePosition(widget->getSize() / 2.f));
	}

	std::string clickItem(tgui::Gui& gui, const tgui::Widget::Ptr& widget, int index)
	{
		// Scrolls to the item if needed and gives its middle, from the top of the list.
		const auto middle = [index](auto* scrollbar, unsigned int itemHeight, float viewHeight)
		{
			const float top = static_cast<float>(index * itemHeight);
			const float scrolled = static_cast<float>(scrollbar->getValue());
			if (top < scrolled || top + itemHeight > scrolled + viewHeight)
				scrollbar->setValue(static_cast<unsigned int>(std::max(0.f, top + itemHeight - viewHeight)));
			return top + itemHeight / 2.f - scrollbar->getValue();
		};

		const tgui::Vector2f size = widget->getSize();
		float y = 0;
		if (const auto list = as<tgui::ListBox>(widget))
		{
			const auto borders = list->getSharedRenderer()->getBorders();
			const auto padding = list->getSharedRenderer()->getPadding();
			const float top = borders.getTop() + padding.getTop();
			y = top + middle(list->getScrollbar(), list->getItemHeight(),
				size.y - top - borders.getBottom() - padding.getBottom());
		}
		else if (const auto table = as<tgui::ListView>(widget))
		{
			const auto borders = table->getSharedRenderer()->getBorders();
			const auto padding = table->getSharedRenderer()->getPadding();
			const float top = borders.getTop() + padding.getTop() + table->getCurrentHeaderHeight();
			y = top + middle(table->getVerticalScrollbar(), table->getItemHeight(),
				size.y - top - borders.getBottom() - padding.getBottom());
		}
		else
			return "ERR only the items of a list or table can be clicked, use UI SET";
		return click(gui, widget, widget->getAbsolutePosition({ size.x / 2.f, y }));
	}

	std::string closeWindow(tgui::Gui& gui, const tgui::Widget::Ptr& widget)
	{
		const auto window = as<tgui::ChildWindow>(widget);
		if (!window || !(window->getTitleButtons() & tgui::ChildWindow::TitleButton::Close))
			return "ERR has no close button";
		// TGUI keeps the button to itself: a square of 0.8 times the title bar, see ChildWindow::updateTitleBarHeight.
		const auto* style = window->getSharedRenderer();
		const float bar = style->getTitleBarHeight();
		return click(gui, widget, widget->getAbsolutePosition({
			style->getBorders().getLeft() + window->getClientSize().x - style->getDistanceToSide() - bar * 0.4f,
			style->getBorders().getTop() + bar / 2.f }));
	}

	std::string setValue(tgui::Gui& gui, const tgui::Widget::Ptr& widget, const std::string& value)
	{
		if (const auto box = as<tgui::RadioButton>(widget))
		{
			if (value != "0" && value != "1")
				return "ERR expected 0 or 1";
			return box->isChecked() == (value == "1") ? "OK" : clickWidget(gui, widget);
		}
		if (const auto slider = as<tgui::Slider>(widget))
		{
			std::istringstream in(value);
			float v;
			if (!(in >> v) || !in.eof() || !(v >= slider->getMinimum() && v <= slider->getMaximum()))
				return "ERR range " + number(slider->getMinimum()) + ".." + number(slider->getMaximum());
			slider->setValue(v);
			return "OK";
		}
		if (const auto items = itemsOf(widget))
		{
			const int index = findItem(*items, value);
			if (index < 0)
				return "ERR no such item";
			if (const auto combo = as<tgui::ComboBox>(widget))
				combo->setSelectedItemByIndex(index);
			else if (const auto tabs = as<tgui::Tabs>(widget))
				tabs->select(index);
			else
				return clickItem(gui, widget, index);
			return "OK";
		}
		if (as<tgui::EditBox>(widget))
		{
			// Click it, select the old text, type the new one, press Enter.
			const std::string reply = clickWidget(gui, widget);
			if (reply != "OK")
				return reply;
			input::queueKey(sf::Keyboard::LControl, true);
			input::queueKey(sf::Keyboard::A, true);
			input::queueKey(sf::Keyboard::A, false);
			input::queueKey(sf::Keyboard::LControl, false);
			if (value.empty())
			{
				input::queueKey(sf::Keyboard::Backspace, true);
				input::queueKey(sf::Keyboard::Backspace, false);
			}
			else
				input::queueText(sf::String::fromUtf8(value.begin(), value.end()));
			input::queueKey(sf::Keyboard::Enter, true);
			input::queueKey(sf::Keyboard::Enter, false);
			return "OK";
		}
		return "ERR has no value to set";
	}
}

std::string uicontrol::inputCommand(const std::string& command, std::istringstream& args)
{
	std::string word, extra;
	if (command != "MOUSE")
	{
		args >> word;
		const auto key = input::keyFromName(word);
		if (key == sf::Keyboard::Unknown || args >> extra)
			return "ERR unknown key";
		if (command == "KEYTAP")
			input::queueKeyTap(key);
		else
			input::queueKey(key, command == "KEYDOWN");
		return "OK";
	}

	args >> word;
	if (word == "MOVE")
	{
		int x, y;
		if (!(args >> x >> y) || args >> extra)
			return "ERR expected MOVE <x> <y>";
		input::queueMouseMove({ x, y });
		return "OK";
	}
	if (word == "WHEEL")
	{
		float delta;
		if (!(args >> delta) || args >> extra || !std::isfinite(delta) || delta == 0)
			return "ERR expected WHEEL <delta>";
		input::queueMouseWheel(delta);
		return "OK";
	}
	if (word == "DOWN" || word == "UP" || word == "CLICK")
	{
		std::string name;
		if (!(args >> name) && word == "CLICK")
			name = "LEFT";
		sf::Mouse::Button button;
		if (name == "LEFT") button = sf::Mouse::Left;
		else if (name == "RIGHT") button = sf::Mouse::Right;
		else if (name == "MIDDLE") button = sf::Mouse::Middle;
		else return "ERR expected LEFT, RIGHT or MIDDLE";
		if (args >> extra)
			return "ERR invalid args";
		if (word != "UP") input::queueMouseButton(button, true);
		if (word != "DOWN") input::queueMouseButton(button, false);
		return "OK";
	}
	return "ERR expected MOVE, DOWN, UP, CLICK or WHEEL";
}

std::string uicontrol::uiCommand(std::istringstream& args, tgui::Gui& gui, bool guiShown)
{
	std::string action, name, value;
	args >> action >> name;
	std::getline(args >> std::ws, value);

	std::vector<NamedWidget> widgets;
	std::set<std::string> used;
	if (guiShown)
		collect(gui.getWidgets(), used, widgets);
	if (action == "LIST")
		return listJson(widgets);
	if (action != "GET" && action != "SET" && action != "CLICK" && action != "CLOSE")
		return "ERR expected LIST, GET, SET, CLICK or CLOSE";

	const auto match = std::find_if(widgets.begin(), widgets.end(), [&](const NamedWidget& w) { return w.name == name; });
	if (match == widgets.end())
		return "ERR no visible widget " + name;
	const auto& widget = match->widget;
	if (action == "GET")
		return valueOf(widget);
	if (!widget->isEnabled())
		return "ERR disabled";
	if (action == "SET")
		return setValue(gui, widget, value);
	if (action == "CLOSE")
		return closeWindow(gui, widget);
	if (value.empty())
		return clickWidget(gui, widget);

	const auto items = itemsOf(widget);
	const int index = items ? findItem(*items, value) : -1;
	return index < 0 ? "ERR no such item" : clickItem(gui, widget, index);
}

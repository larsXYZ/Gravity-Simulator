#include "diagnostics_ui.h"
#include "space.h"
#include "console.h"
#include "input.h"
#include "test_mode.h"
#include "pixel_view.h"

#include <algorithm>
#include <string>

namespace
{
	const sf::Color kWarnColor(255, 170, 40);
	const sf::Color kErrorColor(220, 60, 60);
	constexpr float kWarnToastSeconds = 4.0f;
	constexpr float kErrorToastSeconds = 8.0f;
	constexpr float kToastHeight = 48.0f;
	constexpr size_t kMaxPendingAlerts = 16;

	std::string truncateText(std::string s, size_t maxLen)
	{
		for (char& c : s)
		{
			if (c == '\n' || c == '\r' || c == '\t')
				c = ' ';
		}
		if (s.size() > maxLen)
		{
			s.resize(maxLen > 3 ? maxLen - 3 : maxLen);
			s += "...";
		}
		return s;
	}

	std::string toastPrefix(diag::Level level)
	{
		return level == diag::Level::Error ? "Error: " : "Warning: ";
	}

	sf::Color levelColor(diag::Level level)
	{
		return level == diag::Level::Error ? kErrorColor : kWarnColor;
	}
}

DiagnosticsUi::DiagnosticsUi(tgui::Gui& gui, sf::RenderWindow& window, Space& space)
	: gui_(gui), window_(window), space_(&space)
{
}

void DiagnosticsUi::init()
{
	if (initialized_)
		return;
	initialized_ = true;

	// --- Toast (top-center, non-blocking) ------------------------------------
	toastPanel_ = tgui::Panel::create();
	toastPanel_->setVisible(false);
	toastPanel_->getRenderer()->setBackgroundColor(sf::Color(20, 20, 20, 235));
	toastPanel_->getRenderer()->setBorders(2);
	toastPanel_->getRenderer()->setBorderColor(kWarnColor);

	toastLabel_ = tgui::Label::create();
	toastLabel_->setTextSize(13);
	toastLabel_->setPosition(12, 7);
	toastLabel_->getRenderer()->setTextColor(sf::Color::White);
	toastPanel_->add(toastLabel_, "toast_text");

	toastDismiss_ = tgui::Button::create("");
	toastDismiss_->setPosition(0, 0);
	toastDismiss_->getRenderer()->setBackgroundColor(sf::Color::Transparent);
	toastDismiss_->getRenderer()->setBackgroundColorHover(sf::Color(255, 255, 255, 15));
	toastDismiss_->getRenderer()->setBackgroundColorDown(sf::Color(255, 255, 255, 25));
	toastDismiss_->getRenderer()->setBorderColor(sf::Color::Transparent);
	toastDismiss_->getRenderer()->setBorderColorHover(sf::Color::Transparent);
	toastDismiss_->getRenderer()->setBorderColorDown(sf::Color::Transparent);
	toastDismiss_->setTextSize(1);
	toastDismiss_->onPress([this]() { dismissCurrentToast(); });
	toastPanel_->add(toastDismiss_, "toast_dismiss");

	gui_.add(toastPanel_, "toast");

	// --- Unseen badge (above the Options cog) --------------------------------
	badge_ = tgui::Button::create("1");
	badge_->setSize(22, 22);
	// Centered above the 25x25 Options cog ("100% - 35", "100% - 33"), 6px gap.
	badge_->setPosition("100% - 34", "100% - 61");
	badge_->setTextSize(11);
	badge_->getRenderer()->setTextColor(sf::Color::White);
	badge_->getRenderer()->setBackgroundColor(kErrorColor);
	badge_->getRenderer()->setBackgroundColorHover(sf::Color(240, 90, 90));
	badge_->getRenderer()->setBackgroundColorDown(sf::Color(190, 45, 45));
	badge_->getRenderer()->setBorderColor(sf::Color(30, 30, 30, 200));
	badge_->getRenderer()->setBorderColorHover(sf::Color(30, 30, 30, 200));
	badge_->getRenderer()->setBorderColorDown(sf::Color(30, 30, 30, 200));
	badge_->getRenderer()->setBorders(1);
	badge_->getRenderer()->setRoundedBorderRadius(11);
	badge_->setVisible(false);
	badge_->onPress([this]() { openWindow(); });
	gui_.add(badge_, "diagnostics_badge");

	// --- Diagnostics window (white ChildWindow, like System Insight) ---------
	diagWindow_ = tgui::ChildWindow::create("Diagnostics");
	diagWindow_->setClientSize({ 580, 320 });
	diagWindow_->setPosition("50% - 290", "50% - 170");
	diagWindow_->setVisible(false);
	diagWindow_->setResizable(true);
	diagWindow_->setCloseBehavior(tgui::ChildWindow::CloseBehavior::Hide);

	logText_ = tgui::TextArea::create();
	logText_->setPosition(10, 8);
	logText_->setSize("100% - 20", "100% - 64");
	logText_->setTextSize(12);
	logText_->setReadOnly(true);
	logText_->getRenderer()->setTextColor(sf::Color::Black);
	logText_->getRenderer()->setBackgroundColor(sf::Color(250, 250, 250));
	diagWindow_->add(logText_, "diagnostics_log");

	showConsoleCheckBox_ = tgui::CheckBox::create("Show console window");
	showConsoleCheckBox_->setPosition(10, "100% - 33");
	showConsoleCheckBox_->setTextSize(12);
	showConsoleCheckBox_->getRenderer()->setTextColor(sf::Color::Black);
	showConsoleCheckBox_->onChange([this](bool checked) {
		if (syncingConsole_ || !space_)
			return;
		space_->config.show_console = checked;
		console::apply(checked);
		space_->saveOptions();
	});
	diagWindow_->add(showConsoleCheckBox_, "show_console");

	copyButton_ = tgui::Button::create("Copy");
	copyButton_->setPosition("100% - 196", "100% - 34");
	copyButton_->setSize(88, 24);
	copyButton_->setTextSize(12);
	copyButton_->onPress([this]() {
		if (testmode::isEnabled())
			return; // the clipboard belongs to the user
		const std::string text = diag::formatAll();
		sf::Clipboard::setString(sf::String::fromUtf8(text.begin(), text.end()));
	});
	diagWindow_->add(copyButton_, "diagnostics_copy");

	clearButton_ = tgui::Button::create("Clear");
	clearButton_->setPosition("100% - 100", "100% - 34");
	clearButton_->setSize(88, 24);
	clearButton_->setTextSize(12);
	clearButton_->onPress([this]() {
		diag::clear();
		pendingAlerts_.clear();
		lastAlertRevision_ = diag::alertRevision();
		dismissCurrentToast();
		refreshLog();
		refreshBadge(diag::snapshot());
	});
	diagWindow_->add(clearButton_, "diagnostics_clear");

	gui_.add(diagWindow_, "diagnostics");

	// Font for the F1-hidden fallback strip. On normal runs this succeeds
	// silently; if the font is missing, TGUI startup already failed earlier.
	fallbackFontLoaded_ = diag::loadAppFont(fallbackFont_);

	// Show any diagnostics queued before the GUI existed.
	lastAlertRevision_ = 0;
	lastRevision_ = 0;
	frameClock_.restart();
	update(*space_);
}

void DiagnosticsUi::layoutToast()
{
	const sf::Vector2u winSize = window_.getSize();
	const float w = std::min(560.0f, std::max(260.0f, static_cast<float>(winSize.x) * 0.8f));
	const float x = (static_cast<float>(winSize.x) - w) * 0.5f;
	toastPanel_->setSize(w, kToastHeight);
	toastLabel_->setMaximumTextWidth(w - 24.0f);
	toastLabel_->setSize(w - 24.0f, kToastHeight - 14.0f);
	toastDismiss_->setSize(w, kToastHeight);
	placeToast();
}

// At the top centre, but below the speed buttons where the window is too narrow for both.
void DiagnosticsUi::placeToast()
{
	const float winWidth = static_cast<float>(window_.getSize().x);
	const float w = toastPanel_->getSize().x;
	const float x = std::max(0.0f, (winWidth - w) * 0.5f);
	const tgui::Widget::Ptr buttons = gui_.get("speed_buttons");
	const bool covers = buttons && space_->config.show_gui && x + w > buttons->getPosition().x - 5.0f;
	toastPanel_->setPosition(x, covers ? buttons->getPosition().y + buttons->getSize().y + 5.0f : 10.0f);
}

void DiagnosticsUi::startNextToast()
{
	if (pendingAlerts_.empty())
		return;
	currentAlert_ = std::move(pendingAlerts_.front());
	pendingAlerts_.pop_front();
	toastActive_ = true;
	toastTimer_ = (currentAlert_.level == diag::Level::Error) ? kErrorToastSeconds : kWarnToastSeconds;

	layoutToast();
	toastPanel_->getRenderer()->setBorderColor(levelColor(currentAlert_.level));

	std::string text = toastPrefix(currentAlert_.level) + truncateText(currentAlert_.message, 120);
	if (!currentAlert_.detail.empty())
		text += "\n" + truncateText(currentAlert_.detail, 130);
	toastLabel_->setText(text);
	toastLabel_->setPosition(12, currentAlert_.detail.empty() ? 14 : 7);
	toastPanel_->setVisible(true);
	gui_.moveWidgetToFront(toastPanel_);
}

void DiagnosticsUi::dismissCurrentToast()
{
	if (!toastActive_)
		return;
	toastActive_ = false;
	if (toastPanel_)
		toastPanel_->setVisible(false);
	if (!pendingAlerts_.empty())
		startNextToast();
}

void DiagnosticsUi::refreshLog()
{
	if (!logText_)
		return;
	std::string text = diag::formatAll();
	if (text.empty())
		text = "No diagnostics recorded.";
	logText_->setText(text);
}

void DiagnosticsUi::refreshBadge(const diag::Snapshot& snap)
{
	if (!badge_)
		return;
	int unseen = 0;
	bool hasError = false;
	for (const auto& e : snap.entries)
	{
		if (e.unseen && e.level != diag::Level::Info)
		{
			++unseen;
			if (e.level == diag::Level::Error)
				hasError = true;
		}
	}
	if (unseen <= 0)
	{
		badge_->setVisible(false);
		return;
	}
	badge_->setText(unseen > 99 ? "99+" : std::to_string(unseen));
	badge_->getRenderer()->setBackgroundColor(hasError ? kErrorColor : kWarnColor);
	badge_->getRenderer()->setBackgroundColorHover(hasError ? sf::Color(240, 90, 90) : sf::Color(255, 190, 80));
	badge_->getRenderer()->setBackgroundColorDown(hasError ? sf::Color(190, 45, 45) : sf::Color(210, 140, 30));
	badge_->setVisible(true);
}

void DiagnosticsUi::update(Space& space)
{
	if (!initialized_)
		return;
	space_ = &space;
	if (showConsoleCheckBox_ && showConsoleCheckBox_->isChecked() != space.config.show_console)
	{
		syncingConsole_ = true;
		showConsoleCheckBox_->setChecked(space.config.show_console);
		syncingConsole_ = false;
	}
	const float dtSeconds = std::min(frameClock_.restart().asSeconds(), 0.5f);

	// Pull newly queued alerts (also picks up startup errors queued before GUI).
	const uint64_t ar = diag::alertRevision();
	if (ar != lastAlertRevision_)
	{
		lastAlertRevision_ = ar;
		for (auto& a : diag::takeAlerts())
			pendingAlerts_.push_back(std::move(a));
		while (pendingAlerts_.size() > kMaxPendingAlerts)
			pendingAlerts_.pop_front();
	}

	// Toast timer / hover pause / auto-dismiss.
	if (toastActive_)
	{
		placeToast(); // F1 or a new window size may have changed the place
		const sf::Vector2i mp = input::mousePosition(window_);
		const bool hovered = toastPanel_->isVisible() &&
			toastPanel_->isMouseOnWidget(sf::Vector2f(static_cast<float>(mp.x), static_cast<float>(mp.y)));
		if (!hovered)
		{
			toastTimer_ -= dtSeconds;
			if (toastTimer_ <= 0.0f)
				dismissCurrentToast();
		}
	}
	if (!toastActive_ && !pendingAlerts_.empty())
		startNextToast();

	// Badge / log content only refresh when the logger revision changes.
	const uint64_t rev = diag::revision();
	if (rev != lastRevision_)
	{
		lastRevision_ = rev;
		const diag::Snapshot snap = diag::snapshot();
		refreshBadge(snap);
		if (diagWindow_ && diagWindow_->isVisible())
			refreshLog();
	}
}

void DiagnosticsUi::openWindow()
{
	if (!initialized_ || !diagWindow_)
		return;
	diagWindow_->setVisible(true);
	gui_.moveWidgetToFront(diagWindow_);
	if (space_ && showConsoleCheckBox_ && showConsoleCheckBox_->isChecked() != space_->config.show_console)
	{
		syncingConsole_ = true;
		showConsoleCheckBox_->setChecked(space_->config.show_console);
		syncingConsole_ = false;
	}
	refreshLog();
	diag::markAllSeen();
	refreshBadge(diag::snapshot());
}

void DiagnosticsUi::drawFallback(sf::RenderWindow& window)
{
	if (!toastActive_ || !fallbackFontLoaded_)
		return;

	const sf::Vector2u winSize = window.getSize();
	const sf::View previousView = window.getView();
	window.setView(pixelView(window));

	const float w = std::min(560.0f, std::max(260.0f, static_cast<float>(winSize.x) * 0.8f));
	const float x = std::max(0.0f, (static_cast<float>(winSize.x) - w) * 0.5f);
	const float y = 10.0f;

	sf::RectangleShape bg(sf::Vector2f(w, kToastHeight));
	bg.setPosition(x, y);
	bg.setFillColor(sf::Color(20, 20, 20, 235));
	bg.setOutlineColor(levelColor(currentAlert_.level));
	bg.setOutlineThickness(-2.0f);
	window.draw(bg);

	std::string text = toastPrefix(currentAlert_.level) + truncateText(currentAlert_.message, 64);
	if (!currentAlert_.detail.empty())
		text += "  (" + truncateText(currentAlert_.detail, 54) + ")";

	sf::Text sfText;
	sfText.setFont(fallbackFont_);
	sfText.setCharacterSize(13);
	sfText.setFillColor(sf::Color::White);
	sfText.setString(sf::String::fromUtf8(text.begin(), text.end()));
	sfText.setPosition(x + 12.0f, y + 15.0f);
	window.draw(sfText);

	window.setView(previousView);
}

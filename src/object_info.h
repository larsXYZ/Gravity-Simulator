#pragma once

#include "SFML/Graphics/RenderWindow.hpp"
#include "SFML/Graphics/Text.hpp"
#include <TGUI/TGUI.hpp>
#include <TGUI/Backend/SFML-Graphics.hpp>
#include <string>
#include <optional>
#include <vector>
#include "lagrange.h"
#include "planet_words.h"
#include "sim_objects/celestial_body.h"

class Space;

// The body that pulls `target` hardest, or -1. The same as its strongest attractor in the
// simulation, which is only known after an update.
int findStrongestAttractor(const std::vector<Planet>& planets, const Planet& target);

// Keeps showing the same partner while two are about equally strong.
class SteadyPartner
{
public:
	static constexpr double SWITCH_SECONDS = 0.5;

	int get() const { return current; }
	void clear() { current = rival = -1; }
	// `strongest` is the best partner now, `seconds` the time since the last call.
	void update(int strongest, bool currentExists, double seconds);

private:
	int current{ -1 };
	int rival{ -1 };
	double rivalSeconds{ 0.0 };
};

struct LagrangePair
{
	int primaryId;
	int secondaryId;
	double distance;
	std::array<lagrange::Point, 5> points; // L1..L5
};

class ObjectInfo
{
	int target_id{ -1 };
	int selection_number{ 0 };
	sf::Font font;
	sf::Text text;
	
	tgui::ChildWindow::Ptr panel;
	tgui::EditBox::Ptr nameBox;
	tgui::EditBox::Ptr massBox;
	tgui::EditBox::Ptr tempBox;
	tgui::EditBox::Ptr xBox;
	tgui::EditBox::Ptr yBox;
	tgui::EditBox::Ptr vxBox;
	tgui::EditBox::Ptr vyBox;
	tgui::EditBox::Ptr atmoBox;
	// A list that can tell whether it is open. Setting its choice then would take back a click in it.
	struct OpenableList : tgui::ComboBox
	{
		bool isOpen() const { return m_listBox->isVisible(); }
	};
	std::shared_ptr<OpenableList> lifeLevelSelector;

	// What a world is made of: a list of kinds, and a recipe with one slider for each ingredient.
	struct PartRow
	{
		tgui::Label::Ptr label;
		tgui::Slider::Ptr slider;
	};
	tgui::Label::Ptr m_madeOfLabel;
	std::shared_ptr<OpenableList> m_madeOfSelector;
	tgui::Label::Ptr m_noneLabel, m_muchLabel;	// ends of the sliders
	std::vector<PartRow> m_partRows;
	float m_madeOfY{ 0.0f };			// where these rows start in the panel
	bool m_kindsShown{ true }, m_partsShown{ true };
	double m_recipeTotal{ 1.0 };		// all amounts of the sliders together, see composition.h
	int m_draggedPart{ -1 };
	bool m_recipeUsed{ false };			// a slider was moved since the body was selected

	struct InfoRow
	{
		tgui::Label::Ptr label;
		tgui::Label::Ptr value;
		std::string labelText;
		std::string valueText;
	};

	tgui::ChildWindow::Ptr m_infoWindow;
	tgui::Button::Ptr m_followButton;
	tgui::Label::Ptr m_infoNameLabel;
	tgui::Label::Ptr m_infoDescLabel;
	tgui::Panel::Ptr m_infoSepStats;
	tgui::Panel::Ptr m_infoSepLife;
	tgui::Label::Ptr m_infoFlavorLabel;
	std::vector<InfoRow> m_infoRows;
	std::string m_infoNameText;
	std::string m_infoDescText;
	std::string m_infoFlavorText;
	bool m_infoLaidOut{ false };
	sf::Vector2f m_infoAnchor;	// where the window was last put; elsewhere: the user dragged it
	PlanetWords::Memory m_words;	// of the shown world

	bool ignore_change_signals{ false };
	Space* m_space{ nullptr };
	mutable sf::Clock m_lastInteractionClock;
	SteadyPartner m_partner;
	sf::Clock m_partnerClock;

	void update_info_text();
	void setupMadeOf();
	void layoutMadeOf(bool kinds, bool parts);
	void updateMadeOf(const Planet& target);
	void chooseKind(WorldClass kind);
	void movePart(Composition::Part part, double position);
	std::string wrapAir(std::string air);
	sf::Vector2f anchorPosition() const;
	void close();

public:
	ObjectInfo();

	bool is_active() const;
	int get_target_id() const { return target_id; }
	// Another number for every new selection, also of the same body.
	int getSelectionNumber() const { return selection_number; }
	// The other body of the pair: its line, distance, orbit, Roche limit and Lagrange points.
	int getPartnerId() const { return m_partner.get(); }
	void updatePartner(Space& space);
	// Nothing without a selected body or a partner.
	std::optional<LagrangePair> lagrangePair(const Space& space) const;
	void deactivate();
	// The F key: stops following; else follows the shown body, or with none shown the player's ship.
	void toggleFollow();
	void activate(int new_target_id);
	void set_visible(bool visible);
	void render(Space& space, sf::RenderWindow & window);
	
	void setup(Space& space, tgui::Gui& gui);
	void update_ui_values(Space& space, sf::RenderWindow& window);
	
	bool is_focused(sf::RenderWindow& window) const;
	// A text box of the editor has the keyboard.
	bool is_typing() const;
};
#include "user_functions.h"

#include "space.h"
#include "diagnostics.h"
#include "input.h"
#include "physics_utils.h"
#include "roche_limit.h"
#include "StringConstants.h"
#include "visualization.h"
#include "pixel_view.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
#include <sstream>


FunctionType getSelectedFunction(tgui::ListBox::Ptr listbox)
{
	const auto selected_label = listbox->getSelectedItem();

	const auto match = std::find_if(function_info.begin(), function_info.end(),
		[&selected_label](auto function)
		{
			return function.label == selected_label;
		});

	if (match == function_info.end())
		return FunctionType::NO_FUNCTION;

	return match->type;
}

void fillFunctionGUIDropdown(tgui::ListBox::Ptr listbox)
{
	for (const auto& function : function_info)
		listbox->addItem(function.label);
	listbox->setSelectedItemByIndex(0);
}

void setFunctionGUIFromHotkeys(tgui::ListBox::Ptr listbox, const sf::Event& event)
{
	if (event.type != sf::Event::KeyPressed)
		return;

	for (const auto& function : function_info)
	{
		if (event.key.code == function.hotkey)
			listbox->setSelectedItem(function.label);
	}
}

// Of the body the tools add. The slider only knows floats: 4.99 would be 4.9899998.
double newMass(const FunctionContext& context)
{
	return std::round(context.mass_slider->getValue() * 100.0) / 100.0;
}

// Shown for rocky and terrestrial worlds, between the type and the mass.
void showMadeOf(const FunctionContext& context)
{
	const auto type = context.object_type_selector->getSelectedItem();
	const bool shown = type == StringConstants::PLANET_ROCKY || type == StringConstants::PLANET_TERRESTRIAL;
	if (shown == context.made_of_selector->isVisible())
		return;
	context.made_of_selector->setVisible(shown);
	context.mass_slider->setPosition(5, tgui::bindBottom(shown ? context.made_of_selector : context.object_type_selector) + UI_SEPERATION_DISTANCE);
}

// Makes a new body of what the player has chosen. With "Random" that is rolled when it is added.
Planet madeAsChosen(const FunctionContext& context, Planet body)
{
	if (context.object_type_selector->getSelectedItem() == StringConstants::PLANET_GAS_CLOUD)
		body.setComposition(cloudComposition());
	const auto kind = classFromName(context.made_of_selector->getSelectedItem().toStdString());
	if (kind && context.made_of_selector->isVisible())
	{
		PlanetState planet = body.getPlanet();
		PlanetRules::makeOf(planet, *kind);
		body.setPlanet(planet);
	}
	return body;
}

// With as many decimals as the slider has steps. Below the mass, a tool can say how it is used.
void showNewObject(const FunctionContext& context, const char* hint = nullptr)
{
	showMadeOf(context);
	const float step = context.mass_slider->getStep();
	char fine[16];
	std::snprintf(fine, sizeof fine, "%.*f", step < 0.05f ? 2 : 1, newMass(context));
	std::string text = "Mass:   " + (step < 0.5f ? fine : PhysicsUtils::massText(newMass(context)));
	if (hint)
		text = text + "\n" + hint;
	context.new_object_info->setText(text);
}

namespace PredictionConfig
{
	constexpr int PREDICTION_LENGTH = 200;
}

using PhysicsBody = PhysicsUtils::PhysicsBody;

PredictionResult predict_trajectory(const std::vector<Planet>& planets_orig, const Planet& subject, int steps, int maxBodies, double massRatio, double corridorFactor, float dt, bool gravity)
{
	// Selection: simulate the most relevant bodies (cap from settings).
	// Relevance = strongest gravitational pull on the subject sampled along
	// its straight-line forecast (catches distant giants that bend the whole
	// flight and bodies that only become influential later), plus flight-
	// corridor bodies, plus the scene's most massive body as an anchor.
	// The rest exert no gravity. Selected bodies are fully integrated.
	struct Candidate {
		size_t index;
		double accel;
		bool inCorridor;
	};
	const sf::Vector2f subjPos0 = subject.getPosition();
	const sf::Vector2f subjVel0 = subject.getVelocity();
	const double subjSpeed = std::hypot(subjVel0.x, subjVel0.y);
	const double pathLength = subjSpeed * steps * dt;

	std::vector<Candidate> candidates;
	candidates.reserve(planets_orig.size());
	const sf::Vector2f dir = subjSpeed > 1e-6
		? sf::Vector2f(subjVel0.x / (float)subjSpeed, subjVel0.y / (float)subjSpeed)
		: sf::Vector2f(0, 0);
	for (size_t i = 0; i < planets_orig.size(); ++i) {
		const auto& p = planets_orig[i];
		if (p.getMass() <= 0) continue;
		const double dx = static_cast<double>(p.getPosition().x) - subjPos0.x;
		const double dy = static_cast<double>(p.getPosition().y) - subjPos0.y;
		// Strongest pull along the ballistic forecast (5 samples).
		double accel = 0.0;
		for (double frac : { 0.0, 0.25, 0.5, 0.75, 1.0 }) {
			const double sx = subjPos0.x + subjVel0.x * (frac * pathLength / std::max(subjSpeed, 1e-9)) * (subjSpeed > 1e-6 ? 1.0 : 0.0);
			const double sy = subjPos0.y + subjVel0.y * (frac * pathLength / std::max(subjSpeed, 1e-9)) * (subjSpeed > 1e-6 ? 1.0 : 0.0);
			const double sdx = static_cast<double>(p.getPosition().x) - sx;
			const double sdy = static_cast<double>(p.getPosition().y) - sy;
			const double sd2 = std::max(sdx * sdx + sdy * sdy, 0.01);
			accel = std::max(accel, G * p.getMass() / sd2);
		}
		bool corridor = false;
		if (subjSpeed > 1e-6) {
			const double t = dx * dir.x + dy * dir.y;
			if (t >= 0 && t <= pathLength) {
				const double perp = std::abs(dx * (-dir.y) + dy * dir.x);
				const double width = corridorFactor * (p.getRadius() + subject.getRadius());
				corridor = perp < width;
			}
		}
		candidates.push_back({ i, accel, corridor });
	}
	std::sort(candidates.begin(), candidates.end(), [](const Candidate& a, const Candidate& b) { return a.accel > b.accel; });

	std::vector<char> isSelected(planets_orig.size(), 0);
	size_t selectedCount = 0;
	for (const auto& c : candidates) {
		if (selectedCount >= (size_t)std::max(0, maxBodies)) break;
		isSelected[c.index] = 1;
		++selectedCount;
	}
	// Ensure corridor bodies and the most massive body (anchor) are in,
	// displacing the weakest non-corridor picks.
	auto ensureIncluded = [&](size_t idx) {
		if (isSelected[idx]) return;
		for (auto it = candidates.rbegin(); it != candidates.rend(); ++it) {
			if (isSelected[it->index] && !it->inCorridor) {
				isSelected[it->index] = 0;
				isSelected[idx] = 1;
				break;
			}
		}
	};
	for (const auto& c : candidates) {
		if (c.inCorridor) ensureIncluded(c.index);
	}
	size_t anchorIdx = planets_orig.size();
	double anchorMass = 0.0;
	for (size_t i = 0; i < planets_orig.size(); ++i) {
		if (planets_orig[i].getMass() > anchorMass) {
			anchorMass = planets_orig[i].getMass();
			anchorIdx = i;
		}
	}
	if (anchorIdx < planets_orig.size()) ensureIncluded(anchorIdx);

	struct SimBody {
		sf::Vector2f position;
		sf::Vector2f velocity;
		double mass;
		double radius;
		BodyType type;
		StellarSubType subtype;
	};
	std::vector<SimBody> bodies;
	for (size_t i = 0; i < planets_orig.size(); ++i) {
		if (!isSelected[i]) continue;
		const auto& p = planets_orig[i];
		bodies.push_back({ p.getPosition(), p.getVelocity(), p.getMass(), p.getRadius(), p.getType(), p.getSubType() });
	}

	sf::Vector2f pos = subjPos0;
	sf::Vector2f vel = subjVel0;
	Planet torn(subject); // follows what tides do to its size, as in the simulation
	double subj_mass = subject.getMass();
	double subj_radius = subject.getRadius();

	PredictionResult result;
	result.path.reserve(steps);
	for (const auto& b : bodies)
		result.simulatedMarkers.push_back({ b.position, (float)b.radius });

	auto accelFromBodies = [&](const sf::Vector2f& at, int skipIndex, double extraMass, const sf::Vector2f& extraPos, double targetMass) {
		Acceleration2D acc{ 0, 0 };
		if (!gravity) return acc;
		auto addPull = [&](double dx, double dy, double m) {
			const double dist2 = std::max(dx * dx + dy * dy, 0.01);
			const double dist = std::sqrt(dist2);
			const double factor = G * m / (dist2 * dist);
			acc.x += static_cast<float>(dx * factor);
			acc.y += static_cast<float>(dy * factor);
		};
		for (int j = 0; j < (int)bodies.size(); ++j) {
			if (j == skipIndex || bodies[j].mass <= 0) continue;
			// A much smaller body barely accelerates a much larger target.
			if (bodies[j].mass < targetMass * massRatio) continue;
			addPull((double)bodies[j].position.x - at.x, (double)bodies[j].position.y - at.y, bodies[j].mass);
		}
		if (extraMass > 0 && extraMass >= targetMass * massRatio)
			addPull((double)extraPos.x - at.x, (double)extraPos.y - at.y, extraMass);
		return acc;
	};

	const int nb = (int)bodies.size();
	std::vector<Acceleration2D> accB1(nb), accB2(nb);

	for (int i = 0; i < steps; i++)
	{
		const Acceleration2D acc1 = accelFromBodies(pos, -1, 0.0, pos, subj_mass);
		for (int j = 0; j < nb; ++j)
			accB1[j] = accelFromBodies(bodies[j].position, j, subj_mass, pos, bodies[j].mass);

		pos.x += vel.x * dt + 0.5f * acc1.x * dt * dt;
		pos.y += vel.y * dt + 0.5f * acc1.y * dt * dt;
		for (int j = 0; j < nb; ++j) {
			bodies[j].position.x += bodies[j].velocity.x * dt + 0.5f * accB1[j].x * dt * dt;
			bodies[j].position.y += bodies[j].velocity.y * dt + 0.5f * accB1[j].y * dt * dt;
		}

		// CHECK COLLISIONS / ROCHE HERE (using new positions)
		bool shedding = false;
		bool absorbed = false;
		bool disintegration = false;

		for (auto& a : bodies)
		{
			if (a.mass <= 0) continue;

			const double dx = static_cast<double>(a.position.x) - pos.x;
			const double dy = static_cast<double>(a.position.y) - pos.y;
			const double dist = std::sqrt(dx * dx + dy * dy);
			const double rad_dist = subj_radius + a.radius;

			if (gravity && !torn.isCompactRemnant() && RocheLimit::hasMinimumBreakupSize(subj_mass) &&
				RocheLimit::canDisrupt(subj_mass, a.mass, a.type == BLACKHOLE || a.type == NEUTRONSTAR || a.type == WHITEDWARF))
			{
				const double looseness = RocheLimit::looseness(subj_radius, subj_mass);
				const auto zones = RocheLimit::zones(looseness, std::cbrt(a.mass), rad_dist, a.type == NEUTRONSTAR && a.subtype == MAGNETAR);
				if (dist < zones.breakup)
				{
					disintegration = true;
					break;
				}
				if (const double lost = RocheLimit::shedMass(subj_mass, zones.sheddingDepth(dist), dt); lost > 0.0)
				{
					shedding = true;
					torn.splitOff(lost); // its outer layers, where it is known what it is made of
					a.mass += lost;
					subj_mass = torn.getMass();
					subj_radius = torn.getRadius();
				}
			}

			// As in the simulation, with the velocity in the middle of the step.
			const Acceleration2D& acc = accB1[&a - bodies.data()];
			const sf::Vector2f velocity = a.velocity - vel + 0.5f * dt * sf::Vector2f(acc.x - acc1.x, acc.y - acc1.y);
			if (PhysicsUtils::collide(dx, dy, velocity, subj_radius, a.radius, dt))
			{
				if (subj_mass < a.mass)
				{
					absorbed = true;
					result.collisionMarkers.push_back({ pos, (float)subj_radius * 2.0f });
					break;
				}
				else
				{
					result.collisionMarkers.push_back({ pos, (float)a.radius * 1.5f });

					vel.x = static_cast<float>((subj_mass * vel.x + a.mass * a.velocity.x) / (subj_mass + a.mass));
					vel.y = static_cast<float>((subj_mass * vel.y + a.mass * a.velocity.y) / (subj_mass + a.mass));

					torn.incMass(a.mass);
					subj_mass += a.mass;
					subj_radius = torn.getRadius();

					a.mass = 0;
				}
			}
		}

		if (!shedding && torn.getSwelling() != 1.0)
		{
			torn.settle(dt);
			subj_radius = torn.getRadius();
		}

		result.path.emplace_back(pos, shedding ? sf::Color(255, 140, 0) : sf::Color::Red);

		if (absorbed) {
			result.reason = PredictionEndReason::Collision;
			result.endPoint = pos;
			break;
		}
		if (disintegration) {
			result.reason = PredictionEndReason::Disintegration;
			result.endPoint = pos;
			result.endVelocity = vel;
			break;
		}

		const Acceleration2D acc2 = accelFromBodies(pos, -1, 0.0, pos, subj_mass);
		for (int j = 0; j < nb; ++j)
			accB2[j] = accelFromBodies(bodies[j].position, j, subj_mass, pos, bodies[j].mass);

		vel.x += 0.5f * (acc1.x + acc2.x) * dt;
		vel.y += 0.5f * (acc1.y + acc2.y) * dt;
		for (int j = 0; j < nb; ++j) {
			bodies[j].velocity.x += 0.5f * (accB1[j].x + accB2[j].x) * dt;
			bodies[j].velocity.y += 0.5f * (accB1[j].y + accB2[j].y) * dt;
		}
	}

	if (result.reason == PredictionEndReason::MaxSteps && !result.path.empty())
	{
		int fadeLen = std::min((int)result.path.size(), steps);
		for (int k = 0; k < fadeLen; ++k) {
			int idx = (int)result.path.size() - 1 - k;
			sf::Color c = result.path[idx].color;
			c.a = static_cast<sf::Uint8>(255.0f * ((float)k / fadeLen));
			result.path[idx].color = c;
		}
	}

	return result;
}

void updateGuiSize(tgui::TextArea::Ptr textbox, int = 0)
{
    // Fit the box tightly around the wrapped text. TGUI's TextArea line height
    // is the font line spacing (~1.17x text size), so keep only a tiny margin.
    const float textSize = static_cast<float>(textbox->getTextSize());
    const float lineHeight = std::ceil(textSize * 1.17f);
    const float lines = static_cast<float>(std::max<std::size_t>(1, textbox->getLinesCount()));
    const float newHeight = std::max(20.0f, lines * lineHeight + 4.0f);
    if (textbox->getSize().y != newHeight)
        textbox->setSize(textbox->getSize().x, newHeight);
}

// A body as the tools make it.
Planet newBody(const FunctionContext& context, sf::Vector2f position)
{
	Planet body(newMass(context), position.x, position.y);
	body.giveID(-1); // not that of another body
	return madeAsChosen(context, std::move(body));
}

// The body in the preview: a dot when it is too small to see, as it will be drawn itself.
void drawPreview(const FunctionContext& context, double radius, sf::Vector2f position, sf::Color color)
{
	const float shown = std::max(static_cast<float>(radius), 0.8f * context.zoom);
	sf::CircleShape circle(shown);
	circle.setOrigin(shown, shown);
	circle.setPosition(position);
	circle.setFillColor(color);
	context.window.draw(circle);
}

class IUserFunction
{
public:
	// Where the body the tool is about to add would be.
	virtual std::optional<sf::Vector2f> placingAt(const FunctionContext& context) const { return std::nullopt; }
	virtual void reset() {}
	virtual ~IUserFunction() = default;
	virtual void on_selection(FunctionContext& context)
	{
		context.mass_slider->setVisible(false);
		context.object_type_selector->setVisible(false);
		context.made_of_selector->setVisible(false);
		context.new_object_info->setVisible(true); // Always show for instructions
	};
	virtual void execute(FunctionContext& context) {}
	virtual void handle_event(FunctionContext& context, sf::Event event) {}
	virtual void on_deselection(FunctionContext& context)
	{
        context.new_object_info->setVisible(false);
        context.mass_slider->setVisible(false);
        context.object_type_selector->setVisible(false);
        context.made_of_selector->setVisible(false);
		reset();
	};
};

class NewObjectFunction : public IUserFunction
{
	bool mouseToggle{ false };
	sf::Vector2f start_pos;

	void reset() override
	{
		mouseToggle = false;
	}
public:
	void on_selection(FunctionContext& context) override
	{
		IUserFunction::on_selection(context);
		context.mass_slider->setVisible(true);
		context.object_type_selector->setVisible(true);
		context.new_object_info->setVisible(true);
        context.new_object_info->setText("Select type/mass, then click and drag to launch.");
        updateGuiSize(context.new_object_info, 1);
	}

	std::optional<sf::Vector2f> placingAt(const FunctionContext& context) const override
	{
		return mouseToggle ? start_pos : context.mouse_pos_world;
	}

	void execute(FunctionContext& context) override
	{
		showNewObject(context);
        updateGuiSize(context.new_object_info, 1);



		if (input::isMouseDown(sf::Mouse::Left) && !context.is_mouse_on_widgets)
		{
			if (!mouseToggle)
			{
				mouseToggle = true;
				start_pos = context.mouse_pos_world;
			}
			if (mouseToggle)
			{
				Planet R = newBody(context, start_pos);
				drawPreview(context, R.getRadius(), start_pos, sf::Color(255, 0, 0, 100));
				
				const auto to_now = context.mouse_pos_world - start_pos;
				
				// TRAJECTORY PREDICTION
				const auto speed_multiplier{ 0.002 };
				R.setVelocity({
					static_cast<float>(-speed_multiplier * to_now.x),
					static_cast<float>(-speed_multiplier * to_now.y)
				});
				
				auto result = predict_trajectory(context.space.planets, R, PredictionConfig::PREDICTION_LENGTH,
					context.space.config.predictor_max_bodies, context.space.config.predictor_mass_ratio, context.space.config.predictor_corridor_factor,
					50.0f, context.space.config.gravity_enabled);
				if (!result.path.empty())
				{
					context.window.draw(&result.path[0], result.path.size(), sf::PrimitiveType::LineStrip);

					// Mark simulated bodies with cyan corner brackets
					for (const auto& m : result.simulatedMarkers)
					{
						const float half = std::max(m.size * 1.35f, 10.0f * context.zoom);
						const float len = half * 0.45f;
						const sf::Color mc(0, 255, 255);
						sf::Vertex brackets[] = {
							sf::Vertex(m.position + sf::Vector2f(-half, -half), mc), sf::Vertex(m.position + sf::Vector2f(-half + len, -half), mc),
							sf::Vertex(m.position + sf::Vector2f(-half, -half), mc), sf::Vertex(m.position + sf::Vector2f(-half, -half + len), mc),
							sf::Vertex(m.position + sf::Vector2f(half, -half), mc), sf::Vertex(m.position + sf::Vector2f(half - len, -half), mc),
							sf::Vertex(m.position + sf::Vector2f(half, -half), mc), sf::Vertex(m.position + sf::Vector2f(half, -half + len), mc),
							sf::Vertex(m.position + sf::Vector2f(-half, half), mc), sf::Vertex(m.position + sf::Vector2f(-half + len, half), mc),
							sf::Vertex(m.position + sf::Vector2f(-half, half), mc), sf::Vertex(m.position + sf::Vector2f(-half, half - len), mc),
							sf::Vertex(m.position + sf::Vector2f(half, half), mc), sf::Vertex(m.position + sf::Vector2f(half - len, half), mc),
							sf::Vertex(m.position + sf::Vector2f(half, half), mc), sf::Vertex(m.position + sf::Vector2f(half, half - len), mc)
						};
						context.window.draw(brackets, 16, sf::PrimitiveType::Lines);
					}
					context.new_object_info->setText(context.new_object_info->getText().toStdString() + "\nSimulating: " + std::to_string(result.simulatedMarkers.size()) + " bodies");
					
					// Render collision markers
					for (const auto& marker : result.collisionMarkers)
					{
						float size = marker.size * context.zoom;
						sf::Vertex xLines[] = {
							sf::Vertex(marker.position + sf::Vector2f(-size, -size), sf::Color::Red),
							sf::Vertex(marker.position + sf::Vector2f(size, size), sf::Color::Red),
							sf::Vertex(marker.position + sf::Vector2f(-size, size), sf::Color::Red),
							sf::Vertex(marker.position + sf::Vector2f(size, -size), sf::Color::Red)
						};
						context.window.draw(xLines, 4, sf::PrimitiveType::Lines);
					}

					if (result.reason == PredictionEndReason::Disintegration)
					{
						 float size = 15.0f * context.zoom;
						 
						 float vLen = std::hypot(result.endVelocity.x, result.endVelocity.y);
						 sf::Vector2f dir = (vLen > 0) ? result.endVelocity / vLen : sf::Vector2f(1, 0);
						 sf::Vector2f perp(-dir.y, dir.x);
						 
						 sf::Vertex coneLines[] = {
							sf::Vertex(result.endPoint, sf::Color::Red),
							sf::Vertex(result.endPoint + dir * size + perp * (size * 0.5f), sf::Color::Red),
							sf::Vertex(result.endPoint, sf::Color::Red),
							sf::Vertex(result.endPoint + dir * size - perp * (size * 0.5f), sf::Color::Red)
						 };
						 context.window.draw(coneLines, 4, sf::PrimitiveType::Lines);
					}
				}
			}
		}
		else if (mouseToggle)
		{
			mouseToggle = false;
			const auto to_now = context.mouse_pos_world - start_pos;
			const auto speed_multiplier{ 0.002 };
			Planet R(newMass(context), start_pos.x, start_pos.y, -speed_multiplier * to_now.x, -speed_multiplier * to_now.y);
			context.space.set_ambient_temperature(R);
			context.space.addPlanet(madeAsChosen(context, std::move(R)));
		}
	}
};

constexpr double PICK_REACH_PX = 12.0;
constexpr double DESTROY_REACH_PX = 6.0; // Remove and Explode: less by mistake

// The body meant by a click at the mouse, -1 when none. A body counts when its disc is under the mouse or its
// centre is within reachPx screen pixels of it. Of those under the mouse the smallest is meant (a moon in front of a
// giant), else the one whose centre is nearest.
static int bodyAtMouse(const FunctionContext& context, double reachPx = PICK_REACH_PX)
{
	const double pixel = context.view.getSize().x / context.window.getSize().x; // in the world

	int under = -1, near = -1;
	double smallest = std::numeric_limits<double>::max();
	double nearest = reachPx * pixel;
	for (const auto& planet : context.space.getPlanets())
	{
		const double dist = std::hypot(planet.getx() - context.mouse_pos_world.x,
			planet.gety() - context.mouse_pos_world.y);
		if (dist < std::max(planet.getRadius(), 0.8 * pixel)) // as large as it is drawn
		{
			if (planet.getRadius() < smallest)
			{
				under = planet.getId();
				smallest = planet.getRadius();
			}
		}
		else if (dist <= nearest)
		{
			near = planet.getId();
			nearest = dist;
		}
	}
	return under >= 0 ? under : near;
}

// The press that picks the body a tool goes on with, on release or with the next click.
class BodyPick
{
	bool was_down{ false };
	bool beside{ false }; // picked from off its disc: letting go there does nothing
	sf::Vector2i at{};
public:
	// Every frame, so that a button held on is not taken for a new press.
	bool pressed()
	{
		const bool down = input::isMouseDown(sf::Mouse::Left);
		const bool result = down && !was_down;
		was_down = down;
		return result;
	}

	void forget() { was_down = false; }

	int pick(const FunctionContext& context)
	{
		const int id = bodyAtMouse(context);
		beside = false;
		at = context.mouse_pos_window;
		for (const auto& planet : context.space.getPlanets())
			if (planet.getId() == id)
				beside = std::hypot(planet.getx() - context.mouse_pos_world.x,
					planet.gety() - context.mouse_pos_world.y) >= planet.getRadius();
		return id;
	}

	// A click beside a body, the mouse not moved, places nothing by it.
	bool stillBeside(const FunctionContext& context)
	{
		const sf::Vector2i moved = context.mouse_pos_window - at;
		if (std::hypot(static_cast<float>(moved.x), static_cast<float>(moved.y)) >= 5.0f)
			beside = false;
		return beside;
	}
};

class NewObjectInOrbitFunction : public IUserFunction
{
	static constexpr const char* HINT = "Select type/mass, then drag from the parent to the orbit.";
	enum class InOrbitFunctionState
	{
		INACTIVE,
		PARENT_FOUND,
	} state{InOrbitFunctionState::INACTIVE};
	int target_planet_id{ -1 };
	BodyPick picker;

	void reset() override
	{
		state = InOrbitFunctionState::INACTIVE;
		target_planet_id = -1;
	}
public:
	void on_selection(FunctionContext& context) override
	{
		IUserFunction::on_selection(context);
		context.mass_slider->setVisible(true);
		context.object_type_selector->setVisible(true);
		context.new_object_info->setVisible(true);
        context.new_object_info->setText(HINT);
        updateGuiSize(context.new_object_info, 1);
		picker.forget();
	}

	std::optional<sf::Vector2f> placingAt(const FunctionContext& context) const override
	{
		return context.mouse_pos_world;
	}

	void execute(FunctionContext& context) override
	{
		showNewObject(context, HINT);
        updateGuiSize(context.new_object_info, 1);

		const bool pressed = picker.pressed();
		switch (state)
		{
		case InOrbitFunctionState::INACTIVE:
			{
				if (!pressed || context.is_mouse_on_widgets)
					break;

				target_planet_id = picker.pick(context);
				if (target_planet_id >= 0)
					state = InOrbitFunctionState::PARENT_FOUND;

				break;
			}
		case InOrbitFunctionState::PARENT_FOUND:
			{
				Planet* target = context.space.findPlanetPtr(target_planet_id);
				if (!target)
				{
					reset();
					break;
				}

				const auto rad = std::hypot(context.mouse_pos_world.x - target->getx(),
													context.mouse_pos_world.y - target->gety());

				if (rad < target->getRadius() || picker.stillBeside(context))
				{
					if (!input::isMouseDown(sf::Mouse::Left))
						reset();
					break;
				}

				const Planet temp_planet = newBody(context, context.mouse_pos_world);

				sf::CircleShape orbit_visualizer(rad);
				orbit_visualizer.setPosition(sf::Vector2f(target->getx(), target->gety()));
				orbit_visualizer.setRadius(rad);
				orbit_visualizer.setOrigin(rad, rad);
				orbit_visualizer.setFillColor(sf::Color(0, 0, 0, 0));
				orbit_visualizer.setOutlineColor(sf::Color::Red);
				orbit_visualizer.setOutlineThickness(context.zoom);
				context.window.draw(orbit_visualizer);

				//DRAWING MASS CENTER
				sf::CircleShape center_point(2);
				center_point.setOrigin(2, 2);
				center_point.setFillColor(sf::Color(255, 0, 0));
				
				double dist = std::hypot(context.mouse_pos_world.x - target->getx(), context.mouse_pos_world.y - target->gety());
				dist = dist * (temp_planet.getMass()) / (temp_planet.getMass() + target->getMass());
				double angleb = atan2(context.mouse_pos_world.y - target->gety(), context.mouse_pos_world.x - target->getx());

				center_point.setPosition(target->getx() + dist * cos(angleb), target->gety() + dist * sin(angleb));
				context.window.draw(center_point);

				//DRAWING ROCHE LIMIT, unless its layer shows it
				if (!context.space.config.layer_roche && context.space.config.gravity_enabled)
					drawTidalRings(context.window, temp_planet, *target, 255);

				//DRAWING PLANET
				drawPreview(context, temp_planet.getRadius(), context.mouse_pos_world, sf::Color::Red);

				if (!input::isMouseDown(sf::Mouse::Left))
				{

					const auto speed = sqrt(G * (target->getMass() + newMass(context)) / rad);
					const auto angle = atan2(context.mouse_pos_world.y - target->gety(), context.mouse_pos_world.x - target->getx());

					//To keep total momentum change = 0
					const float normalizing_speed = newMass(context) * speed / (newMass(context) + target->getMass());

					target->setVelocity({ target->getxv() - normalizing_speed * cosf(angle + PI / 2.0),
											target->getyv() - normalizing_speed * sinf(angle + PI / 2.0) });

					Planet new_planet(newMass(context),
						target->getx() + rad * cos(angle),
						target->gety() + rad * sin(angle),
						target->getxv() + speed * cos(angle + PI / 2.0),
						target->getyv() + speed * sin(angle + PI / 2.0));

					context.space.set_ambient_temperature(new_planet);
					context.space.addPlanet(madeAsChosen(context, std::move(new_planet)));

					reset();
				}
				break;
			}
		}
	}
};

class RemoveObjectFunction : public IUserFunction
{
	BodyPick picker;
public:
    void on_selection(FunctionContext& context) override
    {
        IUserFunction::on_selection(context);
        context.new_object_info->setText("Click on an object to remove it.");
        updateGuiSize(context.new_object_info, 1);
		picker.forget();
    }

	void execute(FunctionContext& context) override
	{
		// One body a click: a held button takes nothing that comes under it.
		if (!picker.pressed() || context.is_mouse_on_widgets)
			return;

		if (Planet* planet = context.space.findPlanetPtr(bodyAtMouse(context, DESTROY_REACH_PX)))
			planet->markForRemoval();
	}
};

class SpawnShipFunction : public IUserFunction
{
public:
    void on_selection(FunctionContext& context) override
    {
        IUserFunction::on_selection(context);
        context.new_object_info->setText("Click anywhere to spawn the spaceship.");
        updateGuiSize(context.new_object_info, 1);
    }

	void execute(FunctionContext& context) override
	{
		if (input::isMouseDown(sf::Mouse::Left) && !context.is_mouse_on_widgets)
			context.spaceship.reset(context.mouse_pos_world);
	}
};

class AddRingsFunction : public IUserFunction
{
	enum class AddRingsFunctionState
	{
		INACTIVE,
		PARENT_FOUND,
		INNER_CREATED
	} state{AddRingsFunctionState::INACTIVE};

	int target_planet_id{ -1 };
	double inner_rad{ -1.0 };
	BodyPick picker;

	void reset() override
	{
		state = AddRingsFunctionState::INACTIVE;
		target_planet_id = -1;
		inner_rad = -1.0;
	}

public:
    void on_selection(FunctionContext& context) override
    {
        IUserFunction::on_selection(context);
        context.new_object_info->setText("Drag from an object to the inner edge, then click the outer edge.");
        updateGuiSize(context.new_object_info, 1);
		picker.forget();
    }

	void execute(FunctionContext& context) override
	{
		const bool pressed = picker.pressed();
		switch (state)
		{
		case AddRingsFunctionState::INACTIVE:
		{
			if (!pressed || context.is_mouse_on_widgets)
				return;

			target_planet_id = picker.pick(context);
			if (target_planet_id >= 0)
				state = AddRingsFunctionState::PARENT_FOUND;

			break;
		}
		case AddRingsFunctionState::PARENT_FOUND:
			{
				Planet* parent = context.space.findPlanetPtr(target_planet_id);
				if (!parent)
				{
					reset();
					break;
				}

				const auto rad = std::hypot(context.mouse_pos_world.x - parent->getx(),
													context.mouse_pos_world.y - parent->gety());

				if (rad < parent->getRadius() || picker.stillBeside(context))
				{
					if (!input::isMouseDown(sf::Mouse::Left))
						reset();
					break;
				}

				sf::CircleShape indicator(rad);
				indicator.setPosition(sf::Vector2f(parent->getx(), parent->gety()));
				indicator.setOrigin(rad, rad);
				indicator.setFillColor(sf::Color(0, 0, 0, 0));
				indicator.setOutlineColor(sf::Color::Red);
				indicator.setOutlineThickness(context.zoom);
				context.window.draw(indicator);

				if (!input::isMouseDown(sf::Mouse::Left))
				{
					state = AddRingsFunctionState::INNER_CREATED;
					inner_rad = rad;
				}
				break;
			}
		case AddRingsFunctionState::INNER_CREATED:
			{
				Planet* parent = context.space.findPlanetPtr(target_planet_id);
				if (!parent)
				{
					reset();
					break;
				}

				const auto rad = std::hypot(context.mouse_pos_world.x - parent->getx(),
					context.mouse_pos_world.y - parent->gety());

				if (rad < inner_rad)
				{
					if (input::isMouseDown(sf::Mouse::Left))
						reset();
					break;
				}

				sf::CircleShape indicator(inner_rad);
				indicator.setPosition(sf::Vector2f(parent->getx(), parent->gety()));
				indicator.setOrigin(inner_rad, inner_rad);
				indicator.setFillColor(sf::Color(0, 0, 0, 0));
				indicator.setOutlineColor(sf::Color::Red);
				indicator.setOutlineThickness(context.zoom);
				context.window.draw(indicator);

				indicator.setRadius(rad);
				indicator.setOrigin(rad, rad);
				context.window.draw(indicator);

				if (input::isMouseDown(sf::Mouse::Left))
				{
					context.space.giveRings(*parent, inner_rad, rad);
					reset();
				}
				break;
			}
		}
	}
};

// The drag of the tools that make a whole system: press at its centre and drag out its size. While
// Ctrl is held the size stays, and moving the mouse on sets the speed of the system, thrown backwards
// as with New Object. Letting go of Ctrl keeps the speed and goes on with the size from where it was.
class SystemDrag
{
	static constexpr float SPEED_PER_PIXEL = 0.0005f; // screen pixels, so the same at every zoom

	sf::Vector2i last_mouse{};
	sf::Vector2i pull{};          // how far the mouse has moved with Ctrl held
	sf::Vector2f offset{};        // of the mouse from the edge, after the speed was set
	bool aiming{ false };
	bool ctrl_from_before{ false }; // held already when the drag began: has to be let go first
public:
	sf::Vector2f centre{};
	sf::Vector2f edge{};          // its distance from the centre is the size
	bool moved{false};            // the mouse was moved since the press: a drag, not a click

	void start(const FunctionContext& context)
	{
		*this = {};
		centre = edge = context.mouse_pos_world;
		last_mouse = context.mouse_pos_window;
		ctrl_from_before = input::isKeyDown(sf::Keyboard::LControl);
	}

	void update(const FunctionContext& context)
	{
		const bool ctrl = input::isKeyDown(sf::Keyboard::LControl); // the right one switches the ship's tool
		ctrl_from_before = ctrl_from_before && ctrl;
		const bool aim = ctrl && !ctrl_from_before;
		moved = moved || context.mouse_pos_window != last_mouse;
		if (aim)
			pull += context.mouse_pos_window - last_mouse;
		else
		{
			if (aiming)
				offset = context.mouse_pos_world - edge;
			edge = context.mouse_pos_world - offset;
		}
		aiming = aim;
		last_mouse = context.mouse_pos_window;
	}

	float radius() const { return std::hypot(edge.x - centre.x, edge.y - centre.y); }

	// Less than a few pixels is a click with a shaky hand, not a drag.
	bool dragged(const sf::RenderWindow& window) const
	{
		const sf::Vector2i size = window.mapCoordsToPixel(edge) - window.mapCoordsToPixel(centre);
		return moved && std::hypot(static_cast<float>(size.x), static_cast<float>(size.y)) >= 5.0f;
	}

	sf::Vector2f velocity() const { return sf::Vector2f(-pull) * SPEED_PER_PIXEL; }

	// A line for the preview text, once there is a speed to speak of.
	std::string speedText() const
	{
		if (!aiming && pull == sf::Vector2i())
			return "";
		std::ostringstream text;
		text << "\nSpeed: " << std::fixed << std::setprecision(3) << std::hypot(velocity().x, velocity().y);
		return text.str();
	}

	// From the centre, as long on screen as the mouse was moved.
	void drawArrow(sf::RenderWindow& window, sf::Color color) const
	{
		if (pull == sf::Vector2i())
			return;
		const sf::Vector2f from(window.mapCoordsToPixel(centre));
		const sf::Vector2f along(-pull);
		const float length = std::hypot(along.x, along.y);
		const sf::Vector2f forward = along / length;
		const sf::Vector2f side(-forward.y, forward.x);
		const float head = std::min(10.0f, length);
		const sf::Vector2f tip = from + along;
		const sf::Vector2f neck = tip - forward * head;

		const sf::Vertex lines[] =
		{
			{ from, color }, { tip, color },
			{ tip, color }, { neck + side * (head * 0.5f), color },
			{ tip, color }, { neck - side * (head * 0.5f), color }
		};
		const sf::View worldView = window.getView();
		window.setView(pixelView(window));
		window.draw(lines, 6, sf::Lines);
		window.setView(worldView);
	}
};

class ProtoSystemFunction : public IUserFunction
{
	sf::Font font;

	enum class RandomSystemState
	{
		INACTIVE,
		LOCATION_FOUND
	} state{RandomSystemState::INACTIVE};

	SystemDrag drag;

	void reset() override
	{
		state = RandomSystemState::INACTIVE;
	}
public:
	ProtoSystemFunction()
	{
		diag::loadAppFont(font);
	}

    void on_selection(FunctionContext& context) override
    {
        IUserFunction::on_selection(context);
        context.new_object_info->setText("Click and drag to spawn a proto-system. Hold Ctrl while dragging to set its speed.");
        updateGuiSize(context.new_object_info, 1);
    }

	void execute(FunctionContext& context) override
	{
		switch (state)
		{
		case RandomSystemState::INACTIVE:
			{
				if (input::isMouseDown(sf::Mouse::Left) && !context.is_mouse_on_widgets)
				{
					drag.start(context);
					state = RandomSystemState::LOCATION_FOUND;
				}
				break;
			}
		case RandomSystemState::LOCATION_FOUND:
			{
			drag.update(context);
			const auto location = drag.centre;
			const auto rad = drag.radius();

			sf::CircleShape indicator(rad);
			indicator.setPosition(location);
			indicator.setOrigin(rad, rad);
			indicator.setFillColor(sf::Color(0, 0, 0, 0));
			indicator.setOutlineColor(sf::Color::Red);
			indicator.setOutlineThickness(context.zoom);
			indicator.setPointCount(100);
			context.window.draw(indicator);

			sf::Vertex line[] =
			{
				sf::Vertex(location,sf::Color::Red),
				sf::Vertex(drag.edge, sf::Color::Red)
			};

			context.window.draw(line, 2, sf::Lines);
			drag.drawArrow(context.window, sf::Color::Red);

			// Draw text in screen space so size is constant regardless of zoom
			sf::Vector2i screenPos = context.window.mapCoordsToPixel(context.mouse_pos_world);
			sf::View worldView = context.window.getView();
			context.window.setView(pixelView(context.window));

			sf::Text t;
			const auto plan = Space::protoPlan(rad);
			t.setString("Objects: " + std::to_string(plan.objects + 1)
				+ "\nMass: ca " + std::to_string(std::lround(plan.mass))
				+ "\nRadius: " + std::to_string(std::lround(rad))
				+ drag.speedText());
			t.setPosition(static_cast<float>(screenPos.x + 10), static_cast<float>(screenPos.y));
			t.setFillColor(sf::Color::Red);
			t.setFont(font);
			t.setCharacterSize(12);

			context.window.draw(t);
			context.window.setView(worldView);

			if (!input::isMouseDown(sf::Mouse::Left) && !context.is_mouse_on_widgets)
			{
				if (drag.dragged(context.window)) // a click makes nothing, also when the view moved under the mouse
					context.space.randomPlanets(rad, location, drag.velocity());
				reset();
			}
			break;
			}
		}
	}
};

class GenerateSystemFunction : public IUserFunction
{
	sf::Font font;

	enum class State
	{
		INACTIVE,
		LOCATION_FOUND
	} state{State::INACTIVE};

	SystemDrag drag;

	void reset() override
	{
		state = State::INACTIVE;
	}

	// How many planets a circle should hold, when they fit.
	static int planetsFor(double radius)
	{
		if (radius >= 10000.0) return 6;
		if (radius >= 5000.0) return 5;
		if (radius >= 2000.0) return 4;
		if (radius >= 373.0) return 3;
		return std::clamp(static_cast<int>(std::log2(std::max(radius, 1.0)) * 0.4), 1, 3);
	}

	// What the plan holds, one line each.
	static std::string systemText(const Space::StableSystemPlan& plan)
	{
		std::ostringstream text;
		// The type by the mass alone: building a body would draw random numbers.
		const BodyType type = plan.starMass >= GASGIANTLIMIT ? STAR : plan.starMass >= BROWNDWARFLIMIT ? BROWNDWARF
			: plan.starMass >= TERRESTRIALLIMIT ? GASGIANT : plan.starMass >= ROCKYLIMIT ? TERRESTRIAL : ROCKY;
		text << CelestialBody::getTypeString(type) << " mass: " << PhysicsUtils::massText(plan.starMass);

		if (plan.planetCount == 0)
		{
			if (plan.hasMoon)
				text << "\nMoons: 1";
			return text.str();
		}

		text << "\nPlanets: " << plan.planetCount << "\nHabitable world";
		if (plan.hasMoon)
			text << ", moons";
		if (plan.hasAsteroidBelt)
			text << ", asteroids";
		return text.str();
	}
public:
	GenerateSystemFunction()
	{
		diag::loadAppFont(font);
	}

	void on_selection(FunctionContext& context) override
	{
		IUserFunction::on_selection(context);
		context.new_object_info->setText("Click and drag to generate a star system that fits the circle. Hold Ctrl while dragging to set its speed.");
		updateGuiSize(context.new_object_info, 1);
	}

	void execute(FunctionContext& context) override
	{
		switch (state)
		{
		case State::INACTIVE:
			if (input::isMouseDown(sf::Mouse::Left) && !context.is_mouse_on_widgets)
			{
				drag.start(context);
				state = State::LOCATION_FOUND;
			}
			break;

		case State::LOCATION_FOUND:
		{
			drag.update(context);
			const auto location = drag.centre;
			const auto rad = drag.radius();

			// Preview matches exactly what generateStableSystem will build.
			// A click without a drag makes the smallest complete system.
			const bool dragged = drag.dragged(context.window);
			const double size = dragged ? rad : Space::clickSystemRadius();
			const double starMassHint = std::clamp(MASS_MULTIPLIER * std::cbrt(rad), GASGIANTLIMIT, STARLIMIT * 0.9);
			const int requestedPlanets = dragged ? planetsFor(rad) : 1;
			const auto plan = Space::planStableSystem(starMassHint, requestedPlanets, size);

			sf::CircleShape indicator(rad);
			indicator.setPosition(location);
			indicator.setOrigin(rad, rad);
			indicator.setFillColor(sf::Color(0, 0, 0, 0));
			indicator.setOutlineColor(sf::Color(100, 200, 255));
			indicator.setOutlineThickness(context.zoom);
			indicator.setPointCount(100);
			context.window.draw(indicator);

			sf::Vertex line[] =
			{
				sf::Vertex(location, sf::Color(100, 200, 255)),
				sf::Vertex(drag.edge, sf::Color(100, 200, 255))
			};

			context.window.draw(line, 2, sf::Lines);
			drag.drawArrow(context.window, sf::Color(100, 200, 255));

			// Draw text in screen space
			sf::Vector2i screenPos = context.window.mapCoordsToPixel(context.mouse_pos_world);
			sf::View worldView = context.window.getView();
			context.window.setView(pixelView(context.window));

			sf::Text t;
			t.setString(systemText(plan)
				+ "\nRadius: " + std::to_string(static_cast<int>(rad))
				+ drag.speedText());
			t.setPosition(static_cast<float>(screenPos.x + 10), static_cast<float>(screenPos.y));
			t.setFillColor(sf::Color(100, 200, 255));
			t.setFont(font);
			t.setCharacterSize(12);

			context.window.draw(t);
			context.window.setView(worldView);

			if (!input::isMouseDown(sf::Mouse::Left) && !context.is_mouse_on_widgets)
			{
				context.space.generateStableSystem(starMassHint, requestedPlanets, size, location, drag.velocity());
				reset();
			}
			break;
		}
		}
	}
};

class ShowObjectInfoFunction : public IUserFunction
{
	bool was_down{ false };

	void reset() override
	{
		was_down = false;
	}
public:
	void on_selection(FunctionContext& context) override
	{
        IUserFunction::on_selection(context);
		context.new_object_info->setText("Click on an object to see information.");
        updateGuiSize(context.new_object_info, 1);
	}

    void on_deselection(FunctionContext& context) override
    {
        IUserFunction::on_deselection(context);
        // Keep object_info active — it has its own close button
    }

	void execute(FunctionContext& context) override
	{
		// Chosen at the press only: bodies moving past a held button do not change it.
		const bool down = input::isMouseDown(sf::Mouse::Left);
		if (down && !was_down && !context.is_mouse_on_widgets)
		{
			const int id = bodyAtMouse(context);
			if (id >= 0)
				context.space.object_info.activate(id);
		}
		was_down = down;
	}
};

class AdvancedInOrbitFunction : public IUserFunction
{
	static constexpr const char* HINT = "Select type/mass, select objects, then Ctrl-Click to place in orbit.";
	std::vector<int> object_ids;
public:

	void on_selection(FunctionContext& context) override
	{
		IUserFunction::on_selection(context);
		context.mass_slider->setVisible(true);
		context.object_type_selector->setVisible(true);
		context.new_object_info->setVisible(true);
        context.new_object_info->setText(HINT);
        updateGuiSize(context.new_object_info, 1);
	}

	void reset() override
	{
		object_ids.clear();
	}

	void handle_event(FunctionContext& context, sf::Event event) override
	{
		if (event.type != sf::Event::EventType::MouseButtonReleased)
			return;

		if (event.mouseButton.button == sf::Mouse::Left && !context.is_mouse_on_widgets)
		{
			// A plain click picks a body or lets go of it; with Ctrl it only places, also close to a body.
			if (!input::isKeyDown(sf::Keyboard::LControl))
			{
				const int id = bodyAtMouse(context);
				if (id < 0)
					return;
				const auto match = std::find(object_ids.begin(), object_ids.end(), id);
				if (match == object_ids.end())
					object_ids.push_back(id);
				else
					object_ids.erase(match);
			}
			else if (!object_ids.empty())
			{
				const auto massCenterInfoVector(context.space.centerOfMass(object_ids));
				const auto massCenterVelocity = context.space.centerOfMassVelocity(object_ids);
				const auto rad = std::hypot(context.mouse_pos_world.x - massCenterInfoVector.x,
					context.mouse_pos_world.y - massCenterInfoVector.y);
				if (rad == 0.0)
					return; // no orbit: its speed would be endless
				const auto speed = sqrt(G * (massCenterInfoVector.z + newMass(context)) / rad);
				const auto angle = atan2(context.mouse_pos_world.y - massCenterInfoVector.y,
					context.mouse_pos_world.x - massCenterInfoVector.x);
				const float adjust_speed = newMass(context) * speed / (newMass(context) + massCenterInfoVector.z);


				Planet new_planet(newMass(context),
					massCenterInfoVector.x + rad * cos(angle),
					massCenterInfoVector.y + rad * sin(angle),
					(massCenterVelocity.x + speed * cos(angle + PI / 2.0) - adjust_speed * cos(angle + PI / 2.0)),
					(massCenterVelocity.y + speed * sin(angle + PI / 2.0) - adjust_speed * sin(angle + PI / 2.0)));

				context.space.set_ambient_temperature(new_planet);
				context.space.addPlanet(madeAsChosen(context, std::move(new_planet)));

				for (const auto id : object_ids)
				{
					if (Planet* planet = context.space.findPlanetPtr(id))
					{
						planet->setVelocity({ planet->getxv() - adjust_speed * cosf(angle + PI / 2.0), 
							planet->getyv() - adjust_speed * sinf(angle + PI / 2.0) });
					}
				}

				reset();
			}
		}
	}

	std::optional<sf::Vector2f> placingAt(const FunctionContext& context) const override
	{
		return context.mouse_pos_world;
	}

	void execute(FunctionContext& context) override
	{
		showNewObject(context, HINT);
		updateGuiSize(context.new_object_info, 1);

		std::erase_if(object_ids,
			[&context](auto id)
			{
				return !context.space.findPlanetPtr(id);
			});

		if (object_ids.empty())
			return;

		for (const auto id : object_ids)
		{
			Planet* planet = context.space.findPlanetPtr(id);
			
			sf::CircleShape indicator(planet->getRadius() + 10);
			indicator.setPosition(planet->getx(), planet->gety());
			indicator.setOrigin(indicator.getRadius(), indicator.getRadius());
			indicator.setFillColor(sf::Color(0, 0, 0, 0));
			indicator.setOutlineColor(sf::Color::Red);
			indicator.setOutlineThickness(5*context.zoom);
			context.window.draw(indicator);
		}

		if (input::isKeyDown(sf::Keyboard::LControl))
		{
			const auto massCenterInfoVector(context.space.centerOfMass(object_ids));
			const auto massCenterVelocity = context.space.centerOfMassVelocity(object_ids);
			const auto rad = std::hypot(context.mouse_pos_world.x - massCenterInfoVector.x,
				context.mouse_pos_world.y - massCenterInfoVector.y);
			//DRAWING NEW PLANET AND ORBIT
			if (input::isMouseDown(sf::Mouse::Left))
			{
				//DRAWING ORBIT
				sf::CircleShape indicator(rad);
				indicator.setPosition(sf::Vector2f(massCenterInfoVector.x, massCenterInfoVector.y));
				indicator.setOrigin(rad, rad);
				indicator.setFillColor(sf::Color(0, 0, 0, 0));
				indicator.setOutlineColor(sf::Color::Red);
				indicator.setOutlineThickness(context.zoom);
				context.window.draw(indicator);

				//DRAWING PLANET
				drawPreview(context, newBody(context, context.mouse_pos_world).getRadius(), context.mouse_pos_world, sf::Color::Red);
			}
		}
	}
};

class ExplodeObjectFunction : public IUserFunction
{
public:
    void on_selection(FunctionContext& context) override
    {
        IUserFunction::on_selection(context);
        context.new_object_info->setText("Click on an object to explode it.");
        updateGuiSize(context.new_object_info, 1);
    }

	void handle_event(FunctionContext& context, sf::Event event) override
	{
		if (event.type != sf::Event::EventType::MouseButtonReleased)
			return;

		if (event.mouseButton.button == sf::Mouse::Left && !context.is_mouse_on_widgets)
		{
			// Not one that is destroyed already: while time stands still it is there until the next update.
			const Planet* planet = context.space.findPlanetPtr(bodyAtMouse(context, DESTROY_REACH_PX));
			if (planet && !planet->isMarkedForRemoval())
				context.space.destroyByWeapon(*planet);
		}
	}
};

class BoundControlFunction : public IUserFunction
{
	bool has_center{ false };
public:
    void on_selection(FunctionContext& context) override
    {
        IUserFunction::on_selection(context);
        context.new_object_info->setText("Click and drag to set the simulation boundary.");
        updateGuiSize(context.new_object_info, 1);
    }

	void execute(FunctionContext& context) override
	{
		if (context.space.auto_bound_active())
		{
			reset();
			return;
		}

		if (!input::isMouseDown(sf::Mouse::Left))
		{
			if (has_center && context.bound.getRadius() > BOUND_MIN_RAD)
				context.bound.setActiveState(true);
			reset();
			return;
		}

		if (!has_center)
		{
			if (context.is_mouse_on_widgets)
				return;
			has_center = true;
			context.bound.setPos(context.mouse_pos_world);
			context.bound.setActiveState(false);
		}

		double rad = std::hypot(context.mouse_pos_world.x - context.bound.getPos().x,
								context.mouse_pos_world.y - context.bound.getPos().y);
		context.bound.setRad(rad);

		if (context.bound.getRadius() > BOUND_MIN_RAD)
			context.bound.render(context.window, context.zoom);

	}

	void reset()
	{
		has_center = false;
	}
};

class ExecutionerContainer
{
	FunctionType prev_type;
	std::weak_ptr<IUserFunction> prev_function;
	std::map<FunctionType, std::shared_ptr<IUserFunction>> executioners;
public:
	ExecutionerContainer()
	{
		executioners[FunctionType::NEW_OBJECT] = std::make_shared<NewObjectFunction>();
		executioners[FunctionType::OBJECT_IN_ORBIT] = std::make_shared<NewObjectInOrbitFunction>();
		executioners[FunctionType::REMOVE_OBJECT] = std::make_shared<RemoveObjectFunction>();
		executioners[FunctionType::SPAWN_SHIP] = std::make_shared<SpawnShipFunction>();
		executioners[FunctionType::ADD_RINGS] = std::make_shared<AddRingsFunction>();
		executioners[FunctionType::PROTO_SYSTEM] = std::make_shared<ProtoSystemFunction>();
		executioners[FunctionType::GENERATE_SYSTEM] = std::make_shared<GenerateSystemFunction>();
		executioners[FunctionType::SHOW_INFO] = std::make_shared<ShowObjectInfoFunction>();
		executioners[FunctionType::ADVANCED_OBJECT_IN_ORBIT] = std::make_shared<AdvancedInOrbitFunction>();
		executioners[FunctionType::EXPLODE_OBJECT] = std::make_shared<ExplodeObjectFunction>();
		executioners[FunctionType::ADD_BOUND] = std::make_shared<BoundControlFunction>();
	}
	void execute(FunctionContext & context)
	{
		auto match = executioners.find(context.type);
		if (match == executioners.end())
		{
			if (auto prev = prev_function.lock())
				prev->on_deselection(context);

			prev_function.reset();

			return;
		}

		if (context.type != prev_type)
		{
			if (auto prev = prev_function.lock())
				prev->on_deselection(context);

			match->second->on_selection(context);
		}

		match->second->execute(context);

		prev_function = match->second;
		prev_type = context.type;
	}

	std::optional<sf::Vector2f> placingAt(const FunctionContext& context) const
	{
		const auto match = executioners.find(context.type);
		return match == executioners.end() ? std::nullopt : match->second->placingAt(context);
	}

	void cancel()
	{
		if (auto current = prev_function.lock())
			current->reset();
	}

	void handle_event(FunctionContext& context, sf::Event event)
	{
		auto match = executioners.find(context.type);
		if (match == executioners.end())
			return;

		match->second->handle_event(context, event);
	}
};


ExecutionerContainer executioners;

void executeFunction(FunctionContext& context)
{
	executioners.execute(context);
}

std::optional<Planet> bodyBeingPlaced(const FunctionContext& context)
{
	const auto position = executioners.placingAt(context);
	if (!position)
		return std::nullopt;
	return newBody(context, *position);
}

void cancelFunction()
{
	executioners.cancel();
}

void giveFunctionEvent(FunctionContext& context, sf::Event event)
{
	executioners.handle_event(context, event);
}

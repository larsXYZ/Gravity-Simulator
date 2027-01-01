// Drawing of civilizations, effects, dust and missiles.
#include "space.h"

#include <algorithm>
#include "HeatSim.h"
#include "physics_utils.h"
#include "particles/particle_container.h"
#include "visualization.h"
#include "pixel_view.h"

// All of the world, without what belongs to the tools and panels.
void Space::drawWorld(LayerContext& picture)
{
	BloomEffect& bloom = picture.bloom;
	const auto lenses = body_renderer.findLenses(planets, picture.worldView, picture.window.getSize());
	const bool useScene = bloom.isAvailable() && (config.bloom_enabled || !lenses.empty());
	sf::RenderTarget& target = useScene ? bloom.getSceneTarget() : picture.window;
	picture.scene = &target;

	// Black holes bend the scene, but not the layers that show values.
	const bool keepExact = useScene && !lenses.empty() && visualizations->hasExact(picture);
	if (keepExact)
		visualizations->drawExact(picture, bloom.getExactTarget());

	target.clear(keepExact ? sf::Color::Transparent : sf::Color::Black);
	target.setView(picture.worldView);

	// Layer underlays (field heatmaps) go behind the planets in the scene target.
	visualizations->drawScene(picture);

	body_renderer.draw(target, planets);
	ship.draw(target);
	drawDust(target);
	body_renderer.drawTornBodies(target, torn_body_fades);
	drawEffects(target, picture.zoom);
	drawColonyShips(target, picture.zoom);

	if (bound.isActive())
		bound.render(target, picture.zoom);

	if (useScene)
	{
		picture.window.clear(sf::Color::Black);
		bloom.apply(picture.window, lenses, config.bloom_enabled);
	}

	picture.window.setView(picture.worldView);
	body_renderer.drawBlackHoles(picture.window, planets);

	// Layer overlays (life rings / civ connections) go on top, crisp and unbloomed.
	visualizations->drawOverlay(picture);
}

void Space::drawEventLink(sf::RenderWindow& window, const sf::View& worldView)
{
	if (hovered_event < 0 || static_cast<size_t>(hovered_event) >= life_events.size())
		return;

	const LifeEvent& ev = life_events[hovered_event];
	if (ev.target_id < 0)
		return;
	const Planet* planet = findPlanetPtr(ev.target_id);
	if (!planet)
		return;

	const auto label = eventLabels[hovered_event];
	const sf::Vector2f labelPos = label->getAbsolutePosition();
	const sf::Vector2f labelSize = label->getSize();

	const sf::Vector2i planetPx = window.mapCoordsToPixel(sf::Vector2f(planet->getx(), planet->gety()), worldView);
	const sf::Vector2f planetScreen(static_cast<float>(planetPx.x), static_cast<float>(planetPx.y));

	// Anchor the line on the nearest point of the label's border.
	const sf::Vector2f anchor(
		std::clamp(planetScreen.x, labelPos.x, labelPos.x + labelSize.x),
		std::clamp(planetScreen.y, labelPos.y, labelPos.y + labelSize.y));

	sf::Color col = ev.color;
	col.a = ev.frames < 1500 ? 255 : static_cast<sf::Uint8>(std::max(0, 255 - (ev.frames - 1500) * 255 / 900));

	sf::VertexArray line(sf::PrimitiveType::Lines, 2);
	line[0] = sf::Vertex(anchor, col);
	line[1] = sf::Vertex(planetScreen, col);

	const sf::View previousView = window.getView();
	window.setView(pixelView(window));
	window.draw(line);
	window.setView(previousView);
}

void Space::renderMST(sf::RenderTarget& window, const std::vector<size_t>& members)
{
	if (members.size() < 2u) return;

	// Prim's algorithm for MST
	std::vector<bool> inMST(members.size(), false);
	std::vector<double> minEdge(members.size(), std::numeric_limits<double>::max());
	std::vector<int> parent(members.size(), -1);

	minEdge[0] = 0;
	for (size_t count = 0; count < members.size(); ++count)
	{
		int u = -1;
		for (size_t i = 0; i < members.size(); ++i)
		{
			if (!inMST[i] && (u == -1 || minEdge[i] < minEdge[u]))
				u = i;
		}

		if (u == -1 || minEdge[u] == std::numeric_limits<double>::max()) break;

		inMST[u] = true;
		if (parent[u] != -1)
		{
			const auto& p1 = planets[members[u]];
			const auto& p2 = planets[members[parent[u]]];
			sf::Vertex q[] =
			{
				sf::Vertex(sf::Vector2f(p1.getx(), p1.gety()), p1.getLife().getCol()),
				sf::Vertex(sf::Vector2f(p2.getx(), p2.gety()), p1.getLife().getCol())
			};
			window.draw(q, 2, sf::Lines);
		}

		for (size_t v = 0; v < members.size(); ++v)
		{
			if (!inMST[v])
			{
				double dist = planets[members[u]].getDist(planets[members[v]]);
				if (dist < minEdge[v])
				{
					minEdge[v] = dist;
					parent[v] = u;
				}
			}
		}
	}
}

void Space::drawLifeVisuals(sf::RenderTarget& window, const Planet& p, float zoom)
{
	lType lt = p.getLife().getTypeEnum();
	if (lt < 1) return;

	sf::Vector2f pos(p.getx(), p.gety());
	float indicatorRad = p.getRadius() + 5.0f;

	sf::CircleShape indicator(indicatorRad);
	indicator.setPosition(pos);
	indicator.setOrigin(indicatorRad, indicatorRad);
	indicator.setFillColor(sf::Color(0, 0, 0, 0));
	// Civ identity color only from global civilization on; tribal/earlier
	// life uses a neutral warm ring.
	indicator.setOutlineColor(lt >= 5 ? p.getLife().getCol() : sf::Color(240, 230, 200));

	float thickness = 1.0f;
	if (lt >= 4) thickness = 2.0f;
	if (lt >= 6) thickness = 3.0f;

	indicator.setOutlineThickness(thickness * zoom);
	window.draw(indicator);
}

void Space::drawCivConnections(sf::RenderTarget& window, const Planet& p, float zoom, bool drawIndicatorsOnColonies)
{
	if (p.getLife().getTypeEnum() < 6) return;

	std::vector<size_t> members;
	for (const auto& planet : planets)
	{
		if (planet.getLife().hasCivilization() && planet.getLife().getId() == p.getLife().getId())
		{
			members.push_back(&planet - &planets[0]);
		}
	}

	renderMST(window, members);

	if (drawIndicatorsOnColonies)
	{
		for (size_t idx : members)
		{
			if (&planets[idx] != &p)
				drawLifeVisuals(window, planets[idx], zoom);
		}
	}
}

// Once for every update, so that effects do not pile up when many updates run between two pictures.
void Space::updateEffects()
{
	for (auto& explosion : explosions)
		explosion.update(timestep);
	for (auto& fade : starshine_fades)
		fade.update(timestep);
	for (auto& torn : torn_body_fades)
		torn.update(findPlanetPtr(torn.heavy_id), config.gravity_enabled, timestep);
	std::erase_if(torn_body_fades, [](const TornBodyFade& t) { return t.left() < 0.01; });
	std::erase_if(explosions, [](const Explosion& e) { return e.isOver(); });
	std::erase_if(starshine_fades, [](const StarshineFade& f) { return f.isOver(); });
}

// 0 to 1, for the disc around a black hole: dust and small bodies close to it on a
// path that ends in it. What only circles it does not count.
double Space::matterFallingInto(const Planet& hole) const
{
	const double reach = 4.5 * hole.getRadius();
	double amount = particles->countFallingInto(hole, reach) / 20.0;
	for (const auto& body : planets)
		if (body.getId() != hole.getId() && body.getMass() < 0.3 * hole.getMass()
			&& body.getDist(hole) < reach && willHit(body.getPosition() - hole.getPosition(), body.getVelocity() - hole.getVelocity(),
				G * hole.getMass(), hole.getRadius() + body.getRadius()))
			amount += 0.5;
	return std::min(amount, 1.0);
}

void Space::drawEffects(sf::RenderTarget &window, float zoom)
{
	shapes.begin(window);
	drawStarshineFades(shapes, starshine_fades);
	drawExplosions(shapes, explosions);
	shapes.end(window);

	drawMissiles(window);

    if (ship.isExist())
    {
        ship.renderProjectiles(window);
        ship.renderTug(window, *this);
        ship.renderCharge(window);
        ship.renderTrajectory(window, zoom);
    }

}

void Space::drawDust(sf::RenderTarget &window)
{
    const sf::View& view = window.getView();
    dust_in_view.push_back({ view.getCenter() - view.getSize() / 2.0f, view.getSize() });
    particles->render_all(window);
}

void Space::drawMissiles(sf::RenderTarget& window)
{
	for (const auto& m : missiles)
	{
		sf::CircleShape shape(2.0f);
		shape.setOrigin(2.0f, 2.0f);
		shape.setPosition(m.pos);
		shape.setFillColor(m.color);
		window.draw(shape);

		// Small glow/trail
		render_shine(window, m.pos, m.color, 6.0f);
		
		// Add some smoke trail occasionally
		if (iteration % 5 == 0)
		{
			// Need non-const access or just use addSmoke which is non-const
		}
	}
}

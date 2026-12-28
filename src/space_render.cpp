// Drawing of bodies, civilizations, effects, dust and missiles.
#include "space.h"

#include <algorithm>
#include "HeatSim.h"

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
	window.setView(window.getDefaultView());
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

void Space::drawBlackHoleDiscs(sf::RenderTarget &window)
{
	for (const auto& planet : planets)
		planet.render_blackhole_disc(window);
}

void Space::drawPlanets(sf::RenderTarget &window)
{
	//DRAWING PLANETS
	// Life rings and civilization connections are drawn by the Life Drawing
	// visualization layer (visualization.cpp), not here.
	for (auto& planet : planets)
	{
		planet.render(window);
	}
}

void Space::drawLifeVisuals(sf::RenderTarget& window, const Planet& p)
{
	lType lt = p.getLife().getTypeEnum();
	if (lt < 1) return;

	sf::Vector2f pos(p.getx(), p.gety());
	float zoom = click_and_drag_handler.get_zoom();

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

void Space::drawCivConnections(sf::RenderTarget& window, const Planet& p, bool drawIndicatorsOnColonies)
{
	if (p.getLife().getTypeEnum() < 6) return;

	std::vector<size_t> members;
	for (const auto& planet : planets)
	{
		if (planet.getLife().getId() == p.getLife().getId())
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
				drawLifeVisuals(window, planets[idx]);
		}
	}
}

void Space::drawEffects(sf::RenderTarget &window)
{

	//EXPLOSIONS
	int inc = 1;
	if (timestep == 0) inc = 0;

	for(size_t i = 0; i < explosions.size(); )
	{
		explosions[i].move(timestep);

		if (explosions[i].getAge(inc) < explosions[i].maxLifeTime()) 
		{
			explosions[i].render(window);
			i++;
		}
		else
		{
			removeExplosion(i);
		}
	}

	//STARSHINE FADES
	for (size_t i = 0; i < starshine_fades.size(); )
	{
		starshine_fades[i].move(timestep);
		if (starshine_fades[i].getAge(inc) < starshine_fades[i].maxLifeTime())
		{
			starshine_fades[i].render(window);
			i++;
		}
		else
		{
			removeStarshineFade(i);
		}
	}
	
	//DUST (Moved to drawDust)
	//particles->render_all(window);

	//TRAILS
	for(size_t i = 0; i < trail.size(); )
	{
		trail[i].move(timestep);
		if (trail[i].getAge(inc) < trail[i].maxLifeTime() && !trail[i].killMe())
		{
			trail[i].render(window, click_and_drag_handler.get_zoom());
			i++;
		}
		else
		{
			removeTrail(i);
		}
	}

	drawMissiles(window);

    if (ship.isExist())
    {
        ship.renderProjectiles(window);
        ship.renderTug(window, *this);
        ship.renderCharge(window);
        ship.renderTrajectory(window, click_and_drag_handler.get_zoom());
    }

}

void Space::drawDust(sf::RenderTarget &window)
{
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

void Space::removeTrail(int ind)
{
	if (ind >= static_cast<int>(trail.size()) || ind < 0) return;

	auto it = trail.begin() + ind;
	*it = std::move(trail.back());
	trail.pop_back();

}

void Space::removeExplosion(int ind)
{
	if (ind >= static_cast<int>(explosions.size()) || ind < 0) return;

	auto it = explosions.begin() + ind;
	*it = std::move(explosions.back());
	explosions.pop_back();
}

void Space::removeStarshineFade(int ind)
{
	if (ind >= static_cast<int>(starshine_fades.size()) || ind < 0) return;

	auto it = starshine_fades.begin() + ind;
	*it = std::move(starshine_fades.back());
	starshine_fades.pop_back();
}

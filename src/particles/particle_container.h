#pragma once

#include <SFML/Graphics.hpp>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <string>
#include <cmath>

class IParticleContainer
{
public:
	virtual ~IParticleContainer() = default;
	virtual void update(const std::vector<Planet> & planets, const Bound &bound, double timestep, double curr_time, bool gravity_enabled, bool heat_enabled) = 0;
	virtual void render_all(sf::RenderTarget &w) = 0; // what is in its view
	virtual void add_particle(const sf::Vector2f& position, const sf::Vector2f& velocity, double size, double removal_time, double initial_temp, bool ice = false, double born = -1.0, double inner_heat = 0.0) = 0;
	// Removes up to this many particles that nobody will miss, to make room for new ones. Returns how many.
	// views: what is seen now, of each picture.
	virtual size_t remove_spent(size_t wanted, const std::vector<sf::FloatRect>& views, double curr_time) = 0;
	virtual void clear() = 0;
	virtual size_t size() const = 0;
	// Dust within reach of a body on a path that ends in it.
	virtual int countFallingInto(const Planet& body, double reach) const = 0;
	virtual std::string dumpParticles() const = 0;
	virtual bool loadParticles(const std::string& jsonArray, std::string& err) = 0;
};





#include <vector>
#include <array>
#include <algorithm>
#include <limits>
#include <numeric>

#include "legacy_particle.h"
#include "../physics_utils.h"

class DecimatedLegacyParticleContainer : public IParticleContainer
{
	constexpr static size_t decimation_factor{ 4 };

	std::array<std::vector<LegacyParticle>, decimation_factor> particles;
	std::vector<sf::Vertex> body_vertices, glow_vertices; // squares
	sf::Texture circle_texture;
	bool texture_initialized{ false };

	size_t current_dec_simulation_target{ 0 };
	void next_dec_simulation_target()
	{
		if (++current_dec_simulation_target >= decimation_factor)
			current_dec_simulation_target = 0;
	}

    void init_texture()
    {
        sf::Image img;
        img.create(32, 32);
        for (unsigned int y = 0; y < 32; ++y)
        {
            for (unsigned int x = 0; x < 32; ++x)
            {
                float dx = x - 15.5f;
                float dy = y - 15.5f;
                float dist = std::sqrt(dx * dx + dy * dy);
                float alpha = std::clamp(255.0f * (1.0f - dist / 16.0f), 0.0f, 255.0f);
                // Squaring alpha for a nicer radial falloff
                alpha = (alpha * alpha) / 255.0f;
                img.setPixel(x, y, sf::Color(255, 255, 255, static_cast<sf::Uint8>(alpha)));
            }
        }
        circle_texture.loadFromImage(img);
        circle_texture.setSmooth(true);
        texture_initialized = true;
    }

	static void append_square(std::vector<sf::Vertex>& vertices, sf::Vector2f pos, float r, sf::Color color)
	{
		// Copied, because making a sf::Vertex takes long: that is code in a DLL.
		static const sf::Vertex corners[4]{ { {}, { 0, 0 } }, { {}, { 32, 0 } }, { {}, { 32, 32 } }, { {}, { 0, 32 } } };
		sf::Vertex* square = &*vertices.insert(vertices.end(), corners, corners + 4);
		square[0].position = { pos.x - r, pos.y - r };
		square[1].position = { pos.x + r, pos.y - r };
		square[2].position = { pos.x + r, pos.y + r };
		square[3].position = { pos.x - r, pos.y + r };
		for (int i = 0; i < 4; ++i)
			square[i].color = color;
	}

public:

	struct CachedPlanet {
		float x, y;
		double mass, g_mass, radius, radius_sq;
		double thermal_energy;
		bool emits_heat;
		bool grace_active;
		float own_dust_sq; // a shedding body neither pulls nor swallows dust this near: it is its own stream
	};

	void update(const std::vector<Planet>& planets, const Bound& bound, double timestep, double curr_time, bool gravity_enabled, bool heat_enabled) override
	{
		next_dec_simulation_target();

		// Pre-filter and cache planet data for particle physics
		std::vector<CachedPlanet> cached;
		cached.reserve(planets.size());
		for (const auto& planet : planets)
		{
			if (planet.getMass() < DUST_MIN_PHYSICS_SIZE) continue;
			if (planet.isMarkedForRemoval()) continue; // an exploded body must not swallow its own dust
			cached.push_back({
				planet.getx(), planet.gety(),
				planet.getMass(), G * planet.getMass(),
				planet.getRadius(), planet.getRadius() * planet.getRadius(),
				(heat_enabled && planet.emitsHeat()) ? planet.giveThermalEnergy(timestep * decimation_factor) : 0.0,
				planet.emitsHeat(),
				planet.disintegrationGraceTimeIsActive(curr_time),
				planet.getSheddingTo() >= 0 ? static_cast<float>(std::pow(STREAM_FREE_RADIUS * planet.getRadius(), 2)) : 0.0f
			});
		}

		auto& target_particles = particles[current_dec_simulation_target];

		#pragma omp parallel for if(target_particles.size() > 500u)
		for (int i = 0; i < (int)target_particles.size(); ++i)
		{
			auto& particle = target_particles[i];

			for (const auto& cp : cached)
			{
				const auto curr_pos = particle.get_position();

				const auto dx = cp.x - curr_pos.x;
				const auto dy = cp.y - curr_pos.y;
				const auto distanceSquared = dx * dx + dy * dy;

				double dist = 1.0;
				bool dist_calculated = false;

				if (heat_enabled && cp.thermal_energy > 0)
				{
					dist = std::max(static_cast<double>(std::sqrt(distanceSquared)), 1.0);
					dist_calculated = true;

					double heat = calculate_heating(particle.get_radius(), cp.thermal_energy, dist);
					particle.absorb_heat(heat);
				}

				if (gravity_enabled && distanceSquared >= cp.own_dust_sq)
				{
					double real_dist;
					if (dist_calculated)
						real_dist = dist;
					else
						real_dist = std::sqrt(distanceSquared);

					if (real_dist < 0.1) real_dist = 0.1;

					const double r3 = real_dist * real_dist * real_dist;
					const double A_div_r3 = cp.g_mass / r3;

					const auto acceleration = sf::Vector2f(
						static_cast<float>(A_div_r3 * dx),
						static_cast<float>(A_div_r3 * dy)
					);

					const auto dv = static_cast<float>(timestep) * static_cast<float>(decimation_factor) * acceleration;
					particle.set_velocity(particle.get_velocity() + dv);
				}
			}

			particle.cool_down(timestep * decimation_factor);
		}

		for (auto& particle_vector : particles)
		{
			std::erase_if(particle_vector, [&](auto& particle) {
				if (particle.to_be_removed(curr_time)) return true;

				particle.move(timestep);

				if (bound.isActive() && bound.isOutside(particle.get_position()))
					return true;

				for (const auto& cp : cached)
				{
					const float dx = cp.x - particle.get_position().x;
					const float dy = cp.y - particle.get_position().y;
					const float distanceSquared = dx * dx + dy * dy;

					if (distanceSquared <= cp.radius_sq && !cp.grace_active && cp.own_dust_sq == 0.0f)
					{
						return true;
					}
				}
				return false;
			});
		}
	}

	void render_all(sf::RenderTarget& window) override
	{
        if (!texture_initialized) init_texture();

		const sf::Vector2f middle = window.getView().getCenter(), half = window.getView().getSize() / 2.0f;
		body_vertices.clear();
		glow_vertices.clear();
		for (const auto& particle_vector : particles)
			for (const auto& particle : particle_vector)
			{
				const sf::Vector2f pos = particle.get_position();
				const auto r = static_cast<float>(particle.get_render_radius());
				const auto glow = static_cast<float>(particle.get_glow_radius());
				const float reach = std::max(r, glow);
				if (std::abs(pos.x - middle.x) > half.x + reach || std::abs(pos.y - middle.y) > half.y + reach)
					continue;

				append_square(body_vertices, pos, r, particle.get_color());
				if (glow > 0.0f)
				{
					// Using higher alpha because the texture has falloff now
					sf::Color color = particle.get_glow_color();
					color.a = 120;
					append_square(glow_vertices, pos, glow, color);
				}
			}

		window.draw(glow_vertices.data(), glow_vertices.size(), sf::Quads, &circle_texture);
		window.draw(body_vertices.data(), body_vertices.size(), sf::Quads, &circle_texture);
	}

	void add_particle(const sf::Vector2f& position, const sf::Vector2f& velocity, double size, double removal_time, double initial_temp, bool ice = false, double born = -1.0, double inner_heat = 0.0) override
	{
		auto smallest_vector = std::min_element(particles.begin(),
			particles.end(), [](const auto& vec1, const auto& vec2) {return vec1.size() < vec2.size(); });

		smallest_vector->push_back(LegacyParticle(
			position,
			velocity,
			size,
			removal_time,
			initial_temp,
			ice,
			born,
			inner_heat
		));
	}

	// What is out of sight goes first, the farthest first. Of what can be seen only a little at a
	// time, and the coldest, which hardly shows. Never rings and belts, which are made to
	// last, or young dust: it belongs to what is going on.
	size_t remove_spent(size_t wanted, const std::vector<sf::FloatRect>& views, double curr_time) override
	{
		if (wanted == 0)
			return 0;
		struct Spent { double score; LegacyParticle* particle; };
		std::vector<Spent> hidden, seen;
		for (auto& bucket : particles)
			for (auto& particle : bucket)
			{
				const double age = particle.get_born() < 0.0 ? DUST_LIFESPAN_MAX : curr_time - particle.get_born();
				if (age < DUST_YOUNG || particle.get_removal_time() - curr_time > DUST_LIFESPAN_MAX)
					continue;
				const double size = std::max(particle.get_render_radius(), particle.get_glow_radius());
				bool visible = false;
				double distance = std::numeric_limits<double>::max(); // squared, from the nearest view
				for (const sf::FloatRect& view : views)
				{
					const sf::Vector2f offset = particle.get_position() - sf::Vector2f(view.left + view.width / 2, view.top + view.height / 2);
					visible = visible || !(size < DUST_TINY * view.width || std::abs(offset.x) > view.width / 2 + size || std::abs(offset.y) > view.height / 2 + size);
					distance = std::min(distance, static_cast<double>(offset.x) * offset.x + static_cast<double>(offset.y) * offset.y);
				}
				if (!visible)
					hidden.push_back({ distance, &particle });
				else if (age > DUST_OLD)
					seen.push_back({ -particle.get_shown_temp(), &particle });
			}

		size_t removed = 0;
		const auto removeBest = [&](std::vector<Spent>& spent, size_t count)
		{
			count = std::min(count, spent.size());
			std::nth_element(spent.begin(), spent.begin() + count, spent.end(), [](const Spent& a, const Spent& b) { return a.score > b.score; });
			for (size_t i = 0; i < count; ++i)
				spent[i].particle->mark_for_removal();
			removed += count;
		};
		removeBest(hidden, wanted);
		removeBest(seen, std::min(wanted - removed, static_cast<size_t>(DUST_SEEN_SHARE * size())));
		if (removed > 0)
			for (auto& bucket : particles)
				std::erase_if(bucket, [](const auto& particle) { return particle.is_marked_for_removal(); });
		return removed;
	}

	void clear() override
	{
		for (auto & vector : particles)
			vector.clear();
		current_dec_simulation_target = 0;
	}

	size_t size() const override
	{
		int total_size = std::accumulate(particles.begin(), particles.end(), 0, [](int sum, const auto& vec) {
			return sum + vec.size();
			});
		return total_size;
	}

	int countFallingInto(const Planet& body, double reach) const override
	{
		int count = 0;
		for (const auto& bucket : particles)
			for (const auto& particle : bucket)
			{
				const sf::Vector2f offset = particle.get_position() - body.getPosition();
				if (offset.x * offset.x + offset.y * offset.y < reach * reach
					&& willHit(offset, particle.get_velocity() - body.getVelocity(), G * body.getMass(), body.getRadius()))
					++count;
			}
		return count;
	}

	std::string dumpParticles() const override
	{
		auto num = [](double v) {
			if (!std::isfinite(v)) v = 0.0;
			std::ostringstream oss;
			oss << std::setprecision(17) << v;
			return oss.str();
		};
		std::ostringstream oss;
		oss << "[";
		size_t count = 0;
		bool first = true;
		for (const auto& bucket : particles)
		{
			for (const auto& p : bucket)
			{
				if (count++ >= 100000) break;
				if (!first) oss << ",";
				first = false;
				const auto pos = p.get_position();
				const auto vel = p.get_velocity();
				oss << "{\"x\":" << num(pos.x) << ",\"y\":" << num(pos.y)
					<< ",\"xv\":" << num(vel.x) << ",\"yv\":" << num(vel.y)
					<< ",\"size\":" << num(p.get_radius())
					<< ",\"temp\":" << num(p.get_temp())
					<< ",\"remove_at\":" << num(p.get_removal_time())
					<< ",\"ice\":" << (p.is_ice() ? 1 : 0);
				if (p.get_inner_heat() > 0.0)
					oss << ",\"inner_heat\":" << num(p.get_inner_heat());
				oss << "}";
			}
		}
		oss << "]";
		return oss.str();
	}

	bool loadParticles(const std::string& jsonArray, std::string& err) override
	{
		auto numberAt = [](const std::string& s, const std::string& key, double& out) {
			const std::string pat = "\"" + key + "\"";
			size_t pos = s.find(pat);
			if (pos == std::string::npos) return false;
			pos = s.find(':', pos + pat.size());
			if (pos == std::string::npos) return false;
			++pos;
			while (pos < s.size() && (s[pos] == ' ' || s[pos] == '\t')) ++pos;
			try {
				size_t used = 0;
				out = std::stod(s.substr(pos), &used);
				return used > 0;
			} catch (...) { return false; }
		};

		std::array<std::vector<LegacyParticle>, decimation_factor> loaded;
		size_t index = 0;
		size_t pos = 0;
		while (true)
		{
			size_t objStart = jsonArray.find('{', pos);
			if (objStart == std::string::npos) break;
			size_t objEnd = jsonArray.find('}', objStart);
			if (objEnd == std::string::npos) break;
			const std::string obj = jsonArray.substr(objStart, objEnd - objStart + 1);
			pos = objEnd + 1;

			double x, y, xv, yv, sz, temp;
			if (!numberAt(obj, "x", x) || !numberAt(obj, "y", y) || !numberAt(obj, "xv", xv) ||
				!numberAt(obj, "yv", yv) || !numberAt(obj, "size", sz) || !numberAt(obj, "temp", temp))
			{
				err = "particle missing required field";
				return false;
			}
			double removeAt = 1e15;
			numberAt(obj, "remove_at", removeAt);
			double iceFlag = 0.0;
			numberAt(obj, "ice", iceFlag);
			double innerHeat = 0.0;
			numberAt(obj, "inner_heat", innerHeat);
			if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(xv) || !std::isfinite(yv) ||
				!std::isfinite(sz) || !std::isfinite(temp) || !std::isfinite(removeAt) || !std::isfinite(innerHeat) ||
				sz <= 0.0 || sz > 1e6)
			{
				err = "particle has invalid numeric field";
				return false;
			}
			if (index >= 200000) { err = "too many particles"; return false; }
			loaded[index % decimation_factor].emplace_back(
				sf::Vector2f(static_cast<float>(x), static_cast<float>(y)),
				sf::Vector2f(static_cast<float>(xv), static_cast<float>(yv)),
				sz, removeAt, temp, iceFlag != 0.0, -1.0, std::clamp(innerHeat, 0.0, INNER_HEAT));
			++index;
		}
		particles = std::move(loaded);
		current_dec_simulation_target = 0;
		return true;
	}
};

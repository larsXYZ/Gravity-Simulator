#pragma once
#include <SFML/Graphics.hpp>
#include <vector>
#include <cmath>
#include <algorithm>
#include "CONSTANTS.h"

sf::Color mix_colors(sf::Color from, sf::Color to, double amount);

// The blackbody colour of glowing matter. Bodies and dust of the same temperature must look
// like the same material, so both take their colour from here.
sf::Color heat_color(double temp);

// What something with a colour of its own looks like at a temperature: unchanged up
// to 450 K, only the colour of the heat from 1,100 K.
sf::Color heated_color(sf::Color own, double temp);
sf::Color heated_color(sf::Color own, double temp, sf::Color hot); // hot: heat_color(temp), when it is known

// Calculates energy lost due to cooling (Stefan-Boltzmann law variant)
double calculate_cooling(double temp, double radius, double timestep);

// Calculates energy absorbed from a source (Inverse distance law variant)
double calculate_heating(double radius, double source_emitted_energy, double distance);

// Renders a glow/shine effect at a given position
void render_shine(sf::RenderTarget& window, sf::Vector2f position, const sf::Color& col, double luminosity);

// How strong a glow is at a distance of 0 (middle) to 1 (end). The same curve as in body.frag.
float glow_strength(float distance);

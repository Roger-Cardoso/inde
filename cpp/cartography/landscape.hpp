#pragma once
#include "ecology.hpp"
#include <array>
namespace inde::carto {
// Cartographic symbols anchored to the world, not an inventory of vegetation.
std::array<double, 3> landscape_colour(const BiomeAppearance &, double u,
    double v, double pixels, double radius_m, double sample_pixels = 1);
} // namespace inde::carto

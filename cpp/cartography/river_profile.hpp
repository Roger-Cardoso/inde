#pragma once
#include "unified_model.hpp"
#include <cairomm/context.h>
#include <stop_token>
namespace inde::carto {
struct RiverProfile {
  std::vector<Point> points;
  std::vector<double> flows;
  std::size_t bytes() const;
};
RiverProfile river_profile(const std::vector<Point> &, const std::vector<double> &,
                           double tolerance, std::stop_token = {});
double river_width(double flow, int order, double pixels_per_cell, double dry_ratio = 1);
void river_ribbon(const Cairo::RefPtr<Cairo::Context> &, const std::vector<Point> &,
                  const std::vector<double> &, int order, double pixels,
                  int grid_width, double dry_ratio = 1);
} // namespace inde::carto

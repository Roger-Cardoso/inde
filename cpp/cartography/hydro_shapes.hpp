#pragma once
#include "hydrology.hpp"
#include <cairomm/context.h>
namespace inde::carto {
struct WaterLakeShape {
  std::uint32_t id{};
  Paths rings;
  bool fallback{};
  double x0{}, y0{}, x1{}, y1{};
  std::size_t bytes{}, vertices{};
};
struct WaterDivideShape {
  std::uint32_t first{}, second{};
  std::vector<Point> points;
  double area_km2{}, x0{}, y0{}, x1{}, y1{};
  std::size_t bytes{};
};
struct WaterShapeGeometry {
  std::vector<std::shared_ptr<const WaterLakeShape>> lakes;
  std::vector<std::shared_ptr<const WaterDivideShape>> divides;
  std::vector<bool> fallback_lakes;
  std::size_t bytes{};
};
WaterShapeGeometry water_shapes(const Hydrology &, bool mercator,
                                std::stop_token = {});
void water_curve(const Cairo::RefPtr<Cairo::Context> &,
                 const std::vector<Point> &, bool closed, double shift = 0,
                 bool mercator = false);
} // namespace inde::carto

#pragma once
#include "earth_render.hpp"
#include "regional_model.hpp"
#include "unified_model.hpp"
#include <optional>

namespace inde::carto {
struct RegionPackage {
  std::string source_project;
  Region region;
  std::optional<Region> origin;
  Coordinate center{0,0};
  double zoom{200};
  double heading{},scale{1};
};
// Operates on the exact loaded atlas frame and selected visible rectangle.
// Refuses over-budget cuts rather than silently dropping/simplifying features.
RegionPackage cut_atlas(const EarthFrame &, const EarthViewport &, const EarthDisplay &,
                        const std::string &provenance);
RegionPackage package_region(const std::filesystem::path &, const std::string &,
                             Coordinate, double, const Placement * = nullptr);
RegionPackage package_regional(const std::filesystem::path &, const regional::Map &);
std::string encode_package(const RegionPackage &);
RegionPackage decode_package(const std::string &);
std::size_t narrative_links(const RegionPackage &);
std::string package_summary(const RegionPackage &);
}

#pragma once
#include "ecology.hpp"
#include "hydro_shapes.hpp"
#include "river_profile.hpp"
#include "hydrology.hpp"
#include <cairomm/context.h>
#include <list>
#include <memory>
#include <stop_token>
namespace inde::carto {
struct Projection;
struct AtlasKey {
  int z{}, x{}, y{};
  bool mercator{};
  int quality{1};
  bool operator==(const AtlasKey &) const = default;
};
struct AtlasFace {
  double x0{}, y0{}, x1{}, y1{};
  std::uint8_t biome{};
  std::uint32_t lake{};
};
struct AtlasEdge {
  Point a, b;
  std::uint8_t first{}, second{};
  bool locked{}, regional{};
  double half_width{};
};
struct AtlasRiver {
  std::uint32_t id{};
  int order{};
  double flow{}, dry{};
  Paths paths;
  std::vector<std::vector<double>> flows;
  std::vector<double> offsets;
};
struct AtlasLakeInstance {
  std::shared_ptr<const WaterLakeShape> shape;
  double shift{};
};
struct AtlasDivideInstance {
  std::shared_ptr<const WaterDivideShape> shape;
  double shift{};
};
struct AtlasTile {
  AtlasKey key;
  std::vector<AtlasLakeInstance> lakes;
  std::vector<AtlasDivideInstance> divides;
  std::vector<std::uint32_t> fallback_lakes;
  std::uint64_t fingerprint{};
  std::vector<AtlasFace> faces;
  std::vector<AtlasEdge> edges;
  std::vector<AtlasRiver> rivers;
  std::size_t bytes{}, vertices{};
};
struct AtlasStats {
  std::size_t hits{}, misses{}, prefetched{}, bytes{}, source_bytes{},
      vertices{}, water_paths{}, faces{}, lake_rings{}, basin_lines{}, river_lod_builds{}, river_lod_reuses{}, river_lod_bytes{};
  double prepare_ms{};
};
struct AtlasFrame {
  std::vector<std::shared_ptr<const AtlasTile>> tiles;
  AtlasStats stats;
};
class VectorAtlas {
public:
  static constexpr std::size_t cache_budget = 32 * 1024 * 1024;
  AtlasFrame prepare(const Projection &, std::shared_ptr<const Ecology>,
                     std::shared_ptr<const Hydrology>, int quality = 1,
                     double device_scale = 1, std::stop_token = {});
  void clear();

private:
  struct Source {
    std::shared_ptr<const WaterLakeShape> lake;
    std::shared_ptr<const WaterDivideShape> divide;
    Paths paths;
    std::vector<std::vector<double>> flows;
    std::uint32_t id{};
    int order{};
    double flow{}, dry{};
    double x0{}, y0{}, x1{}, y1{};
  };
  std::shared_ptr<const Hydrology> water_;
  bool mercator_{};
  std::string water_key_;
  std::vector<Source> sources_;
  std::vector<std::vector<std::size_t>> bins_;
  std::vector<std::size_t> broad_;
  std::vector<bool> fallback_lakes_;
  std::size_t source_bytes_{}, bytes_{};
  std::uint64_t water_generation_{};
  std::list<std::shared_ptr<const AtlasTile>> cache_;
  void index_water(std::shared_ptr<const Hydrology>, bool, std::stop_token);
};
struct AtlasPaintStats {
  std::size_t hits{}, misses{}, bytes{};
};
AtlasPaintStats atlas_paint_stats();
void clear_atlas_paint_cache();
void prewarm_atlas(const AtlasFrame &, const Projection &, const Ecology *,
                   const Hydrology *, bool landscape, bool borders, int filter,
                   bool water, bool dry, double device_scale,
                   std::stop_token = {}, bool basins = false);
void paint_atlas(const Cairo::RefPtr<Cairo::Context> &, const AtlasFrame &,
                 const Projection &, const Ecology *, const Hydrology *,
                 bool landscape, double opacity, bool borders, int filter,
                 bool water, bool basins, bool dry, std::stop_token = {});
} // namespace inde::carto

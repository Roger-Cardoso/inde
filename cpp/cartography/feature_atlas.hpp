#pragma once
#include "unified_model.hpp"
#include "vector_atlas.hpp"
#include <list>
namespace inde::carto {
struct Projection;
using VertexOrigins =
    std::vector<std::vector<std::pair<std::size_t, std::size_t>>>;
struct FeatureSource {
  Paths paths;
  double x0{}, y0{}, x1{}, y1{};
  std::string key;
  std::size_t bytes{};
};
struct FeatureTile {
  AtlasKey key;
  std::shared_ptr<const FeatureSource> source;
  Paths fills, strokes;
  std::vector<double> offsets;
  std::size_t bytes{}, vertices{};
};
struct FeatureStats {
  std::size_t source_hits{}, source_misses{}, tile_hits{}, tile_misses{},
      source_bytes{}, tile_bytes{}, draw_vertices{}, original_vertices{};
};
struct FeatureGeometry {
  Paths screen_paths;
  VertexOrigins origins;
  std::vector<std::shared_ptr<const FeatureTile>> tiles;
  bool visible{}, closed{};
  FeatureStats stats;
};
class FeatureAtlas {
public:
  static constexpr std::size_t source_budget = 16 * 1024 * 1024,
                               tile_budget = 32 * 1024 * 1024;
  FeatureGeometry prepare(const Feature &, const Region &, const Placement &,
                          const World &, const Projection &, int quality = 1,
                          double device_scale = 1, std::stop_token = {});
  void clear();

private:
  std::list<std::shared_ptr<const FeatureSource>> sources_;
  std::list<std::shared_ptr<const FeatureTile>> tiles_;
  std::size_t source_bytes_{}, tile_bytes_{};
};
void paint_feature_tiles(
    const Cairo::RefPtr<Cairo::Context> &,
    const std::vector<std::shared_ptr<const FeatureTile>> &, Kind,
    const Projection &, std::stop_token = {});
} // namespace inde::carto

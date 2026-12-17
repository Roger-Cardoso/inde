#pragma once
#include "authored_terrain.hpp"
#include "ecology_store.hpp"
#include "feature_atlas.hpp"
#include "geometry_reads.hpp"
#include "hydrology_store.hpp"
#include "procedural.hpp"
#include "unified_model.hpp"
#include "vector_atlas.hpp"
#include <cairomm/context.h>
#include <chrono>
#include <list>
#include <map>
#include <stop_token>

namespace inde::carto {
struct Projection {
  Camera camera;
  int width{}, height{};
  double pixels{};
  bool mercator{};
  Projection(Camera, int, int, bool mercator = false);
  Point screen(Coordinate) const;
  Coordinate coordinate(Point) const;
  std::vector<project::geo::Bounds> bounds() const;
};
struct Prepared {
  Feature feature;
  Region region;
  Placement placement;
  Paths screen_paths;
  bool closed{};
  VertexOrigins vertex_origins;
  std::vector<std::shared_ptr<const FeatureTile>> tiles;
};
struct Metrics {
  double read_ms{}, prepare_ms{}, draw_ms{}, generation_ms{};
  bool generation_cache_hit{};
  AtlasStats atlas{};
  FeatureStats features{};
  GeometryReadStats reads{};
  std::size_t decoded_bytes{}, terrain_bytes{}, cache_bytes{}, cache_hits{},
      loaded_chunks{}, vertices{}, culled_features{};
};
struct Request {
  std::filesystem::path project;
  std::string project_id, world_id;
  Camera camera;
  unsigned mask{all_layers};
  int width{}, height{};
  std::uint64_t ticket{};
  std::optional<Placement> preview;
  std::string compare_placement;
  bool restore_view{};
  std::optional<project::geo::TerrainBrush> brush{};
  bool relief{};
  bool mercator{};
  std::optional<project::geo::Planet> generation{};
  bool generation_copy_regions{true};
  bool depths{};
  AuthoringOptions authoring{};
  bool biomes{}, ecoregions{}, biome_landscape{};
  double ecology_opacity{.55};
  int biome_filter{};
  std::optional<EcologyOptions> ecology_generation{};
  std::shared_ptr<const Ecology> ecology_override{}, ecology_basis{};
  std::optional<HydroOptions> hydro_generation{};
  std::vector<HydroGuide> hydro_guides{};
  bool hydro_basins{}, dry_season{};
  std::vector<Point> editor_points{};
  std::optional<project::geo::TerrainPatch> terrain_override{};
  bool vector_tiles{true};
  int display_quality{1};
  double device_scale{1};
  bool cache_geometry{true};
};
struct HydroStroke {
  std::vector<Point> points;
  double width{};
  bool seasonal{};
  std::uint32_t reach{};
};
struct Frame {
  World world;
  Camera camera;
  int width{}, height{};
  unsigned mask{};
  std::uint64_t ticket{};
  std::string project_id, error;
  std::int64_t epoch{};
  std::vector<Prepared> items;
  std::vector<std::uint32_t> terrain;
  int terrain_width{}, terrain_height{};
  Metrics metrics;
  Catalog catalog;
  std::optional<View> restored{};
  std::optional<project::geo::TerrainPatch> terrain_preview{};
  int terrain_revision{};
  bool relief{};
  bool mercator{};
  std::optional<project::geo::Planet> source_planet{};
  std::shared_ptr<const project::geo::GeneratedPlanet> generated{};
  GenerationStats generated_stats{};
  int parent_terrain_revision{-1};
  bool depths{};
  AuthoringReport authoring_report{};
  Paths preservation_outlines;
  std::shared_ptr<const Ecology> ecology;
  bool ecology_preview{}, ecology_stale{};
  int ecology_binding_revision{-1};
  bool biomes{};
  std::shared_ptr<const Hydrology> hydro;
  bool hydro_preview{}, hydro_stale{};
  int hydro_binding_revision{-1};
  std::vector<HydroStroke> hydro_lines{};
  AtlasFrame atlas;
  Cairo::RefPtr<Cairo::ImageSurface> backdrop;
  std::vector<unsigned char> land_alpha;
  int mask_stride{};
  bool vector_tiles{}, biome_landscape{}, ecoregions{}, hydro_basins{},
      dry_season{};
  double ecology_opacity{.55};
  int biome_filter{}, display_quality{1};
  std::vector<Point> editor_points{};
};
class SceneBuilder {
public:
  Frame build(const Request &, std::stop_token = {});
  void clear();

private:
  struct TerrainEntry {
    std::string key;
    project::geo::TerrainChunk value;
  };
  std::list<TerrainEntry> terrain_cache_;
  VectorAtlas atlas_cache_;
  FeatureAtlas feature_cache_;
  GeometryReadCache geometry_reads_;
  void clear_scene();
  std::string context_;
  std::shared_ptr<const project::geo::GeneratedPlanet> generated_cache_;
  GenerationStats generation_stats_cache_;
  std::string generation_key_;
  AuthoringReport authoring_report_cache_;
  EcologyState ecology_cache_;
  std::int64_t ecology_epoch_{-1};
  std::shared_ptr<const Ecology> ecology_preview_cache_;
  std::string ecology_key_;
  HydroState hydro_cache_;
  std::int64_t hydro_epoch_{-1};
  std::shared_ptr<const Hydrology> hydro_preview_cache_;
  std::string hydro_key_;
};
void paint(const Cairo::RefPtr<Cairo::Context> &, const Frame &,
           const std::string &selected = {}, bool vertices = false);
const Prepared *pick(const Frame &, Point, double radius = 9);
std::optional<std::pair<std::size_t, std::size_t>>
pick_vertex(const Prepared &, Point, double radius = 10);
double distance_to_segment(Point, Point, Point);
Camera fit_region(const Region &, const Placement &, const World &, int width,
                  int height, bool mercator = false);
} // namespace inde::carto

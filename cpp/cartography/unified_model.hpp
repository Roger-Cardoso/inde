#pragma once
#include "inde/application/project_service.hpp"
#include "inde/project/cartography.hpp"
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace inde::carto {
using Coordinate = project::geo::Coordinate;
struct Point {
  double x{}, y{};
  bool operator==(const Point &) const = default;
};
using Paths = std::vector<std::vector<Point>>;
enum class Kind { City, River, Bridge, Ridge, Road, Territory, Boundary, Land,
                  Lake, Biome, Ecoregion, Contour, DepthContour, Label };
bool area_kind(Kind);
bool point_kind(Kind);
enum class Layer {
  Terrain,
  Water,
  Places,
  Roads,
  Areas,
  Boundaries,
  Labels,
  Context
};
constexpr unsigned all_layers = 255;
struct World {
  std::string id, name, planet_id;
  bool earth{};
  double radius_m{6371000};
};
struct Feature {
  std::string id, region_id, origin_id, entity_id, external_id, name, note,
      geometry_id;
  Kind kind{Kind::City};
  Layer layer{Layer::Places};
  std::int64_t revision{};
  Paths paths;
};
struct Region {
  std::string id, name, parent_id, source;
  bool geographic{}, frozen{};
  double width_m{120000}, height_m{84000};
  std::int64_t revision{};
  std::vector<Feature> features;
};
struct Placement {
  std::string id, world_id, region_id;
  Coordinate anchor{-42, -15};
  double heading{}, scale{1};
  bool enabled{true};
  std::int64_t revision{};
};
struct Camera {
  Coordinate center{-42, -15};
  double zoom{1};
  bool operator==(const Camera &) const = default;
};
struct View {
  Camera camera;
  unsigned mask{all_layers};
  std::string selected_placement;
  bool relief{};
  bool mercator{};
  bool depths{};
  bool biomes{}, ecoregions{}, biome_landscape{};
  double ecology_opacity{.55};
  bool hydro_basins{}, dry_season{};
  int display_quality{1};
};
struct Catalog {
  std::vector<World> worlds;
  std::vector<Region> regions;
  std::vector<Placement> placements;
  std::string project_id;
  std::int64_t epoch{};
};
struct RegionAdoption {
  World world;
  Region region;
  Placement placement;
};

std::string layer_name(Layer);
std::string kind_name(Kind);
Layer layer_for(Kind);
double normalize(double);
Coordinate to_world(Point, const Region &, const Placement &, double radius);
Point to_local(Coordinate, const Region &, const Placement &, double radius);
void validate(const Region &, const Feature &);
void validate(const Region &, const Placement &, const World &);
std::string encode_paths(const Paths &);
Paths decode_paths(const std::string &);
std::string content_hash(const Paths &);
bool same_geometry(const Feature &, const Feature &);

struct AuthoringOptions {
  bool preserve_locks{}, preserve_region{}, guide_vectors{}, exact_copy{};
  std::string placement_id;
  double feather_degrees{1.5};
  std::string landform{"mixed"};
  double formation_strength{.65}, formation_heading{}, slope_softening{};
  double ridge_detail{}, talus_strength{}, fluvial_strength{}, fine_relief{};
};
struct AuthoringReport {
  std::size_t preserved_samples{}, guided_samples{}, conflict_samples{},
      changed_samples{}, guide_features{};
  double cell_km{}, influence_km{};
  std::string source_locks_sha256;
};
class GeometryReadCache;
class Repository {
public:
  explicit Repository(std::filesystem::path project)
      : project_(std::move(project)) {}
  Catalog catalog() const;
  Region region(const std::string &, bool geometry = true,
                unsigned mask = all_layers,
                const std::vector<project::geo::Bounds> &bounds = {},
                GeometryReadCache *cache = nullptr) const;
  Region origin(const std::string &, unsigned mask = all_layers,
                GeometryReadCache *cache = nullptr) const;
  View view(const std::string &) const;
  void save_view(const std::string &, const View &) const;
  Placement insert(const std::string &source, const std::string &world,
                   Placement, bool derive = true) const;
  Placement move(const Placement &expected, Placement desired) const;
  Placement fork(const Placement &expected, const std::string &name) const;
  Feature replace(const Feature &expected, const Feature &desired) const;
  void unbind(const Feature &expected) const;
  std::size_t geometry_count() const;
  std::size_t geometry_bytes() const;
  World accept_generation(const project::geo::GeneratedPlanet &,
                          const std::string &parent_world,
                          std::int64_t expected_epoch,
                          int parent_terrain_revision, bool copy_vectors,
                          const AuthoringOptions & = {},
                          const AuthoringReport & = {}) const;
  World fork_world(const std::string &, const std::string &,
                   std::int64_t expected_epoch,
                   int expected_terrain_revision) const;
  AuthoringOptions formation_options(const std::string &) const;
  void add_world(const World &) const;
  void add_region(const Region &) const;
  // Creation/import is atomic and always assigns new cartographic identities.
  RegionAdoption adopt_region(const Region &, const std::optional<Region> &origin,
      const std::string &world, Coordinate anchor, std::int64_t expected_epoch,
      bool detach_links, const std::string &source_project = {},
      double heading = 0, double scale = 1) const;
  Feature add_feature(const std::string &region, std::int64_t expected_revision,
                      Feature) const;

private:
  std::filesystem::path project_;
};
std::filesystem::path prepare_demo(const std::filesystem::path &destination,
                                   const std::filesystem::path &packages);
} // namespace inde::carto

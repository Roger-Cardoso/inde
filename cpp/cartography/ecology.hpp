#pragma once
#include "biome_catalog.hpp"
#include "procedural.hpp"
#include "unified_model.hpp"
#include <filesystem>
#include <memory>
#include <stop_token>
namespace inde::carto {
struct EcologyOptions {
  double equator_c{28}, moisture{1}, seasonality{.35}, wind_degrees{90},
      orography{1};
  int version{1};
  bool operator==(const EcologyOptions &) const = default;
};
struct EcoCell {
  std::int16_t temperature10{};
  std::uint16_t rain_mm{};
  std::uint8_t biome{};
  std::uint32_t region{};
  bool operator==(const EcoCell &) const = default;
};
struct EcoRegion {
  std::uint32_t id{};
  int biome{};
  std::size_t cells{};
  double area_km2{}, temperature_c{}, rain_mm{};
  std::string name, note;
  std::string uid{}, parent_uid{}, entity_id{};
};
struct BiomeAppearance {
  bool enabled{};
  std::string formation{"forest"};
  std::uint32_t ground{0xb9b68a}, vegetation{0x496e55};
  double density{.65}, scale_km{120}, variation{.12}, transition{.18};
  bool operator==(const BiomeAppearance &) const = default;
};
struct BiomeDefinition {
  int id{};
  std::string name, description;
  std::uint32_t colour{};
  bool automatic{};
  double min_temperature{-150}, max_temperature{80}, min_rain{},
      max_rain{12000}, min_elevation{}, max_elevation{30000};
  int priority{};
  BiomeAppearance appearance{};
};
struct Ecology {
  int width{}, height{}, terrain_revision{};
  std::string planet_id, terrain_sha, world_id, version_id;
  int ordinal{}, metadata_revision{};
  bool stale{};
  EcologyOptions options;
  std::vector<EcoCell> cells;
  std::vector<EcoRegion> regions;
  double radius_m{6371000};
  std::vector<BiomeDefinition> definitions{};
  std::vector<std::uint8_t> protected_cells{};
  std::string hydro_sha{};
  std::vector<std::string> reconciliation{};
};
struct Hydrology;
std::string biome_name(const Ecology &, int);
std::uint32_t biome_colour(const Ecology &, int);
BiomeAppearance biome_appearance(const Ecology &, int);
void validate(const BiomeAppearance &);
void validate(const BiomeDefinition &);
void normalize_ecoregions(Ecology &, double radius_m = 0);
Ecology regenerate_ecology(const project::geo::GeneratedPlanet &,
                           const EcologyOptions &, const Ecology *previous,
                           const Hydrology *, std::stop_token = {});
std::vector<std::uint8_t> ecology_circle(const Ecology &, Coordinate,
                                         double radius_degrees);
std::vector<std::uint8_t> ecology_polygon(const Ecology &,
                                          const std::vector<Point> &);
void paint_ecology(Ecology &, const std::vector<std::uint8_t> &, int biome,
                   const std::string &name, bool protect = true,
                   const std::string &region_uid = {});
void split_ecoregion(Ecology &, const std::string &uid,
                     const std::vector<std::uint8_t> &,
                     const std::string &name);
void merge_ecoregions(Ecology &, const std::string &a, const std::string &b);
void protect_ecoregion(Ecology &, const std::string &, bool);
std::string ecology_metadata(const Ecology &);
void read_ecology_metadata(Ecology &, const std::string &);
void validate(const EcologyOptions &);
void validate(const Ecology &);
Ecology generate_ecology(const project::geo::GeneratedPlanet &,
                         const EcologyOptions &, std::stop_token = {});
std::string ecology_options_json(const EcologyOptions &);
EcologyOptions ecology_options_from_json(const std::string &);
std::vector<std::uint8_t> encode_ecology_cells(const Ecology &);
void decode_ecology_cells(Ecology &, const std::vector<std::uint8_t> &);
std::string ecology_hash(const Ecology &);
const EcoCell *ecology_at(const Ecology &, project::geo::Coordinate);
} // namespace inde::carto

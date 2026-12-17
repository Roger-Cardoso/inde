#pragma once
#include "ecology.hpp"
#include "unified_model.hpp"
namespace inde::carto {
struct HydroOptions {
  double stream_area_km2{25000}, runoff{.35}, lake_depth_m{20},
      closed_rain_mm{450}, seasonality{.35};
  bool closed_basins{true};
  EcologyOptions climate{};
  int version{1};
  bool operator==(const HydroOptions &) const = default;
};
struct HydroGuide {
  std::string uid, name, note;
  Paths paths; // geographic lon/lat, source to mouth for rivers
  bool lake{}, protected_area{true}, closed{}, seasonal{};
  std::string mode{"guide"}; // guide, fixed, information
  double level_m{};
};
struct HydroCell {
  std::int32_t receiver{-1};
  float area_km2{}, flow_m3s{};
  std::int16_t surface_m{};
  std::uint32_t lake{}, basin{};
  std::uint8_t order{};
};
struct HydroReach {
  std::uint32_t id{}, basin{};
  std::vector<std::uint32_t> cells;
  std::uint8_t order{};
  double flow_m3s{}, dry_flow_m3s{}, area_km2{}, length_km{};
};
struct HydroLake {
  std::uint32_t id{};
  double area_km2{}, level_m{};
  bool closed{};
};
struct Hydrology {
  int width{}, height{}, terrain_revision{}, ordinal{};
  bool stale{};
  std::string world_id, planet_id, terrain_sha, version_id, data_sha;
  HydroOptions options;
  std::vector<HydroCell> cells;
  std::vector<HydroReach> reaches;
  std::vector<HydroLake> lakes;
  std::vector<HydroGuide> guides;
  std::vector<std::string> conflicts;
};
struct ClimateField {
  int width{}, height{};
  std::vector<std::int16_t> elevation;
  std::vector<double> temperature, rain;
};
ClimateField generate_climate(const project::geo::GeneratedPlanet &,
                              const EcologyOptions &, std::stop_token = {});
void validate(const HydroOptions &);
void validate(const Hydrology &);
Hydrology generate_hydrology(const project::geo::GeneratedPlanet &,
                             const HydroOptions &,
                             const std::vector<HydroGuide> &guides = {},
                             std::stop_token = {});
std::vector<std::uint8_t> encode_hydrology(const Hydrology &);
void decode_hydrology(Hydrology &, const std::vector<std::uint8_t> &);
std::string hydrology_hash(const Hydrology &);
std::string hydro_metadata(const Hydrology &);
void read_hydro_metadata(Hydrology &, const std::string &);
std::size_t hydro_index(const Hydrology &, Coordinate);
Coordinate hydro_coordinate(const Hydrology &, std::size_t);
project::geo::TerrainPatch
hydro_terrain_patch(const project::geo::GeneratedPlanet &, const Hydrology &);
void refine_fluvial_relief(project::geo::GeneratedPlanet &, double,
                           std::stop_token = {});
} // namespace inde::carto

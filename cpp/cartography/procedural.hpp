#pragma once
#include "inde/project/cartography.hpp"
#include <map>
#include <stop_token>
#include <string>

namespace inde::carto {
struct Ecology;
struct Hydrology;
inline constexpr int quality_generator_version = 2;
inline constexpr int authoring_generator_version = 3;
// The recipe is the persisted Planet tuple plus the generator version.
// Fragmentation: 1 supercontinent; 2..4 continental groups; 5..8 archipelagos.
project::geo::GeneratedPlanet generate_quality(project::geo::Planet,
                                               std::stop_token = {});
double continental_field(const project::geo::Planet &,
                         project::geo::Coordinate);
struct GenerationStats {
  double water_percent{}, lowland_percent{}, largest_land_percent{};
  std::size_t land_components{}, small_islands{}, finest_samples{};
  int minimum{}, maximum{};
};
GenerationStats generation_stats(const project::geo::GeneratedPlanet &);
std::string terrain_hash(const project::geo::GeneratedPlanet &);
struct TerrainRaster {
  std::vector<std::uint32_t> pixels;
  int width{}, height{};
  std::vector<unsigned char> land_alpha;
  int mask_stride{};
};
// Antialiased sea-level contour from the existing grid; no invented DEM detail.
TerrainRaster raster_terrain(
    const project::geo::Planet &,
    const std::map<project::geo::ChunkKey, project::geo::TerrainChunk> &,
    project::geo::Coordinate camera, double pixels, int width, int height,
    bool relief, bool mercator, std::stop_token = {}, bool depths = false,
    const Ecology *ecology = nullptr, double opacity = .55, bool regions = true,
    int biome_filter = 0, const Hydrology *hydro = nullptr, bool basins = false,
    bool base_visible = true, bool landscape = false, double sample_scale = 1,
    int display_quality = 0, bool land_mask = false,
    bool water_surfaces = true);
} // namespace inde::carto

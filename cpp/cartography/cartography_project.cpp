#include "cartography_project.hpp"

#include "inde/persistence/sqlite_database.hpp"

namespace inde::carto {
void copy_project_identity(persistence::SqliteDatabase &database,
                           const std::string &old_id,
                           const std::string &new_id) {
  auto exists = database.prepare(
      "SELECT 1 FROM sqlite_master WHERE type='table' AND name=?");
  for (const char *table : {
           "regional_cartography_maps", "regional_cartography_features",
           "unified_worlds", "unified_regions", "unified_geometries",
           "unified_features", "unified_placements", "unified_views",
           "procedural_planets", "procedural_terrain_locks", "procedural_worlds",
           "authored_planets", "authored_terrain_locks", "ecology_blobs",
           "ecology_versions", "ecology_active", "ecology_bindings", "hydro_blobs",
           "hydro_versions", "hydro_active",
       }) {
    exists.bind(1, std::string(table));
    const bool installed = exists.step();
    exists.reset();
    if (!installed)
      continue;
    auto move = database.prepare("UPDATE " + std::string(table) +
                                 " SET project_id=? WHERE project_id=?");
    move.bind(1, new_id);
    move.bind(2, old_id);
    move.run();
  }
}
}

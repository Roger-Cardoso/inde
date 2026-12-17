#pragma once
#include "inde/persistence/sqlite_database.hpp"
#include "procedural.hpp"
#include <filesystem>
namespace inde::carto {
std::vector<project::geo::Planet>
read_all_planets(const std::filesystem::path &);
persistence::SqliteStatement prepare_terrain(persistence::SqliteDatabase &,
                                             const std::string &sql,
                                             const std::string &planet);
void install_quality_storage(persistence::SqliteDatabase &);
} // namespace inde::carto

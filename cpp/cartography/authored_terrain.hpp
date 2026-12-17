#pragma once
#include "procedural.hpp"
#include "unified_model.hpp"
namespace inde::carto {
struct AuthoringInputs {
  std::optional<project::geo::GeneratedPlanet> source;
  std::vector<project::geo::TerrainLock> locks;
  std::optional<Region> region;
  Placement placement;
};
struct AuthoredResult {
  project::geo::GeneratedPlanet terrain;
  AuthoringReport report;
};
project::geo::GeneratedPlanet load_terrain(const std::filesystem::path &,
                                           const std::string &,
                                           std::stop_token = {});
AuthoredResult generate_authored(project::geo::Planet, const AuthoringOptions &,
                                 const AuthoringInputs &, std::stop_token = {});
std::string locks_hash(const std::vector<project::geo::TerrainLock> &);
std::string authoring_recipe(const AuthoringOptions &, const AuthoringReport &);
} // namespace inde::carto

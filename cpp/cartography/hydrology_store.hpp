#pragma once
#include "hydrology.hpp"
#include "inde/persistence/sqlite_database.hpp"
namespace inde::carto {
struct HydroVersion {
  std::string id;
  int ordinal{}, terrain_revision{};
  std::string created_at;
};
struct HydroState {
  std::shared_ptr<const Hydrology> layer;
  int binding_revision{-1};
};
class HydroRepository {
public:
  explicit HydroRepository(std::filesystem::path p) : path_(std::move(p)) {}
  HydroState active(const std::string &, bool cells = true) const;
  std::vector<HydroVersion> versions(const std::string &) const;
  std::string accept(const std::string &, const Hydrology &, std::int64_t epoch,
                     int expected_binding) const;
  void restore(const std::string &, const std::string &,
               int expected_binding) const;

private:
  std::filesystem::path path_;
};
void clone_hydro_binding(persistence::SqliteDatabase &, const std::string &,
                         const std::string &, const std::string &, int,
                         bool exact = true);
} // namespace inde::carto

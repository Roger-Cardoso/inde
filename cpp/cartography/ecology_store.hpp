#pragma once
#include "ecology.hpp"
#include "inde/persistence/sqlite_database.hpp"
namespace inde::carto {
struct EcologyVersion {
  std::string id;
  int ordinal{}, terrain_revision{};
  std::string created_at;
};
struct EcologyState {
  std::shared_ptr<const Ecology> layer;
  int binding_revision{-1};
};
class EcologyRepository {
public:
  explicit EcologyRepository(std::filesystem::path p) : path_(std::move(p)) {}
  EcologyState active(const std::string &world, bool cells = true) const;
  std::vector<EcologyVersion> versions(const std::string &) const;
  std::string accept(const std::string &world, const Ecology &,
                     std::int64_t epoch, int expected_binding) const;
  void restore(const std::string &world, const std::string &version,
               int expected_binding) const;
  void rename(const std::string &world, std::uint32_t region,
              const std::string &name, const std::string &note,
              int expected_binding, int expected_metadata) const;

private:
  std::filesystem::path path_;
};
void clone_ecology_binding(persistence::SqliteDatabase &,
                           const std::string &source_world,
                           const std::string &new_world,
                           const std::string &new_planet, int source_revision,
                           bool exact = true);
} // namespace inde::carto

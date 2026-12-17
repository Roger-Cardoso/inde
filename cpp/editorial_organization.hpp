#pragma once
#include "inde/application/project_service.hpp"
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace inde::editorial {
struct Placement {
  std::string structure, document;
  std::optional<std::string> node;
  std::int64_t position{};
  bool operator==(const Placement &) const = default;
};
struct Organization {
  std::string work, structure, name;
  bool principal{};
  std::vector<project::StructuralNode> nodes;
  std::vector<Placement> placements;
};
struct Snapshot {
  std::vector<Organization> organizations;
  std::vector<project::DocumentSummary> documents;
  std::int64_t revision{};
  bool can_undo{}, can_redo{};
};
// Read is side-effect free, including for schema-37 projects without this
// extension. A placement is a reference; it never owns or duplicates prose.
Snapshot read(application::ProjectService &);
void place(application::ProjectService &, const Placement &,
           std::int64_t expected);
void step_history(application::ProjectService &, bool redo,
                  std::int64_t expected);
void copy_placements(application::ProjectService &, const std::string &source,
                     const std::string &target, std::int64_t expected);
std::vector<project::DocumentSummary>
documents_for_node(application::ProjectService &, const std::string &node);
} // namespace inde::editorial

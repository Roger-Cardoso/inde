#pragma once
#include <string>
namespace inde::ui {
// Old saved views remain usable after consolidating the editor's instruments.
inline std::string canonical_editor_specialty(const std::string &id) {
  if (id == "narrative")
    return "text";
  if (id == "math" || id == "formulas" || id == "tables")
    return "composition";
  if (id == "linguistic" || id == "bindings")
    return "semantic";
  return id;
}
inline bool editor_specialty_group_visible(const std::string &group,
                                           const std::string &active) {
  return group != "narrative" &&
         (group == "all" || canonical_editor_specialty(group) ==
                                canonical_editor_specialty(active));
}
} // namespace inde::ui

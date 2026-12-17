#pragma once
#include "inde/project/writing.hpp"
#include <array>
#include <map>
namespace inde::project {
inline constexpr const char *narrative_section_type = "inde.author.narrative-section";
struct NarrativeField {
  bool local{};
  std::string text;
  bool operator==(const NarrativeField &) const = default;
};
struct NarrativeSection {
  std::string id, anchor_id, name, parent;
  bool passage{};
  std::size_t start{}, end{};
  bool resolved{}, include_end{};
  // Free text is permanent author data. Future structured sources must be
  // additional selectable slots, never replacements/conversions of this text.
  std::array<NarrativeField, 3> fields;
  std::vector<std::string> objects;
};
struct NarrativeContext {
  std::vector<std::string> path;
  std::array<std::string, 3> values, origins;
  bool ambiguous{};
};
// Built once per completed content/layer revision; cursor queries do not copy
// prose, inspect fingerprints, save, or reconstruct GTK widgets.
class NarrativeIndex {
public:
  NarrativeIndex(const std::vector<DocumentAnchor> &, const DocumentSemantics &);
  [[nodiscard]] NarrativeContext at(std::size_t position) const;
  [[nodiscard]] const std::vector<NarrativeSection> &sections() const { return sections_; }
private:
  std::vector<NarrativeSection> sections_;
  std::map<std::string, std::size_t> ids_;
};
void validate_narrative_sections(const Document &);
} // namespace inde::project

#pragma once
#include "inde/application/document_edit_session.hpp"
#include <optional>
namespace inde::application {
enum class NarrativeItemKind { Section, Block };
struct NarrativePosition {
  NarrativeItemKind kind{};
  std::string id, parent;
  std::size_t depth{}, start{}, end{}, sibling_index{};
  bool empty{};
  bool operator==(const NarrativePosition &) const = default;
};
// Destination is an identity in one parent's child list; empty before = end.
// No geometry, alignment, side-by-side layout or UI command exists here.
struct NarrativeDestination { std::string parent, before; };
[[nodiscard]] std::vector<NarrativePosition> narrative_structure(const project::Document &);
[[nodiscard]] DocumentEditState move_narrative_section(
    const DocumentEditState &, const std::string &section, const NarrativeDestination &);
[[nodiscard]] DocumentEditState move_block_to_narrative_position(
    const DocumentEditState &, const std::string &block, const NarrativeDestination &);
// Existing block keyboard movement can discover a header-only neighbour.
[[nodiscard]] std::optional<DocumentEditState> enter_adjacent_empty_narrative_section(
    const DocumentEditState &, int direction);
}

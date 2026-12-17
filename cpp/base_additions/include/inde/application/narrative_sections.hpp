#pragma once
#include "inde/application/document_edit_session.hpp"
#include "inde/project/narrative_sections.hpp"
namespace inde::application {
[[nodiscard]] DocumentEditState insert_narrative_paragraph(const DocumentEditState &);
[[nodiscard]] std::optional<DocumentEditState> absorb_narrative_block(const DocumentEditState &);
[[nodiscard]] DocumentEditState move_narrative_block(const DocumentEditState &, int direction);
// Structural drafts never edit prose. The caller previews both context policies
// and commits the selected draft through the normal document transaction.
enum class NarrativeMergePolicy { PreserveTransition, AdoptFirst };
[[nodiscard]] project::Document split_narrative_section(
    const project::Document &, const std::string &, std::size_t,
    bool preserve_context, bool objects_to_second = false);
[[nodiscard]] project::Document merge_narrative_sections(
    const project::Document &, const std::string &, const std::string &,
    NarrativeMergePolicy);
[[nodiscard]] std::optional<DocumentEditState> remove_narrative_section_at_start(const DocumentEditState &);
[[nodiscard]] project::Document ensure_narrative_section(const project::Document &, std::size_t);
[[nodiscard]] DocumentEditState start_narrative_section(const DocumentEditState &, bool nested = false);
[[nodiscard]] project::Document attach_narrative_objects(const project::Document &, const std::string &, const std::vector<std::string> &);
// All commands return drafts. The existing editor commits one undoable change
// and uses its existing CAS/save/recovery protocol.
[[nodiscard]] project::Document create_narrative_section(
    const project::Document &, std::string name, std::string parent,
    std::size_t start, std::size_t end,
    const std::array<project::NarrativeField, 3> &, bool passage = false);
[[nodiscard]] project::Document update_narrative_section(
    const project::Document &, const std::string &,
    std::string name, const std::array<project::NarrativeField, 3> &);
[[nodiscard]] project::Document remove_narrative_section(
    const project::Document &, const std::string &, bool preserve_context);
[[nodiscard]] DocumentEditState leave_narrative_section(
    const DocumentEditState &, const std::string &);
} // namespace inde::application

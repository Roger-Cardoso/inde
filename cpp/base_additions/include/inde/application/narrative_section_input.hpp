#pragma once
#include "inde/application/document_edit_session.hpp"
namespace inde::application {
// Explicit input in a header-only scope. Ordinary orphan typing keeps its
// existing rules; this command never guesses between coincident headings.
[[nodiscard]] DocumentEditState write_narrative_section(
    const DocumentEditState &, const std::string &section, const std::string &text);
[[nodiscard]] DocumentEditState reserve_narrative_paragraph(
    const DocumentEditState &, const std::string &section);
}

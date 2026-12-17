#pragma once
#include "inde/project/writing.hpp"
namespace inde::ui {
struct TextEntityLink {
  std::string entity, annotation, field, note;
  std::size_t start{}, end{};
};
// Explicit, resolved interval links only; never guesses from the written name.
std::vector<TextEntityLink> text_entity_links(const project::Document &);
} // namespace inde::ui

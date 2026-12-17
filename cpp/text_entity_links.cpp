#include "text_entity_links.hpp"
#include "inde/project/document_state.hpp"
#include "inde/project/narrative_sections.hpp"
#include <unordered_map>
namespace inde::ui {
std::vector<TextEntityLink>
text_entity_links(const project::Document &document) {
  std::vector<TextEntityLink> out;
  const auto length = project::utf8_character_count(document.content);
  std::unordered_map<std::string, const project::DocumentAnchor *> anchors;
  std::unordered_map<std::string, project::AnchorResolution> evidence;
  for (const auto &a : document.anchors)
    if (a.start_offset < a.end_offset && a.end_offset <= length)
      anchors[a.id] = &a;
  for (const auto &e : document.semantics.anchors)
    evidence[e.anchor_id] = e.state;
  for (const auto &a : document.semantics.annotations) {
    if (a.status == "archived" ||
        a.scope != project::AnnotationScope::Interval ||
        a.type_key == project::narrative_section_type)
      continue;
    const auto at = anchors.find(a.anchor_id);
    const auto state = evidence.find(a.anchor_id);
    if (at == anchors.end() || state == evidence.end() ||
        state->second != project::AnchorResolution::Resolved)
      continue;
    for (const auto &[field, value] : a.fields)
      if (value.kind == project::SemanticFieldKind::Entity)
        for (const auto &id : value.values)
          if (!id.empty())
            out.push_back({id, a.id, field, a.notes, at->second->start_offset,
                           at->second->end_offset});
  }
  for (const auto &r : document.entity_references)
    if (r.anchor_id) {
      const auto at = anchors.find(*r.anchor_id);
      const auto state = evidence.find(*r.anchor_id);
      if (at == anchors.end() ||
          (state != evidence.end() &&
           state->second != project::AnchorResolution::Resolved))
        continue;
      out.push_back({r.entity_id,
                     {},
                     "Vínculo com a ficha",
                     r.notes,
                     at->second->start_offset,
                     at->second->end_offset});
    }
  return out;
}
} // namespace inde::ui

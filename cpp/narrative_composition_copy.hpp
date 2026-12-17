#pragma once
#include "inde/application/semantic_anchor_engine.hpp"
#include "inde/project/writing.hpp"
#include <algorithm>
#include <set>
#include <vector>

namespace inde::experimental {
// A contained child carries its clipped ancestry, including the free authorial
// context. The complete source remains frozen; this never edits that source.
inline void complete_narrative_slice(const project::Document &source,
                                    project::Document &target,
                                    std::size_t start, std::size_t end,
                                    std::vector<std::string> &warnings) {
  std::set<std::string> included;
  std::vector<std::string> parents;
  const auto parent = [](const auto &annotation) {
    const auto p = annotation.fields.find("parent");
    return p == annotation.fields.end() || p->second.values.empty()
               ? std::string{} : p->second.values.front();
  };
  for (const auto &a : target.semantics.annotations) {
    included.insert(a.id);
    if (a.type_key == "inde.author.narrative-section" && !parent(a).empty())
      parents.push_back(parent(a));
  }
  bool extended = false;
  for (std::size_t i = 0; i < parents.size(); ++i) {
    if (included.contains(parents[i])) continue;
    const auto a = std::find_if(source.semantics.annotations.begin(), source.semantics.annotations.end(),
                               [&](const auto &v) { return v.id == parents[i]; });
    if (a == source.semantics.annotations.end() || a->type_key != "inde.author.narrative-section")
      throw std::runtime_error("Seção superior da origem não encontrada");
    const auto anchor = std::find_if(source.anchors.begin(), source.anchors.end(),
                                    [&](const auto &v) { return v.id == a->anchor_id; });
    if (anchor == source.anchors.end()) throw std::runtime_error("Seção sem âncora na origem");
    auto clipped = *anchor;
    const auto left = std::max(start, clipped.start_offset), right = std::min(end, clipped.end_offset);
    if (left > right) throw std::runtime_error("Hierarquia não atravessa o recorte");
    clipped.start_offset = left - start; clipped.end_offset = right - start;
    if (std::none_of(target.anchors.begin(), target.anchors.end(), [&](const auto &v) { return v.id == clipped.id; })) {
      target.anchors.push_back(clipped);
      target.semantics.anchors.push_back(application::SemanticAnchorEngine::evidence(target, clipped, true));
    }
    target.semantics.annotations.push_back(*a); included.insert(a->id);
    if (!parent(*a).empty()) parents.push_back(parent(*a));
    extended = true;
  }
  if (extended) warnings.push_back("Seções superiores que atravessam o recorte foram conservadas com alcance limitado ao fragmento e contexto autoral da origem. A origem integral permanece congelada.");
}
} // namespace inde::experimental

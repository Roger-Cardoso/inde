#pragma once
#include "inde/project/narrative_sections.hpp"
#include <set>
#include <map>
namespace inde::application {
// Retired organization is provenance, not an active scope. A shared semantic
// use, entity binding or explicit relation still protects its selected text.
inline std::set<std::string> passive_narrative_anchors(const project::Document &d) {
  std::set<std::string> result;std::map<std::string,std::string> retired;
  for(const auto &a:d.semantics.annotations)if(a.type_key==project::narrative_section_type && a.status=="archived") {
    result.insert(a.anchor_id);retired.emplace(a.id,a.anchor_id);
  }
  for(const auto &a:d.semantics.annotations)if(a.type_key!=project::narrative_section_type || a.status!="archived")result.erase(a.anchor_id);
  for(const auto &r:d.entity_references)if(r.anchor_id)result.erase(*r.anchor_id);
  for(const auto &r:d.semantics.relations) {
    if(const auto it=retired.find(r.source_annotation_id);it!=retired.end())result.erase(it->second);
    if(const auto it=retired.find(r.target_annotation_id);it!=retired.end())result.erase(it->second);
  }
  return result;
}
} // namespace inde::application

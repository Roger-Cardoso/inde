#pragma once
#include "inde/application/narrative_anchor_policy.hpp"
#include "inde/application/writing_service.hpp"
#include <algorithm>
#include <glib.h>
#include <map>
#include <stdexcept>
#include <string_view>
namespace inde::application {
// This is consulted only for an actual permutation of unchanged paragraphs.
// Ordinary writing through a live cross-document reference remains possible.
inline void guard_retired_narrative_references(WritingService &writing,
    const project::Document &before,const project::Document &after) {
  const auto passive=passive_narrative_anchors(before);
  if(passive.empty() || !before.paragraphs.enabled || !after.paragraphs.enabled ||
     before.paragraphs.rows.size()!=after.paragraphs.rows.size())return;
  const auto slice=[](const std::string &text,std::size_t a,std::size_t b) {
    const auto *p=g_utf8_offset_to_pointer(text.c_str(),static_cast<glong>(a));
    const auto *q=g_utf8_offset_to_pointer(text.c_str(),static_cast<glong>(b));return std::string_view(p,static_cast<std::size_t>(q-p));
  };
  std::map<std::string,std::string_view> old;bool reordered=false;
  for(const auto &p:before.paragraphs.rows)old.emplace(p.id,slice(before.content,p.start,p.end));
  for(std::size_t i=0;i<after.paragraphs.rows.size();++i) {
    const auto &p=after.paragraphs.rows[i];const auto it=old.find(p.id);
    if(it==old.end() || it->second!=slice(after.content,p.start,p.end))return;
    reordered=reordered || p.id!=before.paragraphs.rows[i].id;
  }
  if(!reordered)return;
  for(const auto &a:before.anchors)if(passive.contains(a.id)) {
    const auto b=std::find_if(after.anchors.begin(),after.anchors.end(),[&](const auto &v){return v.id==a.id;});
    if(b==after.anchors.end() || slice(before.content,a.start_offset,a.end_offset)==slice(after.content,b->start_offset,b->end_offset))continue;
    if(writing.text_references({before.id,true,a.id,1,0}).total)
      throw std::runtime_error("A referência “"+a.label+"” é usada por outro Documento. O movimento alteraria seu trecho; nenhum bloco foi movido.");
  }
}
} // namespace inde::application

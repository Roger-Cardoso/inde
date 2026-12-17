#include "inde/application/narrative_sections.hpp"
#include "inde/application/narrative_section_input.hpp"
#include "inde/application/narrative_structure.hpp"
#include "inde/application/document_reading_order.hpp"
#include "inde/application/semantic_anchor_engine.hpp"
#include "inde/project/manifest.hpp"
#include "inde/project/document_alternatives.hpp"
#include <algorithm>
#include <set>
#include <stdexcept>
#include <glib.h>

namespace inde::application {
namespace {
using Section=project::NarrativeSection;
std::vector<const Section *> chain(const project::NarrativeIndex &index,std::size_t start,std::size_t end,bool closed=false) {
  std::vector<const Section *> result;
  for(const auto &s:index.sections())if(s.resolved && s.start<=start && end<=s.end &&
      (start<end || start<s.end || s.include_end || (closed && s.start<s.end)))result.push_back(&s);
  const auto depth=[&](auto *s){std::size_t n{};while(!s->parent.empty()){++n;const auto p=std::find_if(index.sections().begin(),index.sections().end(),[&](const auto &x){return x.id==s->parent;});if(p==index.sections().end())break;s=&*p;}return n;};
  std::sort(result.begin(),result.end(),[&](auto *a,auto *b){return depth(a)<depth(b);});
  for(std::size_t i=1;i<result.size();++i)if(result[i]->parent!=result[i-1]->id)
    throw std::runtime_error("Há limites contextuais ambíguos neste bloco.");
  return result;
}
}
static DocumentEditState write_section_input(const DocumentEditState &before,const std::string &id,const std::string &text,bool reserve) {
  if(text.empty())return before;
  project::validate(before.document);
  const project::NarrativeIndex index(before.document.anchors,before.document.semantics);
  const auto target=std::find_if(index.sections().begin(),index.sections().end(),[&](const auto &s){return s.id==id;});
  if(target==index.sections().end() || !target->resolved)throw std::runtime_error("A seção de destino precisa de limites válidos.");
  const auto owns=[&](std::size_t p){const auto c=index.at(p);return !c.ambiguous && !c.path.empty() && c.path.back()==id;};
  const auto &rows=before.document.paragraphs.rows;
  if(!reserve && owns(before.selection.cursor) && std::any_of(rows.begin(),rows.end(),[&](const auto &r){return r.start<=before.selection.cursor && before.selection.cursor<=r.end && (target->start<target->end || r.start==r.end);})) {
    const auto p=before.selection.cursor;
    auto after=replace_selection(before,p,p,text);after.selection={p+project::utf8_character_count(text),p+project::utf8_character_count(text)};return after;
  }
  for(const auto &r:rows)if(!reserve && owns(r.start) && (target->start<target->end || r.start==r.end)) {
    const auto p=owns(before.selection.cursor) && r.start<=before.selection.cursor && before.selection.cursor<=r.end?before.selection.cursor:r.start;
    auto after=replace_selection(before,p,p,text);after.selection={p+project::utf8_character_count(text),p+project::utf8_character_count(text)};return after;
  }
  auto prepared=before;const auto pos=target->start;
  const bool has_children=std::any_of(index.sections().begin(),index.sections().end(),[&](const auto &s){return s.parent==id;});
  std::set<std::string> ancestors{id};auto parent=target->parent;
  std::vector<const Section *> empty_ancestors;
  while(!parent.empty()) {
    ancestors.insert(parent);const auto p=std::find_if(index.sections().begin(),index.sections().end(),[&](const auto &s){return s.id==parent;});
    if(p==index.sections().end())throw std::runtime_error("Seção superior ausente.");
    if(p->start==p->end) {
      const bool owns_blank=std::any_of(rows.begin(),rows.end(),[&](const auto &r){
        if(r.start!=r.end)return false;
        const auto c=index.at(r.start);return !c.ambiguous && !c.path.empty() && c.path.back()==p->id;
      });
      if(!owns_blank)empty_ancestors.push_back(&*p);
    }
    parent=p->parent;
  }
  std::map<std::string,project::AnchorGravity> shifted_empty;
  for(const auto &s:index.sections())for(auto &e:prepared.document.semantics.anchors)if(e.anchor_id==s.anchor_id) {
    if(ancestors.contains(s.id)) {
      if(s.start==pos)e.start_gravity=project::AnchorGravity::Left;
      if(s.end==pos)e.end_gravity=s.id==id && s.start==s.end && !has_children?project::AnchorGravity::Left:project::AnchorGravity::Right;
    }else if(s.start==pos) {
      e.start_gravity=project::AnchorGravity::Right;
      if(s.start==s.end){shifted_empty.emplace(e.anchor_id,e.end_gravity);e.end_gravity=project::AnchorGravity::Right;}
    }else if(s.end==pos)e.end_gravity=project::AnchorGravity::Left;
  }
  const auto *byte=g_utf8_offset_to_pointer(before.document.content.c_str(),static_cast<glong>(pos));
  const bool prefix=pos>0 && *g_utf8_find_prev_char(before.document.content.c_str(),byte)!='\n';
  const auto total=project::utf8_character_count(before.document.content);
  bool occupied=false;
  for(const auto &s:index.sections())if(!ancestors.contains(s.id) && s.include_end && s.start==pos && s.end==pos)occupied=true;
  const bool suffix=prefix?pos<total && *byte!='\n':pos<total || occupied || reserve;
  const std::string separator=(prefix?"\n":"")+std::string(suffix?"\n":"");
  const auto caret=pos+(prefix?1:0);
  std::set<std::string> semantic_ids;std::map<std::string,std::pair<project::AnchorGravity,project::AnchorGravity>> restore_gravity;
  for(auto &e:prepared.document.semantics.anchors) {
    semantic_ids.insert(e.anchor_id);
    if(std::any_of(index.sections().begin(),index.sections().end(),[&](const auto &s){return s.anchor_id==e.anchor_id;}))continue;
    const auto a=std::find_if(prepared.document.anchors.begin(),prepared.document.anchors.end(),[&](const auto &v){return v.id==e.anchor_id;});
    if(a==prepared.document.anchors.end())continue;
    restore_gravity.emplace(e.anchor_id,std::pair{e.start_gravity,e.end_gravity});
    if(a->start_offset==pos)e.start_gravity=project::AnchorGravity::Right;
    if(a->end_offset==pos)e.end_gravity=a->start_offset==a->end_offset?project::AnchorGravity::Right:project::AnchorGravity::Left;
  }
  auto after=separator.empty()?prepared:replace_selection(prepared,pos,pos,separator,std::string(project::outside_resma_owner));
  if(!separator.empty()) {
    const auto right=[&](std::size_t p){return p>=pos?p+separator.size():p;};
    const auto left=[&](std::size_t p){return p>pos?p+separator.size():p;};
    for(auto &a:after.document.anchors)if(!semantic_ids.contains(a.id)) {
      const auto old=std::find_if(before.document.anchors.begin(),before.document.anchors.end(),[&](const auto &v){return v.id==a.id;});
      a.start_offset=right(old->start_offset);a.end_offset=old->start_offset==old->end_offset?right(old->end_offset):left(old->end_offset);
    }
    after.document.formatting=before.document.formatting;
    for(auto &f:after.document.formatting){f.start_offset=right(f.start_offset);f.end_offset=left(f.end_offset);}
  }
  // Splitting at the beginning must keep the existing child paragraph's ID
  // on its original prose, rather than transfer that ID to the new blank.
  if(!separator.empty())if(const auto old=std::find_if(rows.begin(),rows.end(),[&](const auto &r){return r.start==pos;});old!=rows.end()) {
    auto &next=after.document.paragraphs.rows;
    const auto original=std::find_if(next.begin(),next.end(),[&](const auto &r){return r.start==pos+separator.size();});
    const auto inserted=std::find_if(next.begin(),next.end(),[&](const auto &r){return r.id==old->id;});
    if(original!=next.end() && inserted!=next.end() && original!=inserted)std::swap(original->id,inserted->id);
  }
  SemanticAnchorEngine::reanchor(after.document,id,caret,target->start==target->end && !has_children?caret:std::max(caret,target->end+separator.size()));
  for(auto &e:after.document.semantics.anchors) {
    if(e.anchor_id==target->anchor_id){e.start_gravity=project::AnchorGravity::Left;e.end_gravity=project::AnchorGravity::Right;}
    if(const auto p=shifted_empty.find(e.anchor_id);p!=shifted_empty.end())e.end_gravity=p->second;
    if(const auto p=restore_gravity.find(e.anchor_id);p!=restore_gravity.end()){e.start_gravity=p->second.first;e.end_gravity=p->second.second;}
  }
  for(const auto *s:empty_ancestors) {
    std::size_t lo=caret,hi=caret;
    for(const auto &a:after.document.semantics.annotations)if(a.type_key==project::narrative_section_type && a.status!="archived") {
      const auto p=a.fields.find("parent");if(p==a.fields.end() || p->second.values.empty() || p->second.values.front()!=s->id)continue;
      const auto anchor=std::find_if(after.document.anchors.begin(),after.document.anchors.end(),[&](const auto &v){return v.id==a.anchor_id;});
      lo=std::min(lo,anchor->start_offset);hi=std::max(hi,anchor->end_offset);
    }
    SemanticAnchorEngine::reanchor(after.document,s->id,lo,hi);
  }
  after.selection={caret,caret};
  if(text!="\n"){after=replace_selection(after,caret,caret,text);const auto p=caret+project::utf8_character_count(text);after.selection={p,p};}
  project::validate(after.document);return after;
}
DocumentEditState write_narrative_section(const DocumentEditState &before,const std::string &id,const std::string &text) {
  return write_section_input(before,id,text,false);
}
DocumentEditState reserve_narrative_paragraph(const DocumentEditState &before,const std::string &id) {
  return write_section_input(before,id,"\n",true);
}
DocumentEditState insert_narrative_paragraph(const DocumentEditState &before) {
  auto prepared=before;const auto a=std::min(before.selection.cursor,before.selection.bound),b=std::max(before.selection.cursor,before.selection.bound);
  const project::NarrativeIndex index(before.document.anchors,before.document.semantics);
  const auto &rows=before.document.paragraphs.rows;
  const auto row=std::find_if(rows.begin(),rows.end(),[&](const auto &p){return p.start<=a && a<=p.end;});
  auto context=index.at(a);
  if(context.ambiguous)throw std::runtime_error("Revise os limites antes de criar o parágrafo.");
  if(context.path.empty() && row!=rows.end())for(const auto *s:chain(index,row->start,row->end))context.path.push_back(s->id);
  if(context.path.empty())prepared.document=ensure_narrative_section(prepared.document,a);
  else for(const auto &id:context.path) {
    const auto s=std::find_if(index.sections().begin(),index.sections().end(),[&](const auto &v){return v.id==id;});
    for(auto &e:prepared.document.semantics.anchors)if(e.anchor_id==s->anchor_id && s->end==a)e.end_gravity=project::AnchorGravity::Right;
  }
  auto after=replace_selection(prepared,a,b,"\n");after.selection={a+1,a+1};return after;
}
std::optional<DocumentEditState> absorb_narrative_block(const DocumentEditState &before) {
  if(before.selection.cursor!=before.selection.bound)return std::nullopt;
  const auto blocks=reading_blocks(before.document);const auto current=std::find_if(blocks.begin(),blocks.end(),[&](const auto &v){return v.start==before.selection.cursor;});
  if(current==blocks.end() || current==blocks.begin())return std::nullopt;
  const project::NarrativeIndex index(before.document.anchors,before.document.semantics);
  for(const auto &s:index.sections()) {
    if(!s.resolved)throw std::runtime_error("Revise os limites pendentes antes de incorporar o bloco.");
    if(s.start==current->start)return std::nullopt;
  }
  const auto previous=std::prev(current);
  const auto prior=chain(index,previous->end,previous->end,true);
  const auto own=chain(index,current->start,current->end);
  const Section *target=nullptr;
  if(own.empty()) {if(!prior.empty() && previous->end<=prior.front()->end && prior.front()->end<=current->start)target=prior.front();}
  else {
    const auto p=std::find(prior.begin(),prior.end(),own.back());
    if(p!=prior.end() && std::next(p)!=prior.end() && previous->end<=(*std::next(p))->end && (*std::next(p))->end<=current->start)target=*std::next(p);
  }
  if(!target)return std::nullopt;
  auto after=before;auto id=target->id;
  while(!id.empty()) {
    const auto s=std::find_if(index.sections().begin(),index.sections().end(),[&](const auto &v){return v.id==id;});
    if(s==index.sections().end())throw std::runtime_error("Seção superior ausente.");
    if(s->end<current->end)SemanticAnchorEngine::reanchor(after.document,id,s->start,current->end);
    for(auto &e:after.document.semantics.anchors)if(e.anchor_id==s->anchor_id)e.end_gravity=project::AnchorGravity::Right;
    for(auto &a:after.document.semantics.annotations)if(a.id==id)a.updated_at=project::utc_now();
    id=s->parent;
  }
  project::validate(after.document);return after;
}
DocumentEditState move_narrative_block(const DocumentEditState &before,int direction) {
  if(direction!=-1 && direction!=1)throw std::runtime_error("Direção de movimento inválida.");
  project::validate(before.document);
  if(auto empty=enter_adjacent_empty_narrative_section(before,direction))return *empty;
  const auto blocks=reading_blocks(before.document);const auto cursor=before.selection.cursor;
  const auto source=std::find_if(blocks.begin(),blocks.end(),[&](const auto &v){return v.start<=cursor && cursor<=v.end;});
  if(source==blocks.end())throw std::runtime_error("Posicione o cursor em um bloco do manuscrito.");
  if(before.selection.bound<source->start || before.selection.bound>source->end)
    throw std::runtime_error("Selecione somente o bloco atual para reordenar pelo teclado.");
  const project::NarrativeIndex index(before.document.anchors,before.document.semantics);
  const auto source_chain=chain(index,source->start,source->end);
  const bool first=direction<0 && source==blocks.begin();
  if(first && source_chain.size()<2)return before;
  const bool terminal_exit=direction>0 && std::next(source)==blocks.end();
  auto target=terminal_exit || first?source:direction<0?std::prev(source):std::next(source);
  auto destination_chain=terminal_exit?chain(index,source->end,source->end,true):chain(index,target->start,target->end);
  std::size_t common{};
  while(common<source_chain.size() && common<destination_chain.size() && source_chain[common]==destination_chain[common])++common;
  const auto &old=before.document.paragraphs.rows;
  bool parent_without_row=false;
  if(direction<0 && source_chain.size()>=2) {
    const auto *parent=source_chain[source_chain.size()-2];
    parent_without_row=std::none_of(old.begin(),old.end(),[&](const auto &r){const auto c=chain(index,r.start,r.end);return !c.empty() && c.back()==parent;});
  }
  // A parent with no direct prose is still a destination. Do not jump from
  // its child to the ancestor owning the previous physical paragraph.
  const bool container_exit=direction<0 && source_chain.size()>=2 && (first || source_chain.size()>common+1 || (common<source_chain.size() && parent_without_row));
  if(container_exit){target=source;destination_chain=source_chain;}
  std::string exited_scope;
  // There need not be a following paragraph to leave the final scope. Treat
  // its closing boundary as a destination at the same reading position.
  // Repeating the command climbs one scope at a time, including the root.
  if(terminal_exit || container_exit) {
    if(destination_chain.empty())return before;
    exited_scope=destination_chain.back()->id;
    destination_chain.pop_back();
  }
  const std::string destination_owner=destination_chain.empty()?"":destination_chain.back()->id;
  std::vector<std::size_t> order;order.reserve(old.size());
  for(auto it=blocks.begin();it!=blocks.end();++it) {
    const auto &block=it==source?*target:it==target?*source:*it;
    for(auto i=block.first;i<=block.last;++i)order.push_back(i);
  }
  std::vector<std::size_t> starts(old.size()),ends(old.size()),positions(old.size());std::size_t offset{};
  for(std::size_t i=0;i<order.size();++i){const auto n=order[i];positions[n]=i;starts[n]=offset;ends[n]=offset+old[n].end-old[n].start;offset=ends[n]+1;}
  std::map<std::string,std::pair<std::size_t,std::size_t>> ranges;
  std::map<std::string,std::string> parents;
  std::set<std::string> carried,empty;
  for(const auto &s:index.sections()) {
    if(!s.resolved)throw std::runtime_error("Revise os limites narrativos antes de mover o bloco.");
    const bool contains=s.start<=source->start && source->end<=s.end;
    const bool inside=source->start<=s.start && s.end<=source->end;
    const bool overlap=s.start<source->end && source->start<s.end;
    if(overlap && !contains && !inside && s.passage)throw std::runtime_error("O bloco atravessa uma passagem contextual parcial; mova a passagem inteira.");
    if(inside && !contains && s.start<s.end && s.id!=exited_scope)carried.insert(s.id);
  }
  for(const auto &s:index.sections()) {
    if(carried.contains(s.id)) {
      ranges[s.anchor_id]={starts[source->first]+s.start-source->start,starts[source->first]+s.end-source->start};
      if(!carried.contains(s.parent))parents[s.id]=destination_owner;
      continue;
    }
    const bool remove=(s.start<=source->start && source->end<=s.end && (source->start<source->end || std::find(source_chain.begin(),source_chain.end(),&s)!=source_chain.end())) ||
      (!s.passage && s.start<source->end && source->start<s.end);
    const bool add=std::find(destination_chain.begin(),destination_chain.end(),&s)!=destination_chain.end();
    if(!remove && !add)continue;
    std::vector<std::size_t> members;
    for(std::size_t n=0;n<old.size();++n) {
      bool owns=(s.start<old[n].end && old[n].start<s.end) ||
        (s.start<=old[n].start && old[n].end<=s.end && (s.start<s.end || s.include_end));
      if(source->first<=n && n<=source->last)owns=add;
      if(owns)members.push_back(n);
    }
    if(members.empty()) {
      const auto point=direction<0?ends[target->last]+(positions[target->last]+1<old.size()?1:0):starts[target->first];
      ranges[s.anchor_id]={point,point};empty.insert(s.id);
    }else {
      std::sort(members.begin(),members.end(),[&](auto a,auto b){return positions[a]<positions[b];});
      for(std::size_t i=1;i<members.size();++i)if(positions[members[i]]!=positions[members[i-1]]+1)
        throw std::runtime_error("O movimento fragmentaria uma seção; nenhum bloco foi alterado.");
      const auto left=members.front(),right=members.back();
      auto begin=starts[left],end=ends[right];
      if(!(source->first<=left && left<=source->last) && old[left].start<s.start)
        begin+=std::min(s.start-old[left].start,old[left].end-old[left].start);
      if(!(source->first<=right && right<=source->last) && s.end<old[right].end)
        end=starts[right]+s.end-old[right].start;
      ranges[s.anchor_id]={begin,end};
    }
  }
  // Retain empty containers without extending them over unrelated prose.
  for(std::size_t pass=0;pass<64;++pass) {
    bool changed=false;
    for(const auto &s:index.sections())if(empty.contains(s.id) && !s.parent.empty()) {
    const auto parent=std::find_if(index.sections().begin(),index.sections().end(),[&](const auto &v){return v.id==s.parent;});
    if(parent==index.sections().end())continue;
    const auto p=ranges.find(parent->anchor_id);
    // Unchanged parents still move by paragraph identity in the shared engine.
    const auto at=std::find_if(old.begin(),old.end(),[&](const auto &v){return v.start<=parent->start && parent->start<=v.end;});
    const auto last=std::find_if(old.begin(),old.end(),[&](const auto &v){return v.start<=parent->end && parent->end<=v.end;});
    if(p==ranges.end() && (at==old.end() || last==old.end()))throw std::runtime_error("Limite superior não acompanha o bloco.");
    const auto bounds=p==ranges.end()?std::pair{starts[static_cast<std::size_t>(at-old.begin())]+parent->start-at->start,starts[static_cast<std::size_t>(last-old.begin())]+parent->end-last->start}:p->second;
      auto &r=ranges.at(s.anchor_id);const auto point=std::clamp(r.first,bounds.first,bounds.second);
      changed=changed || r.first!=point;r.first=r.second=point;
    }
    if(!changed)break;
  }
  const auto next=std::next(target);
  const std::string destination=container_exit?next==blocks.end()?"":next->id:direction<0?target->id:next==blocks.end()?"":next->id;
  auto after=move_reading_block(before,source->id,destination,ranges,parents);
  if(source->start==source->end)for(const auto *s:destination_chain) {
    const auto a=std::find_if(after.document.anchors.begin(),after.document.anchors.end(),[&](const auto &v){return v.id==s->anchor_id;});
    if(a->start_offset==a->end_offset)for(auto &e:after.document.semantics.anchors)if(e.anchor_id==s->anchor_id)e.end_gravity=project::AnchorGravity::Right;
  }
  std::vector<const Section *> refill;
  for(const auto &s:index.sections())if(!s.passage && empty.contains(s.id) &&
      (s.start<s.end || std::find(source_chain.begin(),source_chain.end(),&s)!=source_chain.end()))refill.push_back(&s);
  if(!source_chain.empty())if(const auto *owner=source_chain.back();!owner->passage &&
      std::find(destination_chain.begin(),destination_chain.end(),owner)==destination_chain.end()) {
    const bool remaining=std::any_of(blocks.begin(),blocks.end(),[&](const auto &b){if(&b==&*source)return false;const auto c=chain(index,b.start,b.end);return !c.empty() && c.back()==owner;});
    if(!remaining && std::find(refill.begin(),refill.end(),owner)==refill.end())refill.push_back(owner);
  }
  const auto depth=[&](const Section *s){std::size_t n{};while(!s->parent.empty()){++n;const auto p=std::find_if(index.sections().begin(),index.sections().end(),[&](const auto &v){return v.id==s->parent;});if(p==index.sections().end())break;s=&*p;}return n;};
  std::stable_sort(refill.begin(),refill.end(),[&](auto *a,auto *b){return depth(a)>depth(b);});
  for(const auto *s:refill)after=reserve_narrative_paragraph(after,s->id);
  const auto point=[&](std::size_t p){
    const auto prior=std::find_if(old.begin(),old.end(),[&](const auto &r){return r.start<=p && p<=r.end;});
    const auto now=std::find_if(after.document.paragraphs.rows.begin(),after.document.paragraphs.rows.end(),[&](const auto &r){return r.id==prior->id;});
    if(now==after.document.paragraphs.rows.end())throw std::runtime_error("O bloco movido perdeu sua identidade.");
    return now->start+p-prior->start;
  };
  after.selection={point(cursor),point(before.selection.bound)};
  project::validate(after.document);return after;
}
} // namespace inde::application

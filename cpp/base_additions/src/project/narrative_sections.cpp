#include "inde/project/narrative_sections.hpp"
#include "inde/application/narrative_sections.hpp"
#include "inde/application/semantic_anchor_engine.hpp"
#include "inde/application/text_semantic_service.hpp"
#include "inde/project/manifest.hpp"
#include <algorithm>
#include <set>
#include <tuple>
#include <stdexcept>
#include <glib.h>
namespace inde::project {
namespace {
void need(bool b, const char *message) { if (!b) throw std::runtime_error(message); }
std::string field(const TextAnnotation &a, const std::string &key) {
  const auto i = a.fields.find(key);
  if (i == a.fields.end() || i->second.values.empty()) return {};
  need(i->second.values.size() == 1, "Campo de seção precisa de um único valor.");
  return i->second.values.front();
}
bool ancestor(const std::vector<NarrativeSection> &all,
              const std::map<std::string, std::size_t> &ids,
              const std::string &parent, std::string child) {
  for (std::size_t n = 0; !child.empty() && n <= 64; ++n) {
    if (parent == child) return true;
    const auto i = ids.find(child);
    if (i == ids.end()) return false;
    child = all.at(i->second).parent;
  }
  return false;
}
} // namespace
NarrativeIndex::NarrativeIndex(const std::vector<DocumentAnchor> &anchors,
                               const DocumentSemantics &semantics) {
  std::map<std::string,const DocumentAnchor *> anchor_lookup;
  std::map<std::string,const SemanticAnchorEvidence *> evidence_lookup;
  for(const auto &a:anchors)anchor_lookup.emplace(a.id,&a);
  for(const auto &e:semantics.anchors)evidence_lookup.emplace(e.anchor_id,&e);
  std::set<std::string> owned_objects;
  for (const auto &a : semantics.annotations) {
    if (a.type_key != narrative_section_type || a.status == "archived") continue;
    need(a.type_version == 1 && a.scope == AnnotationScope::Interval,
         "Versão ou alcance de Seções Narrativas incompatível; dados preservados.");
    const auto ka=anchor_lookup.find(a.anchor_id);const auto ea=evidence_lookup.find(a.anchor_id);
    need(ka!=anchor_lookup.end() && ea!=evidence_lookup.end(), "Seção sem âncora/evidência.");
    const auto *k=ka->second;const auto *e=ea->second;
    NarrativeSection s;
    s.id = a.id; s.anchor_id = a.anchor_id; s.name = field(a, "name"); s.parent = field(a, "parent");
    const auto kind = field(a, "kind");
    need(kind == "section" || kind == "passage", "Tipo de passagem inválido.");
    s.passage = kind == "passage"; s.start = k->start_offset; s.end = k->end_offset;
    s.resolved = e->state == AnchorResolution::Resolved;
    s.include_end = e->end_gravity == AnchorGravity::Right;
    need(!s.name.empty() && s.name.size() <= 256, "Dê um nome à seção (até 256 bytes).");
    const std::array<std::string,3> names{"pov", "time", "place"};
    for (std::size_t i = 0; i < names.size(); ++i) {
      const auto mode = field(a, names[i] + "-source");
      need(mode.empty() || mode == "free", "Fonte contextual ainda não suportada; nenhum texto livre convertido.");
      const auto local = field(a, names[i] + "-local");
      need(local.empty() || local == "true" || local == "false", "Escolha de herança inválida.");
      s.fields[i] = {local == "true", field(a, names[i])};
    }
    if(const auto members=a.fields.find("objects");members!=a.fields.end())s.objects=members->second.values;
    std::set<std::string> members;
    for(const auto &id:s.objects)need(!id.empty() && id.size()<=128 && members.insert(id).second && owned_objects.insert(id).second,"Objeto de seção inválido ou duplicado.");
    need(ids_.emplace(s.id, sections_.size()).second, "Identidade de seção duplicada.");
    sections_.push_back(std::move(s));
  }
  for (const auto &s : sections_) {
    std::set<std::string> seen{s.id};
    auto parent = s.parent;
    std::size_t depth{};
    while (!parent.empty()) {
      need(++depth <= 64 && seen.insert(parent).second, "Hierarquia de seções cíclica ou profunda demais.");
      const auto i = ids_.find(parent);
      need(i != ids_.end(), "Seção superior ausente.");
      const auto &p = sections_.at(i->second);
      if (s.resolved && p.resolved)
        need(p.start <= s.start && s.end <= p.end, "O movimento sairia da seção superior; redefina explicitamente o pertencimento.");
      parent = p.parent;
    }
  }
  std::map<std::string,std::vector<const NarrativeSection *>> siblings;
  for(const auto &s:sections_) if(s.resolved) siblings[s.parent].push_back(&s);
  for(auto &[parent, group]:siblings) {
    (void)parent;
    std::sort(group.begin(),group.end(),[](const auto *a,const auto *b){return std::tie(a->start,a->end)<std::tie(b->start,b->end);});
    for(std::size_t i=1;i<group.size();++i) {
      const auto &a=*group[i-1], &b=*group[i];
      need(a.end <= b.start && !(a.start==a.end && b.start==b.end && a.start==b.start && a.include_end && b.include_end),
           "Seções estruturais se cruzariam. Use uma passagem subordinada ou ajuste os limites.");
    }
  }
}
NarrativeContext NarrativeIndex::at(std::size_t position) const {
  NarrativeContext out;
  const NarrativeSection *leaf = nullptr;
  for (const auto &s : sections_) {
    if (!s.resolved || !((s.start <= position && position < s.end) ||
        (s.include_end && position == s.end))) continue;
    if (!leaf || ancestor(sections_,ids_,leaf->id,s.id)) leaf = &s;
    else if (!ancestor(sections_,ids_,s.id,leaf->id)) out.ambiguous = true;
  }
  if (!leaf || out.ambiguous) return out;
  for (auto s = leaf; s;) {
    if (!s->resolved) { out.ambiguous = true; return out; }
    out.path.push_back(s->id);
    for (std::size_t i = 0; i < 3; ++i)
      if (out.origins[i].empty() && s->fields[i].local) {
        out.values[i] = s->fields[i].text; out.origins[i] = s->id;
      }
    s = s->parent.empty() ? nullptr : &sections_.at(ids_.at(s->parent));
  }
  std::reverse(out.path.begin(), out.path.end());
  return out;
}
void validate_narrative_sections(const Document &d) { (void)NarrativeIndex(d.anchors,d.semantics); }
} // namespace inde::project
namespace inde::application {
namespace {
std::string parent_id(const project::TextAnnotation &a) {
  const auto field=a.fields.find("parent");return field==a.fields.end() || field->second.values.empty()?"":field->second.values.front();
}
project::TextAnnotation &find(project::Document &d, const std::string &id) {
  const auto i = std::find_if(d.semantics.annotations.begin(),d.semantics.annotations.end(),[&](const auto &a) { return a.id == id && a.type_key == project::narrative_section_type; });
  if (i == d.semantics.annotations.end()) throw std::runtime_error("Seção não encontrada.");
  return *i;
}
void fields(project::TextAnnotation &a, const std::string &name,
            const std::array<project::NarrativeField,3> &values) {
  using K = project::SemanticFieldKind;
  a.fields["name"] = {K::Text,{name}};
  const std::array<std::string,3> keys{"pov","time","place"};
  for (std::size_t i = 0; i < 3; ++i) {
    a.fields[keys[i]] = {K::Text,{values[i].text}};
    a.fields[keys[i]+"-local"] = {K::Boolean,{values[i].local ? "true" : "false"}};
    a.fields[keys[i]+"-source"] = {K::Enum,{"free"}};
  }
  a.updated_at = project::utc_now();
}
} // namespace
project::Document create_narrative_section(const project::Document &before,
    std::string name, std::string parent, std::size_t start, std::size_t end,
    const std::array<project::NarrativeField,3> &values, bool passage) {
  if(name.empty() || name.size()>256)throw std::runtime_error("Informe um nome para a seção. Nomes muito longos precisam ser abreviados.");
  auto d = before;
  project::DocumentAnchor anchor{project::new_uuid(),name,start,end};
  auto evidence = SemanticAnchorEngine::evidence(d,anchor,true);
  project::TextAnnotation a;
  a.id = project::new_uuid(); a.anchor_id = anchor.id;
  a.type_key = project::narrative_section_type; a.created_at = project::utc_now();
  a.fields["parent"] = {project::SemanticFieldKind::Text,{std::move(parent)}};
  a.fields["kind"] = {project::SemanticFieldKind::Enum,{passage ? "passage" : "section"}};
  fields(a,name,values);
  // At an adjacent boundary the new passage is the explicit insertion
  // destination. Ancestors keep growing; unrelated neighbours do not absorb it.
  std::set<std::string> ancestors;
  const project::NarrativeIndex previous(d.anchors,d.semantics);
  for(auto p = a.fields.at("parent").values.front(); !p.empty();) {
    if(!ancestors.insert(p).second) throw std::runtime_error("Hierarquia cíclica.");
    const auto i=std::find_if(previous.sections().begin(),previous.sections().end(),[&](const auto &s){return s.id==p;});
    if(i==previous.sections().end()) throw std::runtime_error("Seção superior ausente.");
    p=i->parent;
  }
  for(const auto &s:previous.sections())
    for(auto &e:d.semantics.anchors) if(e.anchor_id==s.anchor_id) {
      if(ancestors.contains(s.id)) {
        if(s.end==end) e.end_gravity=project::AnchorGravity::Right;
        if(s.start==start) e.start_gravity=project::AnchorGravity::Left;
      } else {
        if(s.start==s.end && s.start==start) {
          e.start_gravity=e.end_gravity=project::AnchorGravity::Left;
        }else {
          if(s.end==start) e.end_gravity=project::AnchorGravity::Left;
          if(s.start==end) e.start_gravity=project::AnchorGravity::Right;
        }
      }
    }
  d.anchors.push_back(std::move(anchor)); d.semantics.anchors.push_back(std::move(evidence)); d.semantics.annotations.push_back(std::move(a));
  project::validate(d); return d;
}
project::Document ensure_narrative_section(const project::Document &before,std::size_t position) {
  const project::NarrativeIndex index(before.anchors,before.semantics);
  const auto context=index.at(position);
  if(context.ambiguous)throw std::runtime_error("Revise os limites narrativos antes de escrever neste ponto.");
  if(!context.path.empty())return before;
  for(const auto &s:index.sections())if(!s.resolved && s.start<=position && position<=s.end)
    throw std::runtime_error("Restaure os limites da seção no cabeçalho antes de escrever neste ponto.");
  return create_narrative_section(before,"Seção sem título",{},position,position,{});
}
DocumentEditState start_narrative_section(const DocumentEditState &before,bool nested) {
  if(before.selection.cursor!=before.selection.bound)throw std::runtime_error("Posicione o cursor sem selecionar texto para iniciar uma seção.");
  const auto cursor=before.selection.cursor;
  const project::NarrativeIndex index(before.document.anchors,before.document.semantics);
  const auto context=index.at(cursor);
  if(context.ambiguous)throw std::runtime_error("Revise os limites antes de iniciar outra seção.");
  auto after=replace_selection(before,cursor,cursor,"\n");
  after.selection={cursor+1,cursor+1};
  if(context.path.empty() || nested) {
    after.document=create_narrative_section(after.document,"Seção sem título",context.path.empty()?"":context.path.back(),cursor+1,cursor+1,{});
  }else {
    const auto &old=*std::find_if(index.sections().begin(),index.sections().end(),[&](const auto &s){return s.id==context.path.back();});
    // New scopes inherit their parent by default. Only a field edit creates
    // a local declaration; splitting must not manufacture independent values.
    auto &d=after.document;
    SemanticAnchorEngine::reanchor(d,old.id,old.start,cursor);
    for(auto &e:d.semantics.anchors)if(e.anchor_id==old.anchor_id)e.end_gravity=project::AnchorGravity::Left;
    project::DocumentAnchor anchor{project::new_uuid(),"Seção sem título",cursor+1,old.end+1};
    auto evidence=SemanticAnchorEngine::evidence(d,anchor,true);
    project::TextAnnotation a;a.id=project::new_uuid();a.anchor_id=anchor.id;a.type_key=project::narrative_section_type;a.created_at=project::utc_now();
    a.fields["parent"]={project::SemanticFieldKind::Text,{old.parent}};a.fields["kind"]={project::SemanticFieldKind::Enum,{"section"}};fields(a,anchor.label,{});
    for(auto &child:d.semantics.annotations)if(child.type_key==project::narrative_section_type && child.status!="archived" && parent_id(child)==old.id) {
      const auto part=std::find_if(d.anchors.begin(),d.anchors.end(),[&](const auto &k){return k.id==child.anchor_id;});
      if(part!=d.anchors.end() && part->start_offset>=cursor+1)child.fields["parent"]={project::SemanticFieldKind::Text,{a.id}};
    }
    d.anchors.push_back(std::move(anchor));d.semantics.anchors.push_back(std::move(evidence));d.semantics.annotations.push_back(std::move(a));
  }
  project::validate(after.document);return after;
}
project::Document attach_narrative_objects(const project::Document &before,const std::string &id,const std::vector<std::string> &objects) {
  auto d=before;auto &section=find(d,id);
  if(section.status=="archived")throw std::runtime_error("Seção retirada não recebe novos elementos.");
  auto &members=section.fields["objects"];members.kind=project::SemanticFieldKind::Text;
  for(const auto &object:objects)if(std::find(members.values.begin(),members.values.end(),object)==members.values.end())members.values.push_back(object);
  project::validate(d);return d;
}
project::Document update_narrative_section(const project::Document &before,
    const std::string &id, std::string name, const std::array<project::NarrativeField,3> &values) {
  project::validate(before); // Never downgrade a future/unsupported source to free text.
  auto d = before; auto &a = find(d,id); fields(a,name,values);
  for (auto &k : d.anchors) if(k.id == a.anchor_id) k.label = name;
  project::validate(d); return d;
}
project::Document split_narrative_section(const project::Document &before,
    const std::string &id, std::size_t position, bool preserve_context, bool objects_to_second) {
  project::validate(before);
  const project::NarrativeIndex index(before.anchors,before.semantics);
  const auto old=std::find_if(index.sections().begin(),index.sections().end(),[&](const auto &s){return s.id==id;});
  if(old==index.sections().end() || !old->resolved || old->passage)
    throw std::runtime_error("Escolha uma seção estrutural com limites válidos.");
  if(position<=old->start || position>=old->end)
    throw std::runtime_error("Coloque o cursor no início de um parágrafo dentro da seção, depois do primeiro.");
  const auto *point=g_utf8_offset_to_pointer(before.content.c_str(),static_cast<glong>(position));
  if(point==before.content.c_str() || *(point-1)!='\n')
    throw std::runtime_error("A divisão deve começar no início de um parágrafo; o texto não será cortado.");
  // A split cannot silently cut a nested context or adopt uncertain children.
  for(const auto &s:index.sections())if(s.parent==id && (!s.resolved || (s.start<position && position<s.end)))
    throw std::runtime_error("A divisão atravessa uma subseção ou limites pendentes; escolha uma fronteira entre passagens.");
  auto d=before;
  SemanticAnchorEngine::reanchor(d,id,old->start,position-1);
  find(d,id).updated_at=project::utc_now();
  for(auto &e:d.semantics.anchors)if(e.anchor_id==old->anchor_id)e.end_gravity=project::AnchorGravity::Left;
  project::DocumentAnchor anchor{project::new_uuid(),"Continuação",position,old->end};
  auto evidence=SemanticAnchorEngine::evidence(d,anchor,true);
  evidence.end_gravity=old->include_end?project::AnchorGravity::Right:project::AnchorGravity::Left;
  project::TextAnnotation a;a.id=project::new_uuid();a.anchor_id=anchor.id;
  a.type_key=project::narrative_section_type;a.created_at=project::utc_now();
  a.fields["parent"]={project::SemanticFieldKind::Text,{old->parent}};
  a.fields["kind"]={project::SemanticFieldKind::Enum,{"section"}};
  fields(a,anchor.label,preserve_context?old->fields:std::array<project::NarrativeField,3>{});
  if(objects_to_second && !old->objects.empty()) {
    a.fields["objects"]={project::SemanticFieldKind::Text,old->objects};
    find(d,id).fields.erase("objects");
  }
  for(auto &child:d.semantics.annotations)if(child.type_key==project::narrative_section_type && child.status!="archived" && parent_id(child)==id) {
    const auto part=std::find_if(index.sections().begin(),index.sections().end(),[&](const auto &s){return s.id==child.id;});
    if(part!=index.sections().end()) {
      if(part->start>=position){child.fields["parent"]={project::SemanticFieldKind::Text,{a.id}};child.updated_at=project::utc_now();}
      // A child ending at the cut belongs to the first half, including a
      // trailing LF. The LF separator itself remains in the manuscript.
      else if(part->end>position-1)
        throw std::runtime_error("Uma subseção ocupa a fronteira de divisão; encerre-a antes de dividir.");
    }
  }
  d.anchors.push_back(std::move(anchor));d.semantics.anchors.push_back(std::move(evidence));d.semantics.annotations.push_back(std::move(a));
  project::validate(d);return d;
}
project::Document merge_narrative_sections(const project::Document &before,
    const std::string &first, const std::string &second, NarrativeMergePolicy policy) {
  project::validate(before);
  if(policy!=NarrativeMergePolicy::PreserveTransition && policy!=NarrativeMergePolicy::AdoptFirst)
    throw std::runtime_error("Escolha uma política de contexto válida.");
  const project::NarrativeIndex index(before.anchors,before.semantics);
  const auto get=[&](const std::string &id)->const project::NarrativeSection & {
    const auto it=std::find_if(index.sections().begin(),index.sections().end(),[&](const auto &s){return s.id==id;});
    if(it==index.sections().end() || !it->resolved || it->passage)throw std::runtime_error("Escolha duas seções estruturais com limites válidos.");
    return *it;
  };
  const auto &left=get(first), &right=get(second);
  if(first==second || left.parent!=right.parent || left.start>=left.end || right.start>=right.end || left.end>right.start)
    throw std::runtime_error("A união exige duas seções irmãs consecutivas e não vazias.");
  std::vector<const project::NarrativeSection *> siblings;
  for(const auto &s:index.sections())if(s.parent==left.parent) {
    if(!s.resolved)throw std::runtime_error("Revise os limites das seções irmãs antes de unir.");
    siblings.push_back(&s);
  }
  std::sort(siblings.begin(),siblings.end(),[](auto *a,auto *b){return std::tie(a->start,a->end,a->id)<std::tie(b->start,b->end,b->id);});
  const auto a=std::find(siblings.begin(),siblings.end(),&left);
  if(a==siblings.end() || std::next(a)==siblings.end() || *std::next(a)!=&right)
    throw std::runtime_error("Existe outra seção entre as escolhidas.");
  const auto *begin=g_utf8_offset_to_pointer(before.content.c_str(),static_cast<glong>(left.end));
  const auto *end=g_utf8_offset_to_pointer(before.content.c_str(),static_cast<glong>(right.start));
  if(std::string(begin,end)!="\n" && begin!=end)
    throw std::runtime_error("Há texto ou parágrafos fora das seções entre elas; situe esse conteúdo antes de unir.");
  auto d=before;
  SemanticAnchorEngine::reanchor(d,first,left.start,right.end);
  find(d,first).updated_at=project::utc_now();
  for(auto &e:d.semantics.anchors)if(e.anchor_id==left.anchor_id)e.end_gravity=right.include_end?project::AnchorGravity::Right:project::AnchorGravity::Left;
  auto &r=find(d,second);r.fields["parent"]={project::SemanticFieldKind::Text,{first}};r.updated_at=project::utc_now();
  if(policy==NarrativeMergePolicy::PreserveTransition) {
    auto kept=right.fields;
    // An inherited value may differ from the first section's local value.
    // Preserve the visible context explicitly, with the author's previewed
    // choice, rather than silently inheriting a different value after merging.
    std::array<std::string,3> old_values{},new_values{};
    const auto resolve=[&](const project::NarrativeSection &s) {
      std::array<std::string,3> out{};auto p=&s;std::array<bool,3> seen{};
      while(p) {
        for(std::size_t i=0;i<3;++i)if(!seen[i] && p->fields[i].local){seen[i]=true;out[i]=p->fields[i].text;}
        const auto it=std::find_if(index.sections().begin(),index.sections().end(),[&](const auto &v){return v.id==p->parent;});
        p=it==index.sections().end()?nullptr:&*it;
      }return out;
    };
    old_values=resolve(right);new_values=resolve(left);
    for(std::size_t i=0;i<3;++i)if(!kept[i].local && old_values[i]!=new_values[i])kept[i]={true,old_values[i]};
    fields(r,right.name,kept);r.fields["kind"]={project::SemanticFieldKind::Enum,{"passage"}};
    project::validate(d);return d;
  }
  // This policy promotes children and transfers occurrences to the survivor.
  // Explicit annotation relations continue to protect the retired identity.
  return remove_narrative_section(d,second,false);
}
project::Document remove_narrative_section(const project::Document &before,
    const std::string &id, bool preserve_context) {
  auto d = before; const auto a = find(d,id);
  const project::NarrativeIndex index(d.anchors,d.semantics);
  for (auto &child : d.semantics.annotations) {
    if(child.type_key != project::narrative_section_type) continue;
    const auto parent = child.fields.find("parent");
    if(parent == child.fields.end() || parent->second.values != std::vector<std::string>{id}) continue;
    if(preserve_context) {
      const auto s = std::find_if(index.sections().begin(),index.sections().end(),[&](const auto &v){return v.id==child.id;});
      auto p = std::find_if(index.sections().begin(),index.sections().end(),[&](const auto &v){return v.id==id;});
      const std::array<std::string,3> keys{"pov","time","place"};
      for (std::size_t i=0;i<3;++i) if(!s->fields[i].local && p->fields[i].local) {
        child.fields[keys[i]] = {project::SemanticFieldKind::Text,{p->fields[i].text}};
        child.fields[keys[i]+"-local"] = {project::SemanticFieldKind::Boolean,{"true"}};
      }
    }
    child.fields["parent"] = {project::SemanticFieldKind::Text,{parent_id(a)}}; child.updated_at=project::utc_now();
  }
  // Generic references may carry author meaning. Refuse rather than silently
  // removing them; the author can resolve them in their original tool.
  if(std::any_of(d.semantics.relations.begin(),d.semantics.relations.end(),[&](const auto &r){return r.source_annotation_id==id || r.target_annotation_id==id;}))
    throw std::runtime_error("A seção possui relações; resolva-as antes de retirar o agrupamento.");
  auto &retired=find(d,id);retired.status="archived";retired.updated_at=project::utc_now();
  const auto parent=parent_id(a);
  if(!parent.empty())if(const auto members=a.fields.find("objects");members!=a.fields.end()) {
    auto &to=find(d,parent).fields["objects"];to.kind=project::SemanticFieldKind::Text;
    to.values.insert(to.values.end(),members->second.values.begin(),members->second.values.end());
  }
  // Preserve a private tombstone: a retained anchor must never become a public
  // scene/header merely because its organizational section was removed.
  // Keep the named anchor for external text/entity references. Its evidence
  // remains valid and follows edits; no dangling reference is manufactured.
  project::validate(d); return d;
}
std::optional<DocumentEditState> remove_narrative_section_at_start(const DocumentEditState &before) {
  if(before.selection.cursor!=before.selection.bound)return std::nullopt;
  const project::NarrativeIndex index(before.document.anchors,before.document.semantics);
  const auto position=before.selection.cursor;const auto context=index.at(position);
  if(context.ambiguous)return std::nullopt;
  std::string id;
  if(!context.path.empty()) {
    const auto leaf=std::find_if(index.sections().begin(),index.sections().end(),[&](const auto &s){return s.id==context.path.back();});
    if(leaf!=index.sections().end() && leaf->start==position)id=leaf->id;
  }else for(auto it=index.sections().rbegin();it!=index.sections().rend();++it)if(it->resolved && it->start==position){id=it->id;break;}
  if(id.empty())return std::nullopt;
  auto after=before;after.document=remove_narrative_section(before.document,id,false);return after;
}
DocumentEditState leave_narrative_section(const DocumentEditState &before, const std::string &id) {
  const project::NarrativeIndex index(before.document.anchors,before.document.semantics);
  const auto s=std::find_if(index.sections().begin(),index.sections().end(),[&](const auto &v){return v.id==id;});
  if(s==index.sections().end() || !s->resolved) throw std::runtime_error("Escolha uma seção com limites válidos.");
  if(!s->include_end) {
    auto outside=before;const auto total=project::utf8_character_count(before.document.content);
    const auto *point=g_utf8_offset_to_pointer(before.document.content.c_str(),static_cast<glong>(s->end));
    const auto position=s->end+(s->end<total && *point=='\n'?1:0);
    outside.selection={position,position};return outside;
  }
  // Explicitly place a new paragraph outside this section. Existing following
  // content and sibling contexts are not adopted by the passage being left.
  auto prepared=before;
  for(const auto &part:index.sections()) {
    auto p=part.parent; bool within=part.id==id;
    while(!p.empty() && !within) {
      if(p==id) {within=true;break;}
      const auto parent=std::find_if(index.sections().begin(),index.sections().end(),[&](const auto &v){return v.id==p;});
      p=parent==index.sections().end()?std::string{}:parent->parent;
    }
    for(auto &e:prepared.document.semantics.anchors) if(e.anchor_id==part.anchor_id) {
      if(within && part.end==s->end) e.end_gravity=project::AnchorGravity::Left;
      if(!within && part.start==s->end) e.start_gravity=project::AnchorGravity::Right;
    }
  }
  auto after=replace_selection(prepared,s->end,s->end,"\n");
  after.selection={s->end+1,s->end+1}; project::validate(after.document); return after;
}
} // namespace inde::application

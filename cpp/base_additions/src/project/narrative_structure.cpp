#include "inde/application/narrative_structure.hpp"
#include "inde/application/document_reading_order.hpp"
#include "inde/project/narrative_sections.hpp"
#include "inde/project/manifest.hpp"
#include <algorithm>
#include <functional>
#include <map>
#include <set>
#include <stdexcept>

namespace inde::application {
namespace {
using Kind=NarrativeItemKind;
struct Node {
  Kind kind{};
  std::string id,parent;
  std::size_t start{},end{};
  std::vector<std::string> children;
};
struct Tree {
  project::NarrativeIndex index;
  std::vector<ReadingBlock> blocks;
  std::map<std::string,Node> nodes;
  std::vector<std::string> roots;
  explicit Tree(const project::Document &d):index(d.anchors,d.semantics),blocks(reading_blocks(d)) {
    project::validate(d);
    if(blocks.empty())throw std::runtime_error("A estrutura exige identidades de parágrafos.");
    for(const auto &s:index.sections())if(!s.passage) {
      if(!s.resolved)throw std::runtime_error("Revise os limites da seção antes de reorganizar.");
      if(s.start<s.end) {
        const bool begin=std::any_of(blocks.begin(),blocks.end(),[&](const auto &b){return b.start==s.start;});
        const bool end=std::any_of(blocks.begin(),blocks.end(),[&](const auto &b){return b.end==s.end || b.start==s.end;});
        if(!begin || !end)throw std::runtime_error("Mova apenas seções com limites de blocos completos.");
      }else if(!std::any_of(blocks.begin(),blocks.end(),[&](const auto &b){return b.start==s.start;}) && s.start!=project::utf8_character_count(d.content))
        throw std::runtime_error("A posição vazia está dentro de um bloco; revise seus limites.");
      if(!nodes.emplace(s.id,Node{Kind::Section,s.id,s.parent,s.start,s.end,{}}).second)
        throw std::runtime_error("Identidade estrutural duplicada.");
    }
    // A structural section under a partial passage is not a movable tree unit.
    for(const auto &[id,n]:nodes)if(!n.parent.empty() && !nodes.contains(n.parent))
      throw std::runtime_error("A seção pertence a uma passagem parcial.");
    for(const auto &b:blocks) {
      const project::NarrativeSection *owner=nullptr;
      for(const auto &s:index.sections())if(!s.passage && s.start<=b.start && b.end<=s.end &&
          (b.start<b.end || b.start<s.end || s.include_end)) {
        if(!owner || depth(s.id)>depth(owner->id))owner=&s;
      }
      if(!nodes.emplace(b.id,Node{Kind::Block,b.id,owner?owner->id:"",b.start,b.end,{}}).second)
        throw std::runtime_error("Identidade de bloco conflita com uma seção.");
    }
    // Original annotation order resolves coincident zero-length headings.
    for(const auto &s:index.sections())if(!s.passage)children(s.parent).push_back(s.id);
    for(const auto &b:blocks)children(nodes.at(b.id).parent).push_back(b.id);
    auto sort=[&](std::vector<std::string> &items){std::stable_sort(items.begin(),items.end(),[&](const auto &a,const auto &b){return nodes.at(a).start<nodes.at(b).start;});};
    sort(roots);for(auto &[id,n]:nodes){(void)id;sort(n.children);}
    // Reject a partial overlap instead of assigning its prose to a neighbour.
    for(const auto &s:index.sections())if(!s.passage && s.start<s.end)for(const auto &b:blocks)
      if(s.start<b.end && b.start<s.end && !(s.start<=b.start && b.end<=s.end))
        throw std::runtime_error("O limite da seção atravessa um bloco indivisível.");
  }
  std::vector<std::string> &children(const std::string &id){return id.empty()?roots:nodes.at(id).children;}
  const std::vector<std::string> &children(const std::string &id)const{return id.empty()?roots:nodes.at(id).children;}
  std::size_t depth(std::string id)const {
    std::size_t n{};for(;!id.empty();id=nodes.at(id).parent)if(++n>64)throw std::runtime_error("Hierarquia profunda demais.");return n;
  }
  bool contains(std::string ancestor,std::string id)const {
    for(;!id.empty();id=nodes.at(id).parent)if(id==ancestor)return true;
    return false;
  }
  bool has_rows(const std::string &id)const {
    const auto &n=nodes.at(id);if(n.kind==Kind::Block)return true;
    return std::any_of(n.children.begin(),n.children.end(),[&](const auto &c){return has_rows(c);});
  }
};
DocumentEditState relocate(const DocumentEditState &before,const std::string &id,
    const NarrativeDestination &to,Kind kind) {
  Tree tree(before.document);
  const auto found=tree.nodes.find(id);
  if(found==tree.nodes.end() || found->second.kind!=kind)throw std::runtime_error("Unidade estrutural não encontrada.");
  if(!to.parent.empty() && (!tree.nodes.contains(to.parent) || tree.nodes.at(to.parent).kind!=Kind::Section))
    throw std::runtime_error("Seção de destino não encontrada.");
  if(to.before==id && to.parent==found->second.parent)return before;
  if(to.parent==id || (!to.parent.empty() && tree.contains(id,to.parent)))throw std::runtime_error("Uma seção não pode entrar em sua própria descendência.");
  const auto &destination=tree.children(to.parent);
  if(!to.before.empty() && std::find(destination.begin(),destination.end(),to.before)==destination.end())
    throw std::runtime_error("A referência não pertence ao destino.");
  if(to.parent==found->second.parent) {
    const auto at=std::find(destination.begin(),destination.end(),id);
    const auto next=std::next(at);
    if((to.before.empty() && next==destination.end()) || (next!=destination.end() && *next==to.before))return before;
  }
  // Mixed-sheet placement has a second owner. Refuse until that owner can
  // participate in the same transaction; never move text away from its objects.
  for(const auto &s:tree.index.sections())if(!s.objects.empty()) {
    // Partial passages are not tree nodes, but their attached objects are
    // still descendants of a moved structural section.
    for(auto part=s.id;!part.empty();) {
      if(part==id)throw std::runtime_error("A seção contém objetos; a movimentação conjunta ainda não está habilitada.");
      const auto parent=std::find_if(tree.index.sections().begin(),tree.index.sections().end(),[&](const auto &v){return v.id==part;});
      part=parent->parent;
    }
  }
  auto &source=tree.children(found->second.parent);
  source.erase(std::find(source.begin(),source.end(),id));
  auto &target=tree.children(to.parent);
  target.insert(to.before.empty()?target.end():std::find(target.begin(),target.end(),to.before),id);
  found->second.parent=to.parent;
  for(const auto &[key,n]:tree.nodes)if(n.kind==Kind::Section && tree.depth(key)>64)throw std::runtime_error("Hierarquia profunda demais.");
  std::vector<std::string> sequence,sections;
  std::map<std::string,std::pair<std::size_t,std::size_t>> ranges;
  std::map<std::string,std::string> parents;
  const auto total=project::utf8_character_count(before.document.content);
  std::size_t cursor{};
  std::function<void(const std::string &)> flatten=[&](const auto &key){
    auto &n=tree.nodes.at(key);n.start=std::min(cursor,total);
    if(n.kind==Kind::Block) {
      const auto b=std::find_if(tree.blocks.begin(),tree.blocks.end(),[&](const auto &v){return v.id==key;});
      n.end=n.start+b->end-b->start;sequence.push_back(key);cursor=n.end+1;return;
    }
    sections.push_back(key);n.end=n.start;
    for(const auto &c:n.children){flatten(c);n.end=std::max(n.end,tree.nodes.at(c).end);}
    const auto s=std::find_if(tree.index.sections().begin(),tree.index.sections().end(),[&](const auto &v){return v.id==key;});
    ranges.emplace(s->anchor_id,std::pair{n.start,n.end});parents.emplace(key,n.parent);
  };
  for(const auto &key:tree.roots)flatten(key);
  auto after=permute_reading_blocks(before,sequence,ranges,parents);
  // The existing annotation sequence is persisted. It supplies stable order
  // between empty sibling positions without UUID sorting or a SQL migration.
  std::map<std::string,project::TextAnnotation> annotations;
  for(const auto &a:after.document.semantics.annotations)if(tree.nodes.contains(a.id))annotations.emplace(a.id,a);
  std::size_t next{};
  for(auto &a:after.document.semantics.annotations)if(annotations.contains(a.id))a=annotations.at(sections.at(next++));
  if(kind==Kind::Section)for(auto &a:after.document.semantics.annotations)if(a.id==id)a.updated_at=project::utc_now();
  for(const auto &s:tree.index.sections())if(tree.nodes.contains(s.id))for(auto &e:after.document.semantics.anchors)if(e.anchor_id==s.anchor_id) {
    e.start_gravity=project::AnchorGravity::Left;
    const auto end=tree.nodes.at(s.id).end;
    const bool following=std::any_of(tree.nodes.begin(),tree.nodes.end(),[&](const auto &v){return v.second.kind==Kind::Block && v.second.start==end && !tree.contains(s.id,v.first);});
    e.end_gravity=tree.has_rows(s.id) && !following?project::AnchorGravity::Right:project::AnchorGravity::Left;
  }
  project::validate(after.document);return after;
}
}
std::vector<NarrativePosition> narrative_structure(const project::Document &d) {
  Tree tree(d);std::vector<NarrativePosition> result;
  std::function<void(const std::vector<std::string> &)> visit=[&](const auto &items){
    for(std::size_t i=0;i<items.size();++i){const auto &n=tree.nodes.at(items[i]);result.push_back({n.kind,n.id,n.parent,tree.depth(n.id)-1,n.start,n.end,i,!tree.has_rows(n.id)});visit(n.children);}
  };visit(tree.roots);return result;
}
DocumentEditState move_narrative_section(const DocumentEditState &before,const std::string &id,const NarrativeDestination &to){return relocate(before,id,to,Kind::Section);}
DocumentEditState move_block_to_narrative_position(const DocumentEditState &before,const std::string &id,const NarrativeDestination &to){return relocate(before,id,to,Kind::Block);}
std::optional<DocumentEditState> enter_adjacent_empty_narrative_section(const DocumentEditState &before,int direction) {
  if(direction!=-1 && direction!=1)throw std::runtime_error("Direção inválida.");
  // The ordinary path keeps its existing cost. Build a structural tree only
  // when a closed, header-only destination can actually be present.
  const bool candidate=std::any_of(before.document.semantics.anchors.begin(),before.document.semantics.anchors.end(),[&](const auto &e){
    if(e.end_gravity!=project::AnchorGravity::Left)return false;
    const auto a=std::find_if(before.document.anchors.begin(),before.document.anchors.end(),[&](const auto &v){return v.id==e.anchor_id;});
    return a!=before.document.anchors.end() && a->start_offset==a->end_offset &&
      std::any_of(before.document.semantics.annotations.begin(),before.document.semantics.annotations.end(),[&](const auto &v){return v.anchor_id==e.anchor_id && v.type_key==project::narrative_section_type && v.status!="archived";});
  });
  if(!candidate)return std::nullopt;
  const auto blocks=reading_blocks(before.document);
  const auto b=std::find_if(blocks.begin(),blocks.end(),[&](const auto &v){return v.start<=before.selection.cursor && before.selection.cursor<=v.end;});
  if(b==blocks.end())return std::nullopt;
  if(before.selection.bound<b->start || before.selection.bound>b->end)return std::nullopt;
  // An unsupported partial structure continues through the established mover;
  // no incomplete tree draft is applied.
  std::optional<Tree> value;
  try{value.emplace(before.document);}catch(const std::runtime_error &){return std::nullopt;}
  const auto &tree=*value;const auto &siblings=tree.children(tree.nodes.at(b->id).parent);
  const auto at=std::find(siblings.begin(),siblings.end(),b->id);
  if((direction<0 && at==siblings.begin()) || (direction>0 && std::next(at)==siblings.end()))return std::nullopt;
  const auto &target=*(direction<0?std::prev(at):std::next(at));
  if(tree.nodes.at(target).kind!=Kind::Section || tree.has_rows(target))return std::nullopt;
  // Enter one level at a time. Empty children remain later destinations.
  const auto &children=tree.children(target);
  return move_block_to_narrative_position(before,b->id,{target,direction>0 && !children.empty()?children.front():""});
}
}

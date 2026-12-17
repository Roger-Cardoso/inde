#include "inde/application/narrative_structure.hpp"
#include "inde/application/narrative_sections.hpp"
#include "inde/application/document_reading_order.hpp"
#include "inde/application/project_service.hpp"
#include "inde/application/semantic_anchor_engine.hpp"
#include "inde/persistence/document_snapshot.hpp"
#include "inde/project/document_paragraphs.hpp"
#include "inde/project/document_state.hpp"
#include "inde/project/manifest.hpp"
#include <algorithm>
#include <filesystem>
#include <iostream>
#include <stdexcept>
using namespace inde;
using namespace inde::application;
namespace {
int checks{};
void need(bool condition,const char *message){if(!condition)throw std::runtime_error(message);++checks;}
template<class F>void refuses(F f,const char *message){bool refused=false;try{f();}catch(const std::runtime_error &){refused=true;}need(refused,message);}
std::string last(const project::Document &d){return d.semantics.annotations.back().id;}
const NarrativePosition &position(const std::vector<NarrativePosition> &all,const std::string &id){return *std::find_if(all.begin(),all.end(),[&](const auto &v){return v.id==id;});}
void closed(project::Document &d,const std::string &id){for(const auto &a:d.semantics.annotations)if(a.id==id)for(auto &e:d.semantics.anchors)if(e.anchor_id==a.anchor_id)e.end_gravity=project::AnchorGravity::Left;}
void identities(const project::Document &before,const project::Document &after) {
  need(before.paragraphs.rows.size()==after.paragraphs.rows.size(),"Section move fabricated or deleted a paragraph");
  for(const auto &p:before.paragraphs.rows) {
    const auto q=std::find_if(after.paragraphs.rows.begin(),after.paragraphs.rows.end(),[&](const auto &v){return v.id==p.id;});
    need(q!=after.paragraphs.rows.end() && q->content==p.content,"Section move copied payload or replaced identity");
  }
  for(const auto &a:before.semantics.annotations) {
    const auto b=std::find_if(after.semantics.annotations.begin(),after.semantics.annotations.end(),[&](const auto &v){return v.id==a.id;});
    need(b!=after.semantics.annotations.end() && b->anchor_id==a.anchor_id && b->created_at==a.created_at,"Section move replaced a section/anchor identity");
  }
}
}
int main(int argc,char **argv) {
 const auto root=argc==2?std::filesystem::path(argv[1]):std::filesystem::temp_directory_path()/("inde-structure-"+project::new_uuid());
 try {
  need(!std::filesystem::exists(root),"Test destination already exists");std::filesystem::create_directories(root);
  setenv("XDG_CONFIG_HOME",(root/"config").c_str(),1);
  ProjectService service;service.create(root/"source.inde","Estrutura interna — teste");
  auto d=service.writing().create_document("Árvore — núcleo");d.content="A.\nB.\nC.\nD.";d.paragraphs=project::identify_paragraphs(d.content);
  d=create_narrative_section(d,"Primeira",{},0,5,{});const auto first=last(d);
  d=create_narrative_section(d,"Filha",first,3,5,{});const auto child=last(d);
  d=create_narrative_section(d,"Segunda",{},6,8,{{{true,"Lia"},{false,{}},{false,{}}}});const auto second=last(d);
  d.formatting={{project::DocumentTextStyle::Italic,3,5,{}}};
  const auto named=project::new_uuid();d.anchors.push_back({named,"Referência a B",3,5});
  const auto top=project::new_uuid();d.resmas.push_back({project::new_uuid(),"Alternativa de B",top,3,5,{{top,"Ativa",{}},{project::new_uuid(),"Coberta",std::make_shared<project::DocumentLeafContent>(project::DocumentLeafContent{"Outra",{}})}}});
  const auto original=d;
  auto end=move_narrative_section({d,{4,3}},first,{});
  need(end.document.content=="C.\nD.\nA.\nB.","Whole section did not move to document end");identities(d,end.document);
  auto tree=narrative_structure(end.document);
  need(position(tree,first).start==6 && position(tree,child).start==9 && position(tree,child).parent==first,"Descendant lost bounds or parent");
  need(end.selection.cursor==10 && end.selection.bound==9,"Section move lost local selection");
  need(end.document.formatting.front().start_offset==9 && end.document.resmas.front().start==9 && end.document.resmas.front().leaves==d.resmas.front().leaves,"Styles or covered alternatives changed");
  auto reference=std::find_if(end.document.anchors.begin(),end.document.anchors.end(),[&](const auto &a){return a.id==named;});
  need(reference->start_offset==9 && reference->end_offset==11,"Named reference did not follow its paragraph");
  auto nested=move_narrative_section({d,{4,4}},first,{second,{}});
  need(nested.document.content=="C.\nA.\nB.\nD.","Whole section did not enter target parent");identities(d,nested.document);
  tree=narrative_structure(nested.document);
  need(position(tree,first).parent==second && position(tree,child).depth==2,"Reparenting flattened a descendant");
  const project::NarrativeIndex inherited(nested.document.anchors,nested.document.semantics);
  need(inherited.at(7).values[0]=="Lia" && inherited.at(7).origins[0]==second,"Reparenting did not inherit new parent's free context");
  auto promoted=move_narrative_section(nested,first,{{},second});
  need(promoted.document.content==d.content && position(narrative_structure(promoted.document),child).parent==first,"Promotion lost subtree order");
  need(project::same_document_state(move_narrative_section({d,{}},first,{{},first}).document,d),"Self destination should be a no-op");
  need(project::same_document_state(move_narrative_section({d,{}},first,{{},second}).document,d),"Adjacent destination should be a no-op");
  refuses([&]{(void)move_narrative_section({d,{}},first,{child,{}});},"Cycle accepted");
  refuses([&]{(void)move_narrative_section({d,{}},first,{first,{}});},"Self parent accepted");
  refuses([&]{(void)move_narrative_section({d,{}},first,{second,child});},"Reference from a different parent accepted");
  refuses([&]{(void)move_narrative_section({d,{}},"missing",{});},"Missing section accepted");
  refuses([&]{(void)move_narrative_section({d,{}},first,{"missing",{}});},"Missing parent accepted");
  auto owned=attach_narrative_objects(d,child,{"figure-identity"});
  refuses([&]{(void)move_narrative_section({owned,{}},first,{});},"Mixed-sheet section moved without its object owner");
  auto passage=create_narrative_section(d,"Passagem com objeto",child,4,5,{},true);const auto passage_id=last(passage);
  passage=attach_narrative_objects(passage,passage_id,{"image-in-partial-passage"});
  refuses([&]{(void)move_narrative_section({passage,{}},first,{});},"Object in a partial descendant escaped joint-owner protection");
  auto partial=d;partial=create_narrative_section(partial,"Parcial",child,4,5,{});
  refuses([&]{(void)move_narrative_section({partial,{}},first,{});},"Partial block boundary accepted");
  auto cross=d;cross.anchors.push_back({project::new_uuid(),"B e C",3,8});
  refuses([&]{(void)move_narrative_section({cross,{}},first,{});},"Fragmented named reference accepted");
  need(project::same_document_state(d,original),"Refused command modified its input");
  const auto reading=reading_blocks(d);
  std::vector<std::string> sequence;for(const auto &b:reading)sequence.push_back(b.id);
  auto incomplete=sequence;incomplete.pop_back();
  refuses([&]{(void)permute_reading_blocks({d,{}},incomplete);},"Incomplete block permutation accepted");
  auto duplicate=sequence;duplicate.back()=duplicate.front();
  refuses([&]{(void)permute_reading_blocks({d,{}},duplicate);},"Duplicated block identity accepted");
  auto missing=sequence;missing.back()="missing";
  refuses([&]{(void)permute_reading_blocks({d,{}},missing);},"Unknown block identity accepted");
  // An indivisible multiline alternative follows a section as a single block.
  auto multi=service.writing().create_document("Alternativa multilinha — núcleo");multi.content="Um.\nDois.\nTrês.";multi.paragraphs=project::identify_paragraphs(multi.content);
  multi=create_narrative_section(multi,"Inteira",{},0,9,{});const auto whole=last(multi);
  const auto multi_top=project::new_uuid();multi.resmas.push_back({project::new_uuid(),"Duas linhas",multi_top,0,9,{{multi_top,"Ativa",{}},{project::new_uuid(),"Coberta",std::make_shared<project::DocumentLeafContent>(project::DocumentLeafContent{"Outra cena",{}})}}});
  const auto multi_move=move_narrative_section({multi,{5,5}},whole,{});
  need(multi_move.document.content=="Três.\nUm.\nDois." && multi_move.document.resmas.front().start==6 && multi_move.document.resmas.front().end==15,"Multiline alternative fragmented during section movement");
  identities(multi,multi_move.document);
  auto deep=service.writing().create_document("Limite de profundidade — núcleo");deep.content="A.\nS.";deep.paragraphs=project::identify_paragraphs(deep.content);
  std::string deepest;
  for(int i=0;i<64;++i){deep=create_narrative_section(deep,"Nível "+std::to_string(i),deepest,0,2,{});deepest=last(deep);}
  deep=create_narrative_section(deep,"Fonte",{},3,5,{});const auto deep_source=last(deep);
  refuses([&]{(void)move_narrative_section({deep,{}},deep_source,{deepest,{}});},"Depth limit accepted a sixty-fifth ancestor");
  // Empty positions persist without creating a character or paragraph.
  auto e=d;e=create_narrative_section(e,"Vazia",{},6,6,{});const auto empty=last(e);closed(e,empty);
  auto moved_empty=move_narrative_section({e,{4,4}},empty,{{},first});
  need(moved_empty.document.content==d.content && moved_empty.document.paragraphs==d.paragraphs,"Moving empty section changed the manuscript");
  tree=narrative_structure(moved_empty.document);
  need(tree.front().id==empty && tree.front().empty && tree.front().start==0,"Empty position did not move independently");
  auto child_empty=move_narrative_section(moved_empty,empty,{child,{}});
  need(position(narrative_structure(child_empty.document),empty).parent==child && child_empty.document.content==d.content,"Empty section did not enter hierarchy");
  const project::NarrativeIndex empty_boundary(child_empty.document.anchors,child_empty.document.semantics);
  need(!empty_boundary.at(6).ambiguous && empty_boundary.at(6).path==std::vector<std::string>{second},"Empty descendant at parent's end captured next section's first block");
  auto two=e;two=create_narrative_section(two,"Outra vazia",{},6,6,{});const auto another=last(two);closed(two,another);
  auto swapped=move_narrative_section({two,{}},another,{{},empty});
  tree=narrative_structure(swapped.document);
  need(position(tree,another).sibling_index<position(tree,empty).sibling_index && swapped.document.content==d.content,"Coincident empty positions lost explicit sibling order");
  auto restored=persistence::decode_document_snapshot(persistence::encode_document_snapshot(swapped.document));
  const auto saved=narrative_structure(restored);
  need(position(saved,another).sibling_index==position(tree,another).sibling_index && position(saved,empty).sibling_index==position(tree,empty).sibling_index,"Snapshot lost empty sibling order");
  auto empty_history=DocumentEditSession{};empty_history.open({two,{4,4}});
  need(empty_history.commit(swapped,"Reordenar vazias"),"Metadata-only empty section move did not form a transaction");
  need(narrative_structure(empty_history.undo()->document)==narrative_structure(two),"Undo lost coincident empty order");
  need(narrative_structure(empty_history.redo()->document)==narrative_structure(swapped.document),"Redo lost coincident empty order");
  // A header-only section remains a block destination after blank removal.
  auto reserve=service.writing().create_document("Limpeza de vazio — núcleo");reserve.content="Alvo.\nVizinho.";reserve.paragraphs=project::identify_paragraphs(reserve.content);
  reserve=create_narrative_section(reserve,"Origem",{},0,5,{});const auto origin=last(reserve);
  auto out=move_narrative_block({reserve,{2,2}},1);
  auto cleaned=replace_selection(out,0,1,"");cleaned.selection={0,0};
  need(cleaned.document.content=="Vizinho.\nAlvo." && position(narrative_structure(cleaned.document),origin).empty,"Deleting filler destroyed the independent section position");
  need(project::NarrativeIndex(cleaned.document.anchors,cleaned.document.semantics).at(0).path.empty(),"Removing filler captured neighbouring text");
  const auto entered=enter_adjacent_empty_narrative_section(cleaned,-1);
  need(entered.has_value() && entered->document.content==cleaned.document.content && position(narrative_structure(entered->document),origin).empty==false,"Block could not enter a section without a physical filler");
  need(project::NarrativeIndex(entered->document.anchors,entered->document.semantics).at(1).path.back()==origin,"Returned block belongs to wrong section");
  identities(cleaned.document,entered->document);
  // Return into empty parent and child one depth at a time.
  auto depth=service.writing().create_document("Profundidade vazia — núcleo");depth.content="Fim.";depth.paragraphs=project::identify_paragraphs(depth.content);
  depth=create_narrative_section(depth,"Pai vazio",{},0,0,{});const auto empty_parent=last(depth);closed(depth,empty_parent);
  depth=create_narrative_section(depth,"Filha vazia",empty_parent,0,0,{});const auto empty_child=last(depth);closed(depth,empty_child);closed(depth,empty_parent);
  const auto enter_parent=enter_adjacent_empty_narrative_section({depth,{1,1}},-1);
  need(enter_parent && project::NarrativeIndex(enter_parent->document.anchors,enter_parent->document.semantics).at(1).path==std::vector<std::string>{empty_parent},"Empty parent was skipped");
  const auto enter_child=enter_adjacent_empty_narrative_section(*enter_parent,-1);
  need(enter_child && project::NarrativeIndex(enter_child->document.anchors,enter_child->document.semantics).at(1).path==std::vector<std::string>{empty_parent,empty_child},"Empty child was skipped");
  DocumentEditSession history;history.open({d,{4,3}});need(history.commit(end,"Mover seção"),"Section draft did not form a transaction");
  need(project::same_document_state(history.undo()->document,d),"Undo did not restore exact structure");
  need(project::same_document_state(history.redo()->document,end.document),"Redo did not restore exact structure");
  const auto saved_doc=service.writing().update_document(swapped.document);service.close();service.open(root/"source.inde");
  const auto reopened=service.writing().document(saved_doc.id);need(reopened && project::same_document_state(*reopened,saved_doc),"SQLite reopen lost section order or identities");
  std::cout<<checks<<" narrative structure checks OK\n";return 0;
 }catch(const std::exception &e){std::cerr<<"FAIL "<<e.what()<<"\nPreserved: "<<root<<'\n';return 1;}
}

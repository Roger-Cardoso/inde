#include "inde/application/project_service.hpp"
#include "inde/application/text_semantic_service.hpp"
#include "inde/application/document_edit_session.hpp"
#include "inde/application/narrative_sections.hpp"
#include "inde/project/semantic_editor.hpp"
#include "inde/project/manifest.hpp"
#include "inde/project/document_paragraphs.hpp"
#include "inde/persistence/semantic_codec.hpp"
#include "inde/persistence/json.hpp"
#include "inde/persistence/sqlite_database.hpp"
#include <fstream>
#include <iostream>
#include <algorithm>
using namespace inde;
namespace fs=std::filesystem;
namespace {
int checks{};
void need(bool value,const std::string &why){if(!value)throw std::runtime_error(why);++checks;}
template<class F>void refuses(F run){bool failed=false;try{run();}catch(const std::exception &){failed=true;}need(failed,"Inválido aceito");}
}
int main(){try{
  const auto root=fs::temp_directory_path()/("inde-semantic-editor-"+project::new_uuid());fs::create_directories(root);
  setenv("XDG_CONFIG_HOME",(root/"config").c_str(),1);
  application::ProjectService service;service.create(root/"fixture.inde","Marcações fictícias");
  const auto types=service.writing().semantic_types();
  const auto *old=project::find_annotation_type(types,"inde.semantic.dialogue",1);
  const auto *fresh=project::latest_annotation_type(types,"inde.semantic.dialogue");
  need(old && fresh && fresh->version==2,"Versões de diálogo ausentes");
  need(std::none_of(old->fields.begin(),old->fields.end(),[](const auto &f){return f.key==project::semantic_names_field;}),"Definição antiga alterada");
  for(const auto &t:types)project::validate(t);
  const auto entities=service.narrative().entity_types();
  const auto character=std::find_if(entities.begin(),entities.end(),[](const auto &t){return t.key=="character";});
  const auto lia=service.narrative().create_entity(character->id,"Lia","Guardiã da casa");
  const auto raul=service.narrative().create_entity(character->id,"Raul","Visitante");
  project::EntityAlias alias;alias.entity_id=lia.id;alias.name="A Guardiã";alias.kind="nickname";
  alias=service.worldbuilding().save_alias(alias);
  auto d=service.writing().create_document("Conversa — marcações");
  d.content="— Quem bateu?\n— Fui eu.\nMara abriu a porta.\nO vento atravessou o corredor.";
  d.paragraphs=project::identify_paragraphs(d.content);
  d=service.writing().update_document(d);
  using K=project::SemanticFieldKind;
  d=application::TextSemanticService::create(d,*old,0,13,{{"speaker",{K::Entity,{lia.id}}},{"acts",{K::Enum,{"question"}}}});
  const auto first=d.semantics.annotations.back().id;
  const auto second_start=project::utf8_character_count("— Quem bateu?\n");
  d=application::TextSemanticService::create(d,*old,second_start,second_start+9,{{"speaker",{K::Entity,{raul.id}}},{"interaction",{K::Enum,{"response"}}}});
  const auto second=d.semantics.annotations.back().id;
  auto named=d;named.semantics.annotations.front().type_version=2;
  project::set_semantic_entity_names(named.semantics.annotations.front(),{{"speaker",lia.id,alias.id,alias.name}});
  service.writing().validate_semantic_document(named);
  need(project::semantic_entity_names(named.semantics.annotations.front()).front().entity==lia.id,"Nome trocou a identidade");
  need(named.content==d.content && named.anchors.size()==d.anchors.size(),"Nome reescreveu texto/âncoras");
  need(project::same_semantics(persistence::decode_semantics(persistence::encode_semantics(named.semantics)),named.semantics),"Nome perdeu roundtrip");
  auto wrong=named.semantics.annotations.front();
  refuses([&]{project::set_semantic_entity_names(wrong,{{"addressees",lia.id,alias.id,alias.name}});});
  refuses([&]{project::set_semantic_entity_names(wrong,{{"speaker",raul.id,alias.id,alias.name}});});
  refuses([&]{project::set_semantic_entity_names(wrong,{{"speaker",lia.id,alias.id,alias.name},{"speaker",lia.id,alias.id,alias.name}});});
  refuses([&]{project::set_semantic_entity_names(wrong,{{"speaker",lia.id,"bad-id",alias.name}});});
  auto legacy=d.semantics.annotations.front();refuses([&]{project::set_semantic_entity_names(legacy,{{"speaker",lia.id,alias.id,alias.name}});});
  auto forged=named;auto &mark=forged.semantics.annotations[1];mark.type_version=2;
  project::set_semantic_entity_names(mark,{{"speaker",raul.id,alias.id,alias.name}});
  refuses([&]{service.writing().validate_semantic_document(forged);});
  auto deep=named.semantics.annotations.front();deep.fields[project::semantic_names_field].values={std::string(1000,'[')+std::string(1000,']')};
  refuses([&]{(void)project::semantic_entity_names(deep);});
  auto future=named;future.semantics.annotations.front().type_version=99;
  future.semantics.annotations.front().fields[project::semantic_names_field].values={"formato futuro preservado"};
  service.writing().validate_semantic_document(future);
  need(project::semantic_entity_names(future.semantics.annotations.front()).empty(),"Versão futura foi interpretada");
  auto personal=future.semantics.annotations.front();personal.type_key="personal.demo";personal.type_version=1;
  project::set_semantic_entity_names(personal,{});
  need(personal.fields.at(project::semantic_names_field).values==std::vector<std::string>{"formato futuro preservado"},"Campo pessoal apagado");
  auto next=application::TextSemanticService::relate(named,second,first,"inde.semantic.response-to");
  need(next.semantics.relations.size()==1 && next.semantics.relations.front().source_annotation_id==second && next.semantics.relations.front().target_annotation_id==first,"Direção da resposta errada");
  refuses([&]{(void)application::TextSemanticService::relate(next,second,first,"inde.semantic.response-to");});
  application::DocumentEditSession history;history.open({d,{}});need(history.commit({next,{}},"Conectar e nomear"),"Sem transação");
  need(project::same_semantics(history.undo()->document.semantics,d.semantics),"Undo perdeu contexto");
  need(project::same_semantics(history.redo()->document.semantics,next.semantics),"Redo perdeu nome/conexão");
  auto view=next;
  view=application::TextSemanticService::create_document_perspective(view,{{"person",{K::Enum,{"third_person"}}},{"focalization",{K::Enum,{"internal"}}},{"viewpoint",{K::Entity,{lia.id}}}});
  view.semantics.annotations.back().type_version=2;
  need(application::TextSemanticService::perspective_at(view,2).effective_declaration.has_value(),"Perspectiva v2 ignorada");
  next=service.writing().update_document(next);
  need(project::same_semantics(service.writing().document(next.id)->semantics,next.semantics),"Persistência perdeu nomes/relações");
  service.worldbuilding().remove_alias(alias);
  service.writing().validate_semantic_document(next);
  need(project::semantic_entity_names(next.semantics.annotations.front()).front().label=="A Guardiã","Remover pseudônimo apagou nome salvo");
  // Restore the existing alias for the GUI fixture, preserving its identity.
  alias.token.clear();alias.updated_at.clear();alias=service.worldbuilding().save_alias(alias);
  // GUI starts with v1 marks: editing adopts v2 explicitly, without migration.
  d=service.writing().update_document(d);
  std::array<project::NarrativeField,3> context{{{true,"Lia"},{true,"Noite anterior"},{true,"Varanda"}}};
  d=application::create_narrative_section(d,"Conversa na varanda","",0,project::utf8_character_count(d.content),context);
  d=service.writing().update_document(d);
  persistence::SqliteDatabase db(service.current()->path()/"data/project.sqlite3");
  auto integrity=db.prepare("PRAGMA integrity_check");need(integrity.step() && integrity.column_text(0)=="ok","Integridade");
  auto fk=db.prepare("PRAGMA foreign_key_check");need(!fk.step(),"FK inválida");
  persistence::json::Value::Array mark_types;
  for(const auto &t:types) {
    const auto *latest=project::latest_annotation_type(types,t.key);
    if(t.key=="inde.author.narrative-section" || t.key=="inde.editor.review-state" || t.key=="inde.editor.suggestion" || latest->version!=t.version)continue;
    mark_types.emplace_back(t.version==1?t.key:t.key+"@"+std::to_string(t.version));
  }
  std::ofstream(root/"fixture.json")<<persistence::json::serialize(persistence::json::Value::Object{{"document",d.id},{"first",first},{"second",second},{"lia",lia.id},{"raul",raul.id},{"alias",alias.id},{"character_index",static_cast<std::int64_t>(std::distance(entities.begin(),character)+1)},{"mark_types",mark_types}});
  std::cout<<"PASS "<<checks<<" checks "<<root<<'\n';return 0;
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}}

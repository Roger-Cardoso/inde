#include "formula_entity_context.hpp"
#include "object_composite_pilot.hpp"
#include "object_formula_hub.hpp"
#include "inde/application/project_service.hpp"
#include "inde/project/worldbuilding.hpp"
#include "inde/persistence/project_database_repository.hpp"
#include <algorithm>
#include <iostream>
using namespace inde;using V=persistence::json::Value;using O=V::Object;
int main() try {
 int checks{};const auto need=[&](bool b){if(!b)throw std::runtime_error("Integração de nomes divergiu na verificação "+std::to_string(checks+1));++checks;};
 const auto root=std::filesystem::temp_directory_path()/("inde-formula-entities-"+project::new_uuid());
 setenv("XDG_CONFIG_HOME",(root/"config").c_str(),1);
 application::ProjectService service;service.create(root/"A.inde","Mesmo nome");
 const auto types=service.narrative().entity_types();const auto type=std::find_if(types.begin(),types.end(),[](const auto &t){return t.key=="character";})->id;
 auto entity=service.narrative().create_entity(type,"Lia");auto other=service.narrative().create_entity(type,"Tomás");
 project::EntityAlias alias;alias.entity_id=entity.id;alias.name="A Guardiã";alias.kind="nickname";alias=service.worldbuilding().save_alias(alias);
 const auto owner=service.current()->manifest().project_id;
 objects::formula::EntityContext context(persistence::ProjectDatabaseRepository::database_path(service.current()->path()),owner);
 V model=O{{"kind","entity"},{"title","Antagonista"},{"variable","Vilao"},{"entity",entity.id},{"alias",""}};
 auto source=objects::formula::hub::compile(model);auto decoded=objects::formula::hub::recognize(source);need(decoded.has_value());need(persistence::json::serialize(*decoded)==persistence::json::serialize(model));
 objects::formula::Record role;role.id=project::new_uuid();role.name="Papel";role.advanced=true;role.source=source;
 objects::formula::Record phrase;phrase.id=project::new_uuid();phrase.name="Frase";phrase.advanced=true;phrase.source="resultado Papel.Vilao & \" chegou\"";objects::formula::bind(phrase,{role,phrase});
 const auto display=[&]{return objects::formula::evaluate({role,phrase},context.resolver()).at(phrase.id).display;};
 need(display()=="Lia chegou");entity.name="Lia Monteiro";entity=service.narrative().update_entity(entity);need(display()=="Lia Monteiro chegou");need(role.source==source);
 auto m=model.as_object();m["alias"]=alias.id;role.source=objects::formula::hub::compile(m);need(display()=="A Guardiã chegou");
 m["entity"]=other.id;m["alias"]="";role.source=objects::formula::hub::compile(m);need(display()=="Tomás chegou");need(service.narrative().entity(entity.id)->name=="Lia Monteiro");
 m["alias"]=alias.id;role.source=objects::formula::hub::compile(m);need(!objects::formula::evaluate({role},context.resolver()).at(role.id).valid);
 objects::formula::EntityContext wrong(persistence::ProjectDatabaseRepository::database_path(service.current()->path()),project::new_uuid());need(!objects::formula::evaluate({role},wrong.resolver()).at(role.id).valid);

 // Exercise the native composition boundary, persistence and public projection.
 auto doc=service.writing().create_document("Nomes no documento");doc.content="Trecho-base.";doc.paragraphs=project::identify_paragraphs(doc.content);doc=service.writing().update_document(doc);
 const auto folder=service.current()->path()/"documents"/"composed";std::filesystem::create_directories(folder);std::filesystem::permissions(folder,std::filesystem::perms::owner_all);
 m["alias"]="";m["entity"]=entity.id;
 {
  objects::pilot::Session session(folder/doc.id,owner,doc,objects::pilot::DocumentBinding::Live);
  const auto op=[&](const std::string &name,O args=O{}){args["op"]=name;args["expected"]=session.request(O{{"op","view"}}).at("state").at("revision");auto response=session.request(args);if(!response.at("accepted").as_boolean())throw std::runtime_error(response.at("error").as_string());return response.at("state");};
  auto view=op("create_formula_hub",O{{"name","Papel"},{"model",m},{"before",""},{"table",""},{"cell",""},{"prefix",""},{"suffix",""}});need(view.at("formulas").as_array().front().at("display").as_string()=="Lia Monteiro");
  auto changed=m;changed["variable"]="OutroPapel";bool refused=false;try{objects::formula::hub::preserve_symbols(objects::formula::hub::compile(m),changed);}catch(...){refused=true;}need(refused);
  const auto projection=session.output_snapshot();need(projection.at("blocks").as_array().back().at("text").as_string()=="Lia Monteiro");
  (void)op("save");
 }
 {
  objects::pilot::Session session(folder/doc.id,owner,doc,objects::pilot::DocumentBinding::Live);const auto output=session.output_snapshot();need(output.at("blocks").as_array().back().at("text").as_string()=="Lia Monteiro");
  const auto public_output=objects::pilot::Session::publication_snapshot(folder/doc.id,owner,doc);need(public_output.at("blocks").as_array().back().at("text").as_string()=="Lia Monteiro");
 }
 application::ProjectService second;second.create(root/"B.inde","Mesmo nome");objects::formula::EntityContext isolated(persistence::ProjectDatabaseRepository::database_path(second.current()->path()),second.current()->manifest().project_id);m["alias"]="";role.source=objects::formula::hub::compile(m);need(!objects::formula::evaluate({role},isolated.resolver()).at(role.id).valid);
 need(!objects::formula::hub::recognize(source+"\nresultado 42"));
 std::cout<<checks<<" verificações de entidade, apelido, atualização, dependência e isolamento aprovadas\n";
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}

#include "attribute_growth_store.hpp"
#include "inde/application/project_service.hpp"
#include "inde/application/contextual_planning.hpp"
#include "inde/persistence/project_database_repository.hpp"
#include "inde/persistence/sqlite_database.hpp"
#include "inde/persistence/json.hpp"
#include <fstream>
#include <iostream>
#include <glib.h>

namespace {
using namespace inde;
using namespace attribute_growth;
namespace fs=std::filesystem;
namespace json=persistence::json;
using O=json::Value::Object;
void check(bool value,const char *message) {if (!value) throw std::runtime_error(message);}
template<class F> void refused(F f) {bool failed=false;try {f();} catch (const std::exception &) {failed=true;}check(failed,"Operação inválida foi aceita");}
void pass(const char *label) {std::cout<<"PASS "<<label<<'\n';}
}
int main(int argc,char **argv) {
  try {
    check(argc==2,"Informe uma pasta nova para o ensaio e demonstração");
    const auto root=fs::absolute(argv[1]);check(!fs::exists(root),"A pasta deve ser nova");fs::create_directories(root);
    g_setenv("XDG_CONFIG_HOME",(root/"perfil").c_str(),true);
    application::ProjectService service;
    const auto path=service.create(root/"Catalogo","Demo — Dinâmica e planejamento").path();
    std::string character_type;
    for (const auto &type:service.narrative().entity_types()) if (type.key=="character") character_type=type.id;
    check(!character_type.empty(),"Categoria de personagem ausente");
    const auto activity_type=service.narrative().create_entity_type("growth-activity","Atividade de demonstração").id;
    auto ana=service.narrative().create_entity(character_type,"Ana da Ponte","Personagem fictícia para conferir vínculos");
    const auto bia=service.narrative().create_entity(character_type,"Bia do Vale","Outra personagem fictícia");
    const auto office=service.narrative().create_entity(activity_type,"Oficina do Norte","Contexto fictício, sem simulação econômica");
    const auto school=service.narrative().create_entity(activity_type,"Escola da Margem","Outra entidade de contexto");
    for (int i=0;i<205;++i) static_cast<void>(service.narrative().create_entity(activity_type,"ZZ Referência "+std::to_string(i)));
    const auto ip=service.create_intellectual_property("Demonstração de vínculos","","").id;
    const auto work=service.create_work(ip,"Caderno fictício","","","pt-BR","Planejamento").id;
    application::ContextualPlanningService planning(service);
    const auto plan=planning.create_plan(work,"Treinos e referências");
    const auto part=planning.create_moment(planning.snapshot(plan),"Ana retoma os treinos","Intenção de planejamento; curva não altera este texto.");
    const auto target=planning.reference_target(work,"entity",ana.id);
    static_cast<void>(planning.add_reference(planning.snapshot(plan),part,target,"Personagem acompanhada no cenário"));
    persistence::SqliteDatabase db(persistence::ProjectDatabaseRepository::database_path(path));
    const auto seed=for_entity(path,ana.id),activity=for_entity(path,office.id);
    check(seed.character==ana.id && seed.activity_entity.empty() && activity.activity_entity==office.id && activity.character.empty(),"Ponte atribuiu o papel errado");
    check(db.query_integer("SELECT count(*) FROM sqlite_master WHERE name='attribute_growth_scenarios'")==0,"Preparar cenário escreveu no banco");
    pass("catálogo paginado preenchido e preparação do planejamento sem escrita");
    auto scenario=seed;scenario.title="Treino de Ana";scenario.attribute="Resistência";scenario.activity="Tarefas na oficina";
    scenario.activity_entity=office.id;scenario.regimes={{100,8,.01},{600,12,.02}};
    auto linked=save(path,scenario);
    check(linked.character_name==ana.name && linked.activity_entity_name==office.name && linked.revision==1,"Vínculos ou nomes não foram gravados");
    check(related_to(linked,ana.id) && related_to(linked,office.id) && !related_to(linked,bia.id) && !related_to(linked,""),"Filtro contextual inferiu relação indevida");
    refused([&]{auto wrong=linked;wrong.character=office.id;save(path,wrong);});
    refused([&]{auto wrong=linked;wrong.activity_entity=project::new_uuid();save(path,wrong);});
    pass("personagem e entidade por identidade, filtro contextual e recusa de vínculo inválido");
    auto stale=linked;linked.activity="Retomada nativa";linked=save(path,linked);
    refused([&]{save(path,stale);});
    check(list(path).front().revision==2,"Revisão concorrente não foi protegida");
    pass("retomada e proteção contra sobrescrita desatualizada");
    ana.name="Ana da Ponte — nome atualizado";ana=service.narrative().update_entity(ana);
    linked=save(path,linked);check(linked.character==ana.id && linked.character_name==ana.name,"Renomeação alterou a identidade ou conservou rótulo antigo");
    pass("renomeação preserva a identidade e atualiza o retrato do nome");
    const auto count=db.query_integer("SELECT count(*) FROM entities");
    Scenario external;external.title="Referências de outro caderno";external.attribute="Disciplina";
    external.external_character={"Lia do caderno","Caderno externo / personagem Lia"};
    external.external_activity={"Guilda das Dunas","Notas externas / guilda"};
    const auto independent=save(path,external);
    auto mixed=for_entity(path,bia.id);mixed.title="Bia e academia externa";mixed.attribute="Fôlego";
    mixed.external_activity={"Academia itinerante",""};save(path,mixed);
    check(db.query_integer("SELECT count(*) FROM entities")==count,"Referência externa criou entidade");
    refused([&]{auto wrong=external;wrong.character=ana.id;save(path,wrong);});
    refused([&]{auto wrong=external;wrong.external_character={"   ","Origem"};save(path,wrong);});
    refused([&]{auto wrong=external;wrong.external_activity={"","Origem sem nome"};save(path,wrong);});
    check(!related_to(independent,ana.id),"Referência externa ganhou vínculo por inferência");
    pass("externos e vínculos mistos sem cadastro, com nomes e origens preservados");
    Scenario loose;loose.title="Legado sem vínculos";loose.attribute="Técnica";auto legacy=save(path,loose);
    {
    auto q=db.prepare("SELECT payload FROM attribute_growth_scenarios WHERE id=?");q.bind(1,legacy.id);check(q.step(),"Cenário legado ausente");
    auto v=json::parse(q.column_text(0)).as_object();v["version"]=1;
    for (const auto *key:{"character_name","activity_entity_name","external_character","external_activity"}) v.erase(key);
    auto update=db.prepare("UPDATE attribute_growth_scenarios SET payload=? WHERE id=?");update.bind(1,json::serialize(v,false));update.bind(2,legacy.id);update.run();
    }
    check(list(path).size()==4,"Leitura de cenário versão 1 falhou");
    pass("leitura compatível dos cenários anteriores sem vínculos");
    service.save();service.close();service.open(path);
    const auto all=list(path);
    const auto find=[&](const std::string &id)->Scenario {for (const auto &s:all) if (s.id==id) return s;throw std::runtime_error("Cenário perdido");};
    auto resumed=find(linked.id);check(resumed.character==ana.id && resumed.activity_entity==office.id && resumed.regimes.size()==2,"Reabertura perdeu vínculos/regimes");
    resumed.parameters.weekly_hours=14;resumed=save(path,resumed);check(resumed.character==ana.id && resumed.activity_entity==office.id,"Retomada perdeu vínculos");
    const auto ext=find(independent.id);check(ext.external_character.name==external.external_character.name && ext.external_activity.source==external.external_activity.source,"Reabertura perdeu referência externa");
    check(planning.snapshot(plan).references.front().target_id==ana.id,"Cenário alterou o planejamento");
    check(db.query_text("PRAGMA integrity_check")=="ok","Integridade inválida");
    auto fk=db.prepare("PRAGMA foreign_key_check");check(!fk.step(),"Chave estrangeira inválida");
    pass("salvar, reabrir e continuar com vínculos locais e externos; planejamento preservado");
    service.save();
    {
      application::ProjectService empty;
      const auto empty_path=empty.create(root/"SemCatalogo","Teste — externos sem catálogo").path();
      check(empty.narrative().entities().empty(),"Projeto de teste não começou vazio");
      auto free=save(empty_path,external);
      empty.save();empty.close();empty.open(empty_path);
      check(empty.narrative().entities().empty() && list(empty_path).front().external_character.name==external.external_character.name,
            "Externo exigiu cadastro ou perdeu a referência no Projeto vazio");
      pass("referências externas em Projeto sem entidades, inclusive após reabertura");
      const auto ghost=empty.narrative().create_entity(empty.narrative().entity_types().front().id,"Referência provisória");
      Scenario missing;missing.title="Vínculo removido";missing.attribute="Técnica";missing.activity_entity=ghost.id;
      missing=save(empty_path,missing);
      empty.narrative().delete_entity(ghost.id);
      refused([&]{save(empty_path,missing);});
      refused([&]{for_entity(empty_path,ghost.id);});
      bool preserved=false;for (const auto &s:list(empty_path)) if (s.id==missing.id)
        preserved=s.activity_entity==ghost.id && s.activity_entity_name==ghost.name;
      check(preserved,"Vínculo ausente foi apagado silenciosamente");
      missing.activity_entity.clear();missing.external_activity={ghost.name,"Entidade removida / "+ghost.id};
      missing=save(empty_path,missing);
      check(empty.narrative().entities().empty() && missing.external_activity.name==ghost.name,
            "Decisão explícita sobre vínculo ausente recriou entidade");
      empty.save();empty.close();
      pass("vínculo removido preserva nome/identidade; continuação por referência externa exige decisão explícita");
    }
    json::Value::Array order,characters;
    persistence::EntityQuery query;query.limit=200;
    for (;;) {const auto entities=service.narrative().entities(query);for (const auto &e:entities) {
      order.emplace_back(e.id);if (e.entity_type_id==character_type) characters.emplace_back(e.id);
    } if (entities.size()<query.limit) break;query.offset+=entities.size();}
    std::ofstream(root/"catalogo.json")<<json::serialize(O{{"project",path.string()},{"ana",ana.id},{"bia",bia.id},
      {"office",office.id},{"school",school.id},{"linked",linked.id},{"external",independent.id},
      {"entities",std::move(order)},{"characters",std::move(characters)}},true);
    std::ofstream(root/"PRONTA")<<"DYN-LINK-01\n";
    std::cout<<"DEMO "<<root<<'\n';return 0;
  } catch (const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}
}

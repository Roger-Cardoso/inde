#include "inde/application/project_service.hpp"
#include "inde/application/narrative_sections.hpp"
#include "inde/project/document_paragraphs.hpp"
#include "inde/project/manifest.hpp"
#include "inde/application/text_semantic_service.hpp"
#include "inde/project/worldbuilding.hpp"
#include "inde/project/semantic_editor.hpp"
#include "object_composite_pilot.hpp"
#include "inde/persistence/enchant_spelling_provider.hpp"
#include "inde/application/proofreading_service.hpp"
#include "inde/persistence/json.hpp"
#include "project_file_transport.hpp"
#include "cartography/unified_model.hpp"
#include "cartography/regional_model.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <algorithm>
using namespace inde;
int main(int argc,char **argv) try {
  if(argc!=2)throw std::runtime_error("Informe uma pasta nova para os dados fictícios");
  const std::filesystem::path root=std::filesystem::absolute(argv[1]);
  if(std::filesystem::exists(root))throw std::runtime_error("A pasta já existe");
  std::filesystem::create_directories(root);
  setenv("XDG_CONFIG_HOME",(root/"perfil-gerador/config").c_str(),1);
  persistence::json::Value::Array metadata;
  for(int n=0;n<2;++n) {
    application::ProjectService service;const auto folder=root/("fonte-"+std::to_string(n)+".inde");
    service.create(folder,n==0?"Maré de dentro — demonstração":"Maré de dentro — outro projeto");
    const auto work=service.start_work("A casa do estuário","","Universo de demonstração");
    const auto types=service.narrative().entity_types();
    const auto type=std::find_if(types.begin(),types.end(),[](const auto &v){return v.key=="character";});
    if(type==types.end())throw std::runtime_error("Tipo Personagem indisponível");
    const auto lia=service.narrative().create_entity(type->id,"Lia Monteiro",n==0?"Reconhece a letra da carta antes de chegar à ponte.":"Personagem do segundo projeto. Não pertence ao primeiro.");
    (void)service.narrative().create_entity(type->id,"Tomás Monteiro","Irmão de Lia. A chegada interrompe dez anos de silêncio.");
    project::EntityAlias alias;alias.entity_id=lia.id;alias.name="A Guardiã da ponte";alias.kind="nickname";(void)service.worldbuilding().save_alias(alias);
    auto calendar=project::calendar_template("gregorian");calendar.id.clear();calendar.name="Calendário do estuário";calendar.engine="custom";calendar.rule_revision.clear();calendar.months[0].name="Aurimês";(void)service.worldbuilding().create_calendar(calendar);
    auto doc=service.writing().create_document("A ponte");
    const std::string paragraph="Lia apertou a carta entre os dedos. Precisava atravessar antes que o sino tocasse outra vez. Não era a água escura que a fazia hesitar. A chuva tinha parado, mas o corrimão ainda guardava o frio da noite. Do outro lado do rio, uma janela se acendeu. ";
    doc.content=n==0?"O caminho da ponte.\n":"Outro projeto, outra passagem.\n";
    for(int i=0;i<12;++i){for(int j=0;j<3;++j)doc.content+=paragraph;doc.content+="\n";}
    doc.content+="Ela deixou a mão sobre a madeira e escutou.";
    doc.paragraphs=project::identify_paragraphs(doc.content);
    std::array<project::NarrativeField,3> context{{{true,"Lia"},{true,"Antes do sino"},{true,"Ponte do estuário"}}};
    doc=application::create_narrative_section(doc,"A travessia",{},0,project::utf8_character_count(doc.content),context);
    const auto parent=doc.semantics.annotations.back().id;
    doc=application::create_narrative_section(doc,"A carta",parent,doc.paragraphs.rows[1].start,doc.paragraphs.rows[2].end,{});
    const auto semantic_types=service.writing().semantic_types();
    if(const auto *mention=project::latest_annotation_type(semantic_types,"inde.semantic.entity-mention"))doc=application::TextSemanticService::create(doc,*mention,doc.paragraphs.rows[1].start,doc.paragraphs.rows[1].start+3,{{"target",{project::SemanticFieldKind::Entity,{lia.id}}}});
    doc=service.writing().update_document(doc);
    const auto composed=folder/"documents"/"composed";std::filesystem::create_directories(composed);std::filesystem::permissions(composed,std::filesystem::perms::owner_all);
    {objects::pilot::Session sheet(composed/doc.id,service.current()->manifest().project_id,doc,objects::pilot::DocumentBinding::Live);
      using V=persistence::json::Value;using O=V::Object;
      const auto op=[&](const std::string &name,O args=O{}){args["op"]=name;args["expected"]=sheet.request(O{{"op","view"}}).at("state").at("revision");const auto result=sheet.request(args);if(!result.at("accepted").as_boolean())throw std::runtime_error(result.at("error").as_string());return result.at("state");};
      (void)op("create_formula_hub",{{"name","Papel"},{"model",O{{"kind","entity"},{"title","Pessoa que chega"},{"variable","Pessoa"},{"entity",lia.id},{"alias",""}}},{"before",""},{"table",""},{"cell",""},{"prefix","Quem chega: "},{"suffix","."}});
      (void)op("create_table_sized",{{"before",""},{"title","Sinais da travessia"},{"header",true},{"rows",2},{"columns",2}});
      (void)op("save");
    }
    carto::Repository maps(folder);carto::World world;world.id=project::new_uuid();world.name="Estuário — mundo fictício";maps.add_world(world);
    carto::Region region;region.id=project::new_uuid();region.name="Vila e ponte";region.width_m=100000;region.height_m=100000;region.source="Dados fictícios da demonstração";
    carto::Feature bridge;bridge.id=project::new_uuid();bridge.name="Ponte do estuário";bridge.region_id=region.id;bridge.kind=carto::Kind::Bridge;bridge.layer=carto::layer_for(bridge.kind);bridge.paths={{{50000,40000}}};region.features.push_back(bridge);maps.add_region(region);
    carto::Placement placement;placement.world_id=world.id;placement.region_id=region.id;placement=maps.insert(region.id,world.id,placement,false);
    carto::View map_view;map_view.camera.center={-42,-15};map_view.camera.zoom=80;map_view.selected_placement=placement.id;maps.save_view(world.id,map_view);
    const auto project=service.current()->manifest().project_id;
    service.save();service.close();
    const auto packet=root/(n==0?"DEMONSTRACAO.inde":"OUTRO-PROJETO.inde");
    project_file::pack_directory(folder,packet,project_file::TransportProfile::Blocks);
    metadata.emplace_back(persistence::json::Value::Object{{"packet",packet.string()},{"project",project},{"document",doc.id},{"lia",lia.id},{"world",world.id},{"work",work.id}});
  }
  persistence::JsonDictionaryStore dictionaries(root/"dictionaries.json");persistence::EnchantSpellingProvider spelling;application::ProofreadingService proofreading(dictionaries,spelling);const auto dictionary=proofreading.create_dictionary("Palavras da demonstração").id;proofreading.add_word(dictionary,"IsoLúmen");
  std::ofstream(root/"fixture.json")<<persistence::json::serialize(metadata);
  std::cout<<root/"DEMONSTRACAO.inde"<<'\n';return 0;
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}

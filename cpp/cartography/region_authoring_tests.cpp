#include "region_authoring.hpp"
#include "compositor.hpp"
#include "inde/persistence/project_database_repository.hpp"
#include "inde/persistence/sqlite_database.hpp"
#include "inde/project/manifest.hpp"
#include <fstream>
#include <algorithm>
#include <iostream>
#include <glib.h>

namespace {
using namespace inde;
using namespace carto;
namespace fs=std::filesystem;
void require(bool v,const char *message) {if (!v) throw std::runtime_error(message);}
template<class F> void refused(F f,const char *message) {
  bool failed=false;try {f();} catch (const std::exception &) {failed=true;}
  require(failed,message);
}
void checkpoint(const char *name) {std::cout<<"PASS "<<name<<'\n';}
std::int64_t count_entities(const fs::path &p) {
  persistence::SqliteDatabase db(persistence::ProjectDatabaseRepository::database_path(p));
  return db.query_integer("SELECT count(*) FROM entities");
}
RegionPackage sample_cut() {
  const auto camera=earth_viewport(0,0,10,300,200);
  const auto point=[&](double x,double y){return camera.world(x,y);};
  const auto a=point(-20,-20),b=point(320,220),c=point(120,80),d=point(180,120);
  auto block=std::make_shared<EarthBlock>();
  block->push_back({{a.x,a.y,b.x,b.y},EarthStyle::Land,0,1,"Terra",{},
    {{a,{b.x,a.y},b,{a.x,b.y},a},{c,{d.x,c.y},d,{c.x,d.y},c}}});
  const auto ra=point(-20,100),rb=point(320,100);
  block->push_back({{ra.x,ra.y,rb.x,rb.y},EarthStyle::River,1,2,"Rio de teste",{},{{ra,rb}}});
  const auto place=point(150,50);
  block->push_back({{place.x,place.y,place.x,place.y},EarthStyle::Place,0,3,"Porto de teste",{}, {}});
  block->push_back({{place.x,place.y,place.x,place.y},EarthStyle::Place,19,4,"Localidade oculta",{}, {}});
  const auto outside=point(350,50);
  block->push_back({{outside.x,outside.y,outside.x,outside.y},EarthStyle::Place,0,5,"Fora do recorte",{}, {}});
  auto p=cut_atlas({{block},63},camera,{63,0,true},"Acervo sintético / licença de teste");
  require(p.region.features.size()==3,"Recorte perdeu feições ou trouxe elementos ocultos/externos");
  require(p.region.features.front().paths.size()==2,"Recorte perdeu anel interno");
  for (const auto &f:p.region.features) for (const auto &part:f.paths) for (auto xy:part) {
    auto q=earth_project(xy.y,xy.x);auto box=camera.bounds();
    require(q.x>=box.left-1e-12 && q.x<=box.right+1e-12 && q.y>=box.top-1e-12 && q.y<=box.bottom+1e-12,
            "Geometria escapou do retângulo exato");
  }
  checkpoint("recorte exato, anel interno, rótulo sem paths e ocultação por zoom");
  return p;
}
void antimeridian() {
  const auto camera=earth_viewport(0,179.99,10,300,200);
  auto block=std::make_shared<EarthBlock>();
  for (auto lon:{179.99,-179.99}) {
    const auto p=earth_project(0,lon);
    block->push_back({{p.x,p.y,p.x,p.y},EarthStyle::Place,0,static_cast<std::int64_t>(lon*100),"Ilha",{}, {}});
  }
  auto cut=cut_atlas({{block},8},camera,{8,0,true},"Teste do antimeridiano");
  require(cut.region.features.size()==2,"Antimeridiano perdeu uma das margens");
  checkpoint("recorte nos dois lados do antimeridiano");
  World earth;earth.id=project::new_uuid();earth.earth=true;earth.radius_m=6371000;
  Placement placement;placement.world_id=earth.id;placement.region_id=cut.region.id;
  for (bool mercator:{false,true}) {
    const auto fitted=fit_region(cut.region,placement,earth,900,600,mercator);
    require(std::abs(fitted.center.longitude)>179 && fitted.zoom>100,
            "Enquadramento geográfico voltou à câmera fixa ou perdeu o antimeridiano");
    Projection projection(fitted,900,600,mercator);
    for (const auto &f:cut.region.features) for (const auto &part:f.paths) for (auto xy:part) {
      const auto p=projection.screen({xy.x,xy.y});
      require(p.x>=0 && p.x<=900 && p.y>=0 && p.y<=600,"Enquadramento deixou vértice fora da vista");
    }
  }
  checkpoint("enquadramento pela geometria em Mercator e esfera, inclusive antimeridiano");
}
void budgets() {
  const auto camera=earth_viewport(0,0,10,300,200);
  auto block=std::make_shared<EarthBlock>();const auto p=camera.center;
  for (int i=0;i<1001;++i)
    block->push_back({{p.x,p.y,p.x,p.y},EarthStyle::Place,0,i,"Localidade",{}, {}});
  refused([&]{cut_atlas({{block},8},camera,{8,0,true},"Teste excessivo");},
          "Recorte acima do limite foi truncado ou aceito");
  checkpoint("recusa integral de recorte acima do orçamento");
}
}
int main(int argc,char **argv) {
  try {
    if (argc!=2 && argc!=4) throw std::runtime_error("Informe uma pasta nova para testes e demo e, opcionalmente, --atlas PASTA.");
    const fs::path root=fs::absolute(argv[1]);
    require(!fs::exists(root),"A pasta de teste precisa ser nova");fs::create_directories(root);
    g_setenv("XDG_CONFIG_HOME",(root/"profile").c_str(),true);
    application::ProjectService source,target;
    const auto source_path=source.create(root/"Origem","Demo — autoria cartográfica").path();
    const auto target_path=target.create(root/"Destino","Demo — destino cartográfico").path();
    Repository a(source_path),b(target_path);
    auto cut=sample_cut();antimeridian();budgets();
    refused([&]{decode_package(std::string(1000,'['));},"JSON profundo foi aceito");
    const auto before=a.catalog().epoch;
    require(before==0 && a.catalog().regions.empty(),"Consulta criou cartografia");
    refused([&]{cut_atlas({},earth_viewport(0,0,10,300,200),{},"Sem dados");},"Recorte vazio foi aceito");
    auto encoded=encode_package(cut);
    auto decoded=decode_package(encoded);
    require(decoded.region.features[1].paths==cut.region.features[1].paths,"Pacote perdeu precisão");
    auto corrupted=encoded;corrupted[corrupted.find("Porto")]='X';
    refused([&]{decode_package(corrupted);},"Pacote adulterado foi aceito");
    require(a.catalog().epoch==before,"Preparar pacote alterou o Projeto");
    checkpoint("preparação sem escrita, ida e volta exata e recusa de pacote adulterado");
    const auto entities=count_entities(source_path);
    auto adopted=a.adopt_region(cut.region,cut.origin,"",{0,0},0,false);
    require(count_entities(source_path)==entities,"Atlas criou entidades narrativas");
    auto work=a.region(adopted.region.id),origin=a.origin(work.id);
    require(!work.frozen && origin.frozen && work.id!=origin.id,"Referência e autoria não foram separadas");
    const auto corresponding=std::find_if(origin.features.begin(),origin.features.end(),
      [&](const auto &f){return f.id==work.features[0].origin_id;});
    require(corresponding!=origin.features.end() && work.features[0].geometry_id==corresponding->geometry_id,
            "A origem perdeu o compartilhamento íntegro");
    const auto original_geometry=origin.features[1].paths;
    auto river=work.features[1];
    for (const auto &f:work.features) if (f.kind==Kind::River) river=f;
    auto changed=river;changed.paths[0][0].y+=.00001;
    a.replace(river,changed);
    require(a.origin(work.id).features[1].paths==original_geometry,"Editar alterou a referência");
    refused([&]{a.replace(river,changed);},"Edição desatualizada foi aceita");
    auto frozen=origin.features[0];auto desired=frozen;desired.paths[0][0].x+=.00001;
    refused([&]{a.replace(frozen,desired);},"Referência congelada foi editada");
    checkpoint("referência imutável, derivação editável e revisão concorrente");
    // Exercise the additive contract on an existing extension, not just on a
    // newly installed table. Version 1 regions remain readable after upgrade.
    auto lake_region=a.region(work.id);Feature lake;
    lake.name="Lago autoral";lake.kind=Kind::Lake;lake.layer=layer_for(lake.kind);
    lake.paths={{{-.01,-.01},{.01,-.01},{0,.01}}};
    a.add_feature(work.id,lake_region.revision,lake);
    {
      persistence::SqliteDatabase db(persistence::ProjectDatabaseRepository::database_path(source_path));
      require(db.query_integer("SELECT version FROM unified_cartography_meta")==2,"Contrato dos novos tipos não foi atualizado");
    }
    work=a.region(work.id);
    checkpoint("migração transacional da extensão e preservação das regiões anteriores");
    Region blank;blank.id=project::new_uuid();blank.name="Vale autoral";blank.source="Autoria local";
    auto created=a.adopt_region(blank,{},"",{0,0},a.catalog().epoch,false);
    require(a.region(created.region.id).features.empty(),"Nova região recebeu elementos inventados");
    auto types=source.narrative().entity_types();require(!types.empty(),"Tipos narrativos ausentes");
    const auto entity=source.narrative().create_entity(types.front().id,"Ponto narrativo de teste");
    Feature place;place.name="Ponto narrativo de teste";place.kind=Kind::City;
    place.layer=layer_for(place.kind);place.entity_id=entity.id;place.paths={{{60000,42000}}};
    auto stored=a.add_feature(created.region.id,0,place);
    require(!stored.geometry_id.empty(),"Novo elemento não foi persistido");
    refused([&]{a.add_feature(created.region.id,0,place);},"Criação com revisão antiga foi aceita");
    checkpoint("região nova vazia e criação explícita de elemento com vínculo escolhido");
    auto package=decode_package(encode_package(package_region(source_path,created.region.id,{0,0},200)));
    require(narrative_links(package)==1,"Pacote perdeu o aviso de vínculo");
    refused([&]{b.adopt_region(package.region,package.origin,"",package.center,0,false,package.source_project);},
            "Transferência vinculou entidades do outro Projeto sem confirmação");
    require(b.catalog().regions.empty() && b.catalog().worlds.empty(),"Transferência recusada deixou dados parciais");
    auto imported=b.adopt_region(package.region,package.origin,"",package.center,0,true,package.source_project);
    auto loaded=b.region(imported.region.id);
    require(loaded.id!=package.region.id && loaded.features[0].id!=package.region.features[0].id,
            "Transferência reutilizou identidades");
    require(loaded.features[0].entity_id.empty() && loaded.features[0].name==package.region.features[0].name &&
            loaded.features[0].paths==package.region.features[0].paths &&
            loaded.features[0].note.find(entity.id)!=std::string::npos &&
            loaded.source.find(package.source_project)!=std::string::npos,
            "Transferência perdeu geometria, nome, decisão de vínculo ou origem");
    const auto epoch=b.catalog().epoch;
    refused([&]{b.adopt_region(package.region,{},"",{0,0},0,true,package.source_project);},"Importação desatualizada aceita");
    require(b.catalog().epoch==epoch,"Recusa de revisão alterou o destino");
    auto repeated=b.adopt_region(package.region,{},"",{0,0},epoch,true,package.source_project);
    require(repeated.region.id!=imported.region.id,"Importação repetida sobrescreveu a anterior");
    checkpoint("transferência entre Projetos, vínculos explícitos, rollback e novas identidades");
    auto geographic=package_region(source_path,work.id,cut.center,cut.zoom);
    auto moved=b.adopt_region(geographic.region,geographic.origin,"",geographic.center,b.catalog().epoch,true,geographic.source_project);
    require(b.origin(moved.region.id).features.size()==origin.features.size(),"Transferência perdeu a referência");
    require(b.region(moved.region.id).features.size()==work.features.size(),"Transferência perdeu feições");
    checkpoint("origem comparável preservada ao transferir recorte geográfico");
    regional::Map legacy;legacy.id=project::new_uuid();legacy.name="Região vetorial cadastrada";
    legacy.features.push_back({project::new_uuid(),legacy.id,entity.id,"Ponto",regional::Kind::City,{{{10000,10000}}},"Legado",0});
    regional::Repository(source_path).create(legacy);
    auto old=decode_package(encode_package(package_regional(source_path,regional::Repository(source_path).load(legacy.id))));
    require(old.region.features[0].paths[0][0]==Point{10000,10000},"Transferência do editor regional mudou unidades");
    auto legacy_import=b.adopt_region(old.region,{},"",{0,0},b.catalog().epoch,true,old.source_project);
    require(b.region(legacy_import.region.id).features[0].name==old.region.features[0].name,"Legado perdeu o nome");
    checkpoint("transferência das regiões já cadastradas no editor regional");
    {
      application::ProjectService limits;
      Repository repo(limits.create(root/"Limites","Teste de limites cartográficos").path());
      Region full;full.id=project::new_uuid();full.name="Limite acumulado";
      full.geographic=true;
      for (int n=0;n<4;++n) {
        Feature f;f.id=project::new_uuid();f.region_id=full.id;f.name="Curva de teste";
        f.kind=Kind::Contour;f.layer=layer_for(f.kind);f.paths.resize(1);
        for (int i=0;i<37500;++i) f.paths[0].push_back({i*.00001,n*.01});
        full.features.push_back(std::move(f));
      }
      auto adopted_full=repo.adopt_region(full,{},"",{0,0},0,false);
      auto extra=place;extra.entity_id.clear();extra.paths={{{0,0}}};
      refused([&]{repo.add_feature(adopted_full.region.id,0,extra);},"Criação excedeu o limite acumulado");
      auto old=repo.region(adopted_full.region.id).features.front(),next=old;
      next.paths[0].push_back({1,1});
      refused([&]{repo.replace(old,next);},"Edição excedeu o limite acumulado");
      require(repo.catalog().epoch==1 && repo.region(adopted_full.region.id).revision==0,
              "Recusa do orçamento deixou gravação parcial");
      limits.close();
    }
    checkpoint("limite acumulado de vértices na criação e na edição, sem escrita parcial");
    std::ofstream(root/"Recorte.inde-regiao")<<encode_package(geographic);
    std::ofstream(root/"Vale.inde-regiao")<<encode_package(package);
    if (argc==4) {
      require(std::string(argv[2])=="--atlas","Opção desconhecida");
      EarthArchive archive(argv[3],"recursos/cartografia-referencia/catalogo.json");
      const auto camera=earth_viewport(-13,-38.5,13,900,600);
      auto frame=archive.load({camera.bounds(),13,63,true});
      auto real=cut_atlas(frame,camera,{63,0,true},"Recorte de teste do acervo real / seis camadas");
      real.region.name="Salvador — recorte autoral de demonstração";
      auto accepted=a.adopt_region(real.region,real.origin,"",real.center,a.catalog().epoch,false);
      require(!a.region(accepted.region.id).features.empty(),"Acervo real não gerou região editável");
      std::ofstream(root/"Salvador.inde-regiao")<<encode_package(package_region(source_path,accepted.region.id,real.center,real.zoom));
      checkpoint("recorte das seis camadas do acervo real e criação da região editável");
    }
    a.save_view(adopted.world.id,{{cut.center,cut.zoom},all_layers,adopted.placement.id,false,true});
    b.save_view(imported.world.id,{{package.center,package.zoom},all_layers,imported.placement.id});
    source.save();target.save();source.close();target.close();
    source.open(source_path);target.open(target_path);
    require(Repository(source_path).region(work.id).features.size()==work.features.size(),"Reabertura perdeu o recorte");
    require(Repository(target_path).region(imported.region.id).features[0].entity_id.empty(),"Reabertura perdeu a decisão de vínculo");
    for (const auto &path:{source_path,target_path}) {
      persistence::SqliteDatabase db(persistence::ProjectDatabaseRepository::database_path(path));
      require(db.query_text("PRAGMA integrity_check")=="ok","Integridade SQLite falhou");
      auto q=db.prepare("PRAGMA foreign_key_check");require(!q.step(),"Chaves estrangeiras inválidas");
    }
    checkpoint("salvar, reabrir, integridade e chaves estrangeiras dos dois Projetos");
    std::ofstream(root/"PRONTA")<<"CART-AUT-01\n";
    std::cout<<"DEMO "<<root<<'\n';return 0;
  } catch (const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}
}

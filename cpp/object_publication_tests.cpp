#include "publication_service.hpp"
#include "object_composite_pilot.hpp"
#include "inde/application/text_semantic_service.hpp"
#include "inde/persistence/document_snapshot.hpp"
#include <algorithm>
#include <fstream>
#include <glib.h>
#include <iostream>
using namespace inde;
using namespace inde::publication;
using Session=objects::pilot::Session;
namespace fs=std::filesystem;
void check(bool ok,const char *message){if(!ok)throw std::runtime_error(message);}
std::string read(const fs::path &path){std::ifstream in(path,std::ios::binary);return {std::istreambuf_iterator<char>(in),{}};}
void write(const fs::path &path,const std::string &value){std::ofstream out(path);out<<value;check(bool(out),"Fixture não gravada");}
V view(Session &s){return s.request(O{{"op","view"}}).at("state");}
V op(Session &s,const std::string &name,O args={}){
  args["op"]=name;args["expected"]=view(s).at("revision");auto result=s.request(args);
  if(!result.at("accepted").as_boolean())throw std::runtime_error(name+": "+result.at("error").as_string());
  return result.at("state");
}
template<class F>void refuses(F fn){bool refused=false;try{fn();}catch(const std::exception &){refused=true;}check(refused,"Fonte indevida aceita");}
int main(int argc,char **argv){try{
  if(argc==3 && std::string(argv[1])=="--reabrir") {
    application::ProjectService source;source.open(argv[2]);Service publication(source);
    const auto site=publication.sites().front();
    const auto prepared=publication.prepare_catalog(site.id,site.revision);
    write(fs::path(argv[2]).parent_path()/"catalogo-transportado.json",prepared.payload);
    std::cout<<"PASS preparação após transporte em arquivo único e reabertura\n";return 0;
  }
  check(argc==2,"Informe pasta nova para a fixture");const fs::path root=argv[1];
  check(!fs::exists(root),"A pasta da fixture precisa ser nova");fs::create_directories(root);
  g_setenv("XDG_CONFIG_HOME",(root/"perfil").c_str(),true);
  application::ProjectService source;source.create(root/"Objetos.inde","Publicação composta fictícia");
  auto work=source.start_work("O farol de objetos","","Universo fictício");
  work.synopsis="Uma cena fictícia reúne texto, tabela, figura e matemática na mesma leitura.";source.update_work(work);
  const auto structure=source.structures().active_editorial(work.id);check(bool(structure),"Estrutura ausente");
  const auto node=source.create_structural_node(work.id,{},project::StructuralNodeType::Chapter,"A folha do farol");
  const auto types=source.narrative().entity_types();
  const auto type=std::find_if(types.begin(),types.end(),[](const auto &t){return t.key=="character";});
  check(type!=types.end(),"Tipo personagem ausente");
  const auto person=source.narrative().create_entity(type->id,"Lia","Guardiã fictícia do farol.");
  static_cast<void>(source.narrative().add_entity_to_work(person.id,work.id));
  auto doc=source.writing().create_document(node.title,node.id);
  doc.content="Abertura ágil 🙂.\n\n— Seguimos — disse Lia.\n\nSEGREDO-TEXTO-RETIRADO\n\nFecho selecionável.";
  doc.paragraphs=project::identify_paragraphs(doc.content);
  doc.formatting={{project::DocumentTextStyle::Bold,0,8,{}}};
  doc.anchors.push_back({project::new_uuid(),"Cena do farol",0,project::utf8_character_count(doc.content)});
  const std::string speech="— Seguimos — disse Lia.";
  const auto start=static_cast<std::size_t>(g_utf8_strlen(doc.content.data(),static_cast<gssize>(doc.content.find(speech))));
  doc=application::TextSemanticService::create(doc,*project::find_annotation_type(project::builtin_annotation_types(),"inde.semantic.dialogue",1),
        start,start+project::utf8_character_count(speech),{{"speaker",{project::SemanticFieldKind::Entity,{person.id}}}});
  doc=source.writing().update_document(doc);source.save();
  const auto owner=source.current()->manifest().project_id;
  const auto workspace=root/"Objetos.inde/documents/composed"/doc.id;
  fs::create_directories(workspace.parent_path());fs::permissions(workspace.parent_path(),fs::perms::owner_all);
  Service publication(source);Site site;site.name="Biblioteca de objetos";site.author="Autoria fictícia";
  site.description="Conferência local de publicação composta.";site.base_path="/biblioteca";site=publication.create_site(site);
  Edition edition;edition.site_id=site.id;edition.title="Leitura composta";edition.slug="farol-objetos";
  edition.work_id=work.id;edition.structure_id=structure->id;edition.entities={person.id};edition.choices[node.id]={true,{doc.id}};
  edition=publication.create_edition(edition);site=publication.update_catalog(site.id,site.revision,{edition.id});
  const std::string png="iVBORw0KGgoAAAANSUhEUgAAAAIAAAACCAYAAABytg0kAAAAEUlEQVR4nGNwaDjwH4QZYAwAVPQJ/Q4itk8AAAAASUVORK5CYII=";
  {
    Session session(workspace,owner,doc,objects::pilot::DocumentBinding::Live);
    op(session,"set_context",{{"context","structure"}});
    auto state=view(session);
    const auto before=state.at("text_groups").as_array().back().at("occurrences").as_array().front().as_string();
    state=op(session,"create_table_sized",{{"before",before},{"title","Rota & <destino>"},{"header",true},{"rows",3},{"columns",2}});
    const auto table=state.at("selection").as_string();
    const auto first_table=state.at("tables").as_array().front();
    const auto rows=first_table.at("row_ids").as_array();
    op(session,"set_context",{{"context","text"}});
    for(const auto &cell:first_table.at("cells").as_array()) {
      const auto value=cell.at("row").as_string()==rows.back().as_string()?"SEGREDO-CELULA-RETIRADA":cell.at("row").as_string()==rows.front().as_string()?"Cabeçalho":"Valor <seguro>";
      op(session,"edit_cell",{{"id",table},{"cell",cell.at("id")},{"text",value}});
    }
    op(session,"set_context",{{"context","structure"}});
    op(session,"remove_table_axis",{{"id",table},{"axis","row"},{"axis_id",rows.back()}});
    state=op(session,"import",{{"before",""},{"data",png},{"caption","Figura & horizonte"},{"alt","Um horizonte fictício"},{"decorative",false}});
    const auto image=state.at("selection").as_string();
    state=op(session,"import",{{"before",""},{"data",png},{"caption","SEGREDO-FIGURA-RETIRADA"},{"alt",""},{"decorative",true}});
    op(session,"remove",{{"id",state.at("selection")}});
    state=op(session,"create_equation",{{"before",before},{"source","\\frac{a}{b}+x^2"},{"mode","block"},{"label","Distância do farol"}});
    const auto equation=state.at("selection").as_string();
    state=op(session,"create_formula",{{"before",""},{"name","Distancia"},{"source","declara trecho = 21\nresultado trecho * 2"},
        {"table",""},{"cell",""},{"prefix",""},{"suffix",""}});
    const auto formula=state.at("selection").as_string();
    op(session,"set_context",{{"context","text"}});
    const auto formula_object=view(session).at("formula_uses").as_array().front().at("object");
    const A runs{O{{"kind","text"},{"text","Distância: "}},
                 O{{"kind","result"},{"formula",formula_object}},
                 O{{"kind","text"},{"text"," milhas."}}};
    op(session,"edit_formula_text",{{"target",formula},{"runs",runs}});
    op(session,"set_context",{{"context","structure"}});
    const auto cell=std::find_if(first_table.at("cells").as_array().begin(),first_table.at("cells").as_array().end(),[&](const auto &c){return c.at("row").as_string()==rows[1].as_string();});
    check(cell!=first_table.at("cells").as_array().end(),"Célula ativa ausente");
    op(session,"create_formula",{{"before",""},{"name","ValorCelula"},{"source","resultado 7"},
        {"table",table},{"cell",cell->at("id")},{"prefix",""},{"suffix",""}});
    state=view(session);
    const auto secret=std::find_if(state.at("paragraphs").as_array().begin(),state.at("paragraphs").as_array().end(),[](const auto &p){return p.at("text").as_string()=="SEGREDO-TEXTO-RETIRADO";});
    check(secret!=state.at("paragraphs").as_array().end(),"Parágrafo privado ausente");
    op(session,"remove",{{"id",secret->at("id")}});
    op(session,"set_context",{{"context","composition"}});
    op(session,"arrange_objects",{{"id",image},{"other",table},{"side","left"},{"first",.35},{"second",.65},{"gap",24}});
    op(session,"set_presentation",{{"id",equation},{"width",80},{"horizontal","center"},{"text_align","center"},{"vertical","start"}});
    refuses([&]{publication.prepare(edition.id,site.revision,edition.revision);});
    op(session,"save");
    const auto document_before=hash(persistence::encode_document_snapshot(*source.writing().document(doc.id)));
    const auto composition_before=hash(read(workspace/"obj01-piloto.sqlite3"));
    auto prepared=publication.prepare(edition.id,site.revision,edition.revision);
    check(publication.is_current(prepared),"Preparação composta desatualizada");
    write(root/"edicao.json",prepared.payload);
    const auto catalog=publication.prepare_catalog(site.id,site.revision);write(root/"catalogo.json",catalog.payload);
    check(document_before==hash(persistence::encode_document_snapshot(*source.writing().document(doc.id))) && composition_before==hash(read(workspace/"obj01-piloto.sqlite3")),"Captura alterou proprietário ou composição");
    refuses([&]{static_cast<void>(Session::publication_snapshot(workspace,project::new_uuid(),doc));});
    op(session,"set_context",{{"context","text"}});
    op(session,"edit_equation",{{"id",equation},{"source","x^3"},{"mode","block"},{"label","Distância do farol"}});
    check(!publication.is_current(prepared),"Mudança não confirmada não invalidou preparação");
    op(session,"save");check(!publication.is_current(prepared),"Mudança de objeto salvo não invalidou preparação");
    auto next=publication.prepare(edition.id,site.revision,edition.revision);check(next.source_hash!=prepared.source_hash,"Hash de fonte ignorou objetos");
    op(session,"undo");op(session,"save");
    check(publication.is_current(prepared),"Desfazer não restaurou projeção preparada");
  }
  source.close();source.open(root/"Objetos.inde");
  check(publication.site(site.id).catalog==std::vector<std::string>{edition.id},"Reabertura perdeu catálogo");
  auto reopened=publication.prepare_catalog(site.id,site.revision);
  check(reopened.payload.find("inde.web.objects")!=std::string::npos,"Reabertura perdeu projeção");
  write(root/"catalogo-reaberto.json",reopened.payload);
  write(root/"fixture.json",persistence::json::serialize(O{{"passed",true},{"project","Objetos.inde"},{"document",doc.id},{"edition",edition.id},{"site",site.id}}));
  std::cout<<"PASS publicação composta: captura, salvamento, proveniência, objetos, privacidade, undo e reabertura\n";return 0;
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}}

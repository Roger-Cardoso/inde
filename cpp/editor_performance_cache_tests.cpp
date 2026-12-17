#include "inde/application/project_service.hpp"
#include "inde/project/document_paragraphs.hpp"
#include "object_composite_pilot.hpp"
#include <sqlite3.h>
#include <glib.h>
#include <filesystem>
#include <fstream>
#include <iostream>
using V=inde::persistence::json::Value;
using Session=inde::objects::pilot::Session;
void require(bool ok,const char *message){if(!ok)throw std::runtime_error(message);}
V view(Session &s){return s.request(V::Object{{"op","view"}}).at("state");}
V request(Session &s,const std::string &op,V::Object args={}){
  args["op"]=op;args["expected"]=view(s).at("revision");return s.request(args);
}
void sql(const std::filesystem::path &file,const std::string &text){
  sqlite3 *db{};require(sqlite3_open(file.c_str(),&db)==SQLITE_OK,"Abrir banco sintético");
  const auto result=sqlite3_exec(db,text.c_str(),nullptr,nullptr,nullptr);sqlite3_close(db);
  require(result==SQLITE_OK,"Injetar falha sintética");
}
int main(){try{
  char pattern[]="/tmp/inde-editor-cache-XXXXXX";auto *folder=mkdtemp(pattern);require(folder,"Pasta temporária");
  const std::filesystem::path root=folder;setenv("XDG_CONFIG_HOME",(root/"profile").c_str(),1);
  inde::application::ProjectService service;service.create(root/"Fonte.inde","Teste sintético de caches");
  auto d=service.writing().create_document("Dados fictícios");d.content="Primeiro parágrafo.\nSegundo parágrafo.";
  d.paragraphs=inde::project::identify_paragraphs(d.content);d=service.writing().update_document(d);
  const auto project=service.current()->manifest().project_id;
  for(const std::string fault:{"saved-hash","working-hash","working-json","frozen-source","generation","blob"}) {
    const auto work=root/fault;Session session(work,project,d,inde::objects::pilot::DocumentBinding::Live);
    if(fault=="blob") {
      auto r=request(session,"import",{{"before",view(session).at("paragraphs").as_array().front().at("id")},
        {"data","iVBORw0KGgoAAAANSUhEUgAAAAIAAAACCAYAAABytg0kAAAAEUlEQVR4nGNwaDjwH4QZYAwAVPQJ/Q4itk8AAAAASUVORK5CYII="},{"caption","Fictício"},{"alt",""},{"decorative",true}});
      require(r.at("accepted").as_boolean(),"Preparar figura do teste");
    }
    // Exercise both database reads repeatedly before injecting an external
    // change. A cache must never convert stale receipts into permission to write.
    for(int i=0;i<4;++i)require(request(session,"set_context",{{"context",i%2?"structure":"text"}}).at("accepted").as_boolean(),"Aquecer caches");
    const auto before=view(session).at("revision").as_integer();
    const auto db=work/"obj01-piloto.sqlite3";
    if(fault=="saved-hash")sql(db,"UPDATE saved SET snapshot=snapshot||' '");
    else if(fault=="working-hash")sql(db,"UPDATE working SET snapshot=snapshot||' '");
    else if(fault=="working-json") {
      auto *hash=g_compute_checksum_for_string(G_CHECKSUM_SHA256,"{}",2);
      sql(db,"UPDATE working SET snapshot='{}',sha256='"+std::string(hash)+"'");g_free(hash);
    }else if(fault=="frozen-source")std::ofstream(work/"origem-documento.json",std::ios::app)<<' ';
    else if(fault=="generation")sql(db,"UPDATE working SET generation=generation+1");
    else sql(db,"UPDATE blobs SET data=x'00'");
    const auto result=request(session,"set_context",{{"context","text"}});
    require(!result.at("accepted").as_boolean(),"Cache aceitou estado externo adulterado");
    require(!result.at("error").as_string().empty(),"Recusa sem diagnóstico");
    require(view(session).at("revision").as_integer()==before,"Recusa mudou a revisão do editor");
    std::cout<<"PASS warmed-cache "<<fault<<'\n';
  }
  std::cout<<"PASS 6 warmed-cache corruption cases "<<root<<'\n';return 0;
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}}

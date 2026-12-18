#include "inde/application/project_service.hpp"
#include "inde/application/narrative_sections.hpp"
#include "inde/project/document_paragraphs.hpp"
#include "inde/persistence/json.hpp"
#include "project_file_transport.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
int main(int argc,char **argv) {try {
  if(argc!=3)throw std::runtime_error("Informe pasta nova e quantidade de parágrafos");
  const std::filesystem::path root=argv[1];const auto count=std::stoul(argv[2]);
  if(count<30 || count>10000 || std::filesystem::exists(root))throw std::runtime_error("Fixture inválida");
  std::filesystem::create_directories(root);
  inde::application::ProjectService service;service.create(root/"fonte.inde","Performance — dados fictícios");
  auto d=service.writing().create_document("Manuscrito de performance");
  for(std::size_t i=0;i<count;++i) {
    if(i)d.content+='\n';
    if(i%13!=7)d.content+=std::string("Parágrafo ")+std::to_string(i)+". A escritora observa a cidade. O texto conserva contexto, identidade e intenção. Uma cena continua depois da outra; nenhuma palavra deve desaparecer durante a revisão.";
  }
  d.paragraphs=inde::project::identify_paragraphs(d.content);
  const auto rows=d.paragraphs.rows;
  for(std::size_t i=0;i<count;i+=25) {
    d=inde::application::create_narrative_section(d,"Cena "+std::to_string(i/25),{},rows[i].start,rows[std::min(count-1,i+24)].end,
      {{{true,"Lia"},{true,"Noite"},{true,"Varanda"}}});
    const auto parent=d.semantics.annotations.back().id;
    if(i+15<count)d=inde::application::create_narrative_section(d,"Lembrança "+std::to_string(i/25),parent,rows[i+10].start,rows[i+15].end,{{{false,""},{true,"Ontem"},{false,""}}});
  }
  d=service.writing().update_document(d);
  auto notes=service.writing().create_document("Notas de performance");notes.content="Notas de teste.\nEste documento é fictício.\nVolte ao manuscrito para conferir a posição de leitura.";
  notes.paragraphs=inde::project::identify_paragraphs(notes.content);notes=service.writing().update_document(notes);
  service.save();service.close();
  inde::project_file::pack_directory(root/"fonte.inde",root/"Projeto.inde",inde::project_file::TransportProfile::Blocks);
  using V=inde::persistence::json::Value;V::Array paragraphs;
  for(const auto &p:rows)paragraphs.emplace_back(V::Object{{"id",p.id},{"start",static_cast<std::int64_t>(p.start)},{"end",static_cast<std::int64_t>(p.end)}});
  std::ofstream(root/"fixture.json")<<inde::persistence::json::serialize(V::Object{{"document",d.id},{"count",static_cast<std::int64_t>(count)},{"paragraphs",paragraphs}})<<'\n';
  std::cout<<root/"Projeto.inde"<<'\n';return 0;
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}}

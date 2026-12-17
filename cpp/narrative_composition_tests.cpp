#include "inde/application/narrative_sections.hpp"
#include "inde/experimental/text_blocks.hpp"
#include "inde/project/manifest.hpp"
#include "inde/project/document_paragraphs.hpp"
#include <iostream>
#include <stdexcept>
using namespace inde;
int main() try {
  project::Document d;d.id=project::new_uuid();d.title="Recorte hierárquico";
  d.created_at=d.updated_at=project::utc_now();d.content="Dentro.\nDepois.";
  d.paragraphs=project::identify_paragraphs(d.content);
  d=application::create_narrative_section(d,"Pai",{},0,15,{});
  const auto parent=d.semantics.annotations.back().id;
  d=application::create_narrative_section(d,"Filha",parent,0,7,{});
  const auto original=d;
  for(const auto end:{7U,15U}) {
    experimental::TextBlocksLab lab;
    const auto block=lab.import_document(d,0,end);lab.place(block);
    const auto output=experimental::materialize(lab,lab.project({}),"Saída independente");
    project::validate(output.document);
    if(output.document.semantics.annotations.size()!=2)throw std::runtime_error("Perdeu ancestralidade");
    const auto &annotations=output.document.semantics.annotations;
    const auto &child=annotations[0].fields.at("name").values.front()=="Filha"?annotations[0]:annotations[1];
    const auto &root=annotations[0].id==child.id?annotations[1]:annotations[0];
    if(child.fields.at("parent").values.front()!=root.id || root.id==parent)
      throw std::runtime_error("Identidade superior não remapeada");
    if(output.document.content!=d.content.substr(0,end))throw std::runtime_error("Texto alterado");
    if(d.content!=original.content || d.semantics.annotations[0].id!=parent)
      throw std::runtime_error("Origem modificada");
    std::cout<<"Recorte "<<end<<": hierarquia, identidades, conteúdo e origem conferidos\n";
  }
  return 0;
} catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}

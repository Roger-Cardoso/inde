#include "inde/application/project_service.hpp"
#include "inde/application/text_semantic_service.hpp"
#include "inde/application/narrative_sections.hpp"
#include "inde/project/document_paragraphs.hpp"
#include "inde/project/semantic_editor.hpp"
#include "project_file_transport.hpp"
#include <filesystem>
#include <iostream>
#include <algorithm>
using namespace inde;
int main(int argc,char **argv){try{
  if(argc!=2)throw std::runtime_error("Informe uma pasta nova para a demonstração");
  const std::filesystem::path root=argv[1];
  if(std::filesystem::exists(root))throw std::runtime_error("A pasta já existe");
  std::filesystem::create_directories(root);
  application::ProjectService service;service.create(root/"fonte.inde","Oficina de marcações — demonstração fictícia");
  const auto types=service.narrative().entity_types();
  const auto character=std::find_if(types.begin(),types.end(),[](const auto &t){return t.key=="character";});
  const auto lia=service.narrative().create_entity(character->id,"Lia","Guardiã da casa, personagem fictícia");
  const auto raul=service.narrative().create_entity(character->id,"Raul","Visitante, personagem fictício");
  project::EntityAlias name;name.kind="nickname";name.entity_id=lia.id;name.name="A Guardiã";
  const auto guard=service.worldbuilding().save_alias(name);
  name.entity_id=raul.id;name.name="O Visitante";const auto visitor=service.worldbuilding().save_alias(name);
  auto d=service.writing().create_document("Conversa — marcações");
  d.content="— Quem bateu?\n— Fui eu.\nMara abriu a porta.\nO vento atravessou o corredor.";
  d.paragraphs=project::identify_paragraphs(d.content);d=service.writing().update_document(d);
  const auto definitions=service.writing().semantic_types();
  const auto *dialogue=project::latest_annotation_type(definitions,"inde.semantic.dialogue");
  using K=project::SemanticFieldKind;
  d=application::TextSemanticService::create(d,*dialogue,0,13,{{"speaker",{K::Entity,{lia.id}}},{"acts",{K::Enum,{"question"}}}});
  const auto first=d.semantics.annotations.back().id;
  project::set_semantic_entity_names(d.semantics.annotations.back(),{{"speaker",lia.id,guard.id,guard.name}});
  d=application::TextSemanticService::create(d,*dialogue,14,23,{{"speaker",{K::Entity,{raul.id}}},{"interaction",{K::Enum,{"response"}}}});
  const auto second=d.semantics.annotations.back().id;
  project::set_semantic_entity_names(d.semantics.annotations.back(),{{"speaker",raul.id,visitor.id,visitor.name}});
  d=application::TextSemanticService::relate(d,second,first,"inde.semantic.response-to");
  d=application::create_narrative_section(d,"Conversa na varanda","",0,project::utf8_character_count(d.content),
    {{{true,"Lia"},{true,"Noite anterior"},{true,"Varanda"}}});
  d=service.writing().update_document(d);
  auto guide=service.writing().create_document("Como experimentar as marcações");
  guide.content="No documento Conversa — marcações, passe o ponteiro nas duas falas: os nomes escolhidos, as identidades e a conexão já estão presentes.\nSelecione Mara e clique com o botão direito: Novo elemento cria uma ficha com esse trecho vinculado.\nSelecione qualquer trecho e use Ctrl+M. Voltar permite escolher outro tipo.\nNo clique direito, Marcações neste trecho abre o detalhe e Editar campos. Escolha um pseudônimo ou adicione outro ali mesmo.\nA lista Respondendo a conecta uma fala a outra. Salvar, Desfazer e Refazer conservam a prosa e a direção da conexão.\nPseudônimos são cadastros da ficha: cancelar uma marcação não apaga um pseudônimo que você adicionou explicitamente.";
  guide.paragraphs=project::identify_paragraphs(guide.content);guide=service.writing().update_document(guide);
  service.save();service.close();
  project_file::pack_directory(root/"fonte.inde",root/"DEMONSTRACAO.inde",project_file::TransportProfile::Blocks);
  std::cout<<(root/"DEMONSTRACAO.inde")<<'\n';return 0;
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}}

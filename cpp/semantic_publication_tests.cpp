#include "inde/application/text_semantic_service.hpp"
#include "inde/application/narrative_sections.hpp"
#include "publication_service.hpp"
#include <fstream>
#include <glib.h>
#include <iostream>
using namespace inde;
using namespace inde::publication;
namespace fs = std::filesystem;
void save(const fs::path &p, const V &v) {
  std::ofstream(p) << persistence::json::serialize(v, true);
}
int main(int argc, char **argv) {
  try {
    if (argc != 2)
      throw std::runtime_error("Use pasta nova");
    const fs::path root = argv[1];
    if (fs::exists(root))
      throw std::runtime_error("Pasta existente");
    fs::create_directories(root);
    setenv("XDG_CONFIG_HOME", (root / "perfil").c_str(), 1);
    application::ProjectService source;
    source.create(root / "Semantica.inde", "Leitura semântica fictícia");
    auto work = source.start_work("As vozes do farol", "", "Universo fictício");
    work.synopsis =
        "Uma conversa e um lugar escolhidos para leitura semântica.";
    source.update_work(work);
    auto node = source.create_structural_node(
        work.id, {}, project::StructuralNodeType::Chapter, "A visita");
    const auto types = source.narrative().entity_types();
    const auto create = [&](const std::string &type, const std::string &name,
                            const std::string &summary) {
      const auto t = std::find_if(types.begin(), types.end(),
                                  [&](const auto &v) { return v.key == type; });
      if (t == types.end())
        throw std::runtime_error(type);
      auto e = source.narrative().create_entity(t->id, name, summary);
      static_cast<void>(source.narrative().add_entity_to_work(e.id, work.id));
      return e;
    };
    auto lia =
             create("character", "Lia", "Guardiã que observa as luzes do mar."),
         caio = create("character", "Caio", "Visitante do farol."),
         farol =
             create("location", "Farol", "Torre de pedra na margem fictícia.");
    auto doc = source.writing().create_document(node.title, node.id);
    doc.content = "Lia chegou ao Farol.\n\n— Você viu a luz? — perguntou "
                  "Lia.\n\n— Vi, pela janela — respondeu Caio.\n\nTalvez a "
                  "maré traga respostas, pensou Lia.\n\nO Farol tinha paredes "
                  "de pedra.\n\nLia imaginou o mar.\n\n";
    for (int i = 0; i < 24; ++i)
      doc.content += "A luz varreu o mar e desenhou caminhos na água.\n\n";
    doc = source.writing().update_document(doc);
    using K = project::SemanticFieldKind;
    using F = project::SemanticFieldValue;
    using Fields = std::map<std::string, F>;
    const auto mark = [&](const std::string &kind, const std::string &part,
                          Fields fields) {
      const auto at = doc.content.find(part);
      if (at == std::string::npos)
        throw std::runtime_error(part);
      const auto start = static_cast<std::size_t>(
          g_utf8_strlen(doc.content.data(), static_cast<gssize>(at)));
      doc = application::TextSemanticService::create(
          doc,
          *project::find_annotation_type(project::builtin_annotation_types(),
                                         kind, 1),
          start, start + project::utf8_character_count(part), fields);
      return doc.semantics.annotations.back().id;
    };
    doc = application::TextSemanticService::create_document_perspective(
        doc, {{"person", {K::Enum, {"third_person"}}},
              {"focalization", {K::Enum, {"internal"}}},
              {"viewpoint", {K::Entity, {lia.id}}},
              {"note", {K::Text, {"SEGREDO-POV"}}}});
    const auto question =
        mark("inde.semantic.dialogue", "— Você viu a luz? — perguntou Lia.",
             {{"speaker", {K::Entity, {lia.id}}},
              {"addressees", {K::Entity, {caio.id}}},
              {"medium", {K::Enum, {"spoken"}}},
              {"acts", {K::Enum, {"question"}}},
              {"interaction", {K::Enum, {"initiative"}}}});
    const auto answer =
        mark("inde.semantic.dialogue", "— Vi, pela janela — respondeu Caio.",
             {{"speaker", {K::Entity, {caio.id}}},
              {"interaction", {K::Enum, {"response"}}}});
    mark("inde.semantic.thought", "Talvez a maré traga respostas, pensou Lia.",
         {{"thinker", {K::Entity, {lia.id}}},
          {"form", {K::Enum, {"internal_monologue"}}},
          {"kinds", {K::Enum, {"reflection"}}}});
    const auto description =
        mark("inde.semantic.description", "O Farol tinha paredes de pedra.",
             {{"targets", {K::Entity, {farol.id}}},
              {"aspects", {K::Enum, {"architecture", "appearance"}}}});
    mark("inde.semantic.entity-mention", "Farol",
         {{"target", {K::Entity, {farol.id}}},
          {"note", {K::Text, {"SEGREDO-ENTIDADE"}}}});
    mark("inde.semantic.narration", "Lia chegou ao Farol.",
         {{"kind", {K::Enum, {"action"}}}});
    const auto local =
        mark("inde.semantic.perspective", "— Vi, pela janela — respondeu Caio.",
             {{"person", {K::Enum, {"first_person"}}},
              {"focalization", {K::Enum, {"internal"}}},
              {"viewpoint", {K::Entity, {caio.id}}}});
    mark("inde.semantic.perspective", "Lia imaginou o mar.",
         {{"person", {K::Enum, {"third_person"}}},
          {"focalization", {K::Enum, {"external"}}}});
    mark("inde.semantic.perspective",
         "Talvez a maré traga respostas, pensou Lia.",
         {{"person", {K::Enum, {"third_person"}}},
          {"focalization", {K::Enum, {"variable"}}},
          {"viewpoint", {K::Entity, {lia.id, caio.id}}}});
    mark("inde.semantic.perspective", "— Vi, pela janela — respondeu Caio.",
         {{"person", {K::Enum, {"third_person"}}},
          {"focalization", {K::Enum, {"internal"}}},
          {"viewpoint", {K::Entity, {lia.id}}}});
    mark("inde.semantic.marked-passage", "Lia imaginou o mar.",
         {{"category", {K::Enum, {"foreshadowing"}}},
          {"note", {K::Text, {"SEGREDO-PISTA"}}}});
    mark("inde.editor.comment", "Lia chegou ao Farol.",
         {{"note", {K::Text, {"SEGREDO-COMENTARIO"}}}});
    mark("inde.semantic.temporal-context", "Lia imaginou o mar.",
         {{"exception", {K::Enum, {"memory"}}},
          {"note", {K::Text, {"SEGREDO-TEMPO"}}}});
    doc = application::TextSemanticService::relate(doc, answer, question,
                                                   "inde.semantic.response-to");
    doc = application::TextSemanticService::relate(doc, description, question,
                                                   "inde.semantic.reference");
    doc = application::TextSemanticService::relate(doc, description, answer,
                                                   "inde.semantic.callback");
    doc=application::create_narrative_section(doc,"SEGREDO-NOME-SECAO",{},0,project::utf8_character_count(doc.content),
        {{{true,"SEGREDO-POV-SECAO"},{true,"SEGREDO-TEMPO-SECAO"},{true,"SEGREDO-LUGAR-SECAO"}}});
    const auto section=doc.semantics.annotations.back().id;
    const auto end=project::utf8_character_count(doc.content);
    doc=application::create_narrative_section(doc,"SEGREDO-SECAO-VAZIA",section,end,end,{});
    doc=application::create_narrative_section(doc,"SEGREDO-SECAO-RETIRADA",section,0,0,{});
    doc=application::remove_narrative_section(doc,doc.semantics.annotations.back().id,false);
    doc = source.writing().update_document(doc);
    source.save();
    Service service(source);
    Site site;
    site.name = "Biblioteca semântica";
    site.author = "Autoria fictícia";
    site.description = "Leitura assistida por declarações autorais.";
    site.base_path = "/biblioteca";
    site = service.create_site(site);
    Edition edition;
    edition.site_id = site.id;
    edition.work_id = work.id;
    edition.title = "Leitura semântica";
    edition.slug = "vozes";
    edition.structure_id = source.structures().active_editorial(work.id)->id;
    edition.choices[node.id] = {true, {doc.id}};
    edition.entities = {lia.id, caio.id, farol.id};
    edition = service.create_edition(edition);
    site = service.update_catalog(site.id, site.revision, {edition.id});
    save(root / "catalogo.json",
         persistence::json::parse(
             service.prepare_catalog(site.id, site.revision).payload));
    source.close();
    source.open(root / "Semantica.inde");
    save(root / "reaberto.json",
         persistence::json::parse(
             service.prepare_catalog(site.id, site.revision).payload));
    save(root / "ids.json", O{{"question", question},
                              {"answer", answer},
                              {"description", description},
                              {"local_pov", local},
                              {"lia", lia.id},
                              {"caio", caio.id},
                              {"farol", farol.id},
                              {"doc", doc.id},
                              {"project", (root / "Semantica.inde").string()}});
    std::cout << "Semântica criada no serviço real, salva e reaberta\n";
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

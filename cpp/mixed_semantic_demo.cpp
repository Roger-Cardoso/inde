#include "comic_service.hpp"
#include "inde/application/text_semantic_service.hpp"
#include <cairo.h>
#include <fstream>
#include <glib.h>
#include <iostream>
namespace fs = std::filesystem;
using namespace inde;
using namespace inde::publication;
void require(bool condition, const std::string &message) {
  if (!condition)
    throw std::runtime_error(message);
}
void write(const fs::path &path, const V &value) {
  std::ofstream stream(path);
  stream << persistence::json::serialize(value, true);
  require(bool(stream), "Falha ao gravar " + path.string());
}
comic::Asset illustration(int scene) {
  auto *surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 960, 600);
  auto *c = cairo_create(surface);
  auto *sky = cairo_pattern_create_linear(0, 0, 0, 600);
  cairo_pattern_add_color_stop_rgb(sky, 0, .05, .10, .19);
  cairo_pattern_add_color_stop_rgb(sky, 1, .18, .34, .39);
  cairo_set_source(c, sky);
  cairo_paint(c);
  cairo_pattern_destroy(sky);
  cairo_set_source_rgb(c, .84, .88, .70);
  cairo_arc(c, 115, 95, 28, 0, 6.283185);
  cairo_fill(c);
  cairo_set_source_rgb(c, .035, .12, .20);
  cairo_rectangle(c, 0, 355, 960, 245);
  cairo_fill(c);
  cairo_set_source_rgba(c, .54, .78, .79, .3);
  cairo_set_line_width(c, 3);
  for (int n = 0; n < 6; ++n) {
    cairo_move_to(c, 0, 390 + n * 30);
    cairo_curve_to(c, 250, 375 + n * 30, 650, 415 + n * 30, 960, 390 + n * 30);
    cairo_stroke(c);
  }
  cairo_set_source_rgb(c, .16, .22, .25);
  cairo_move_to(c, 450, 500);
  cairo_line_to(c, 650, 330);
  cairo_line_to(c, 960, 390);
  cairo_line_to(c, 960, 600);
  cairo_line_to(c, 400, 600);
  cairo_close_path(c);
  cairo_fill(c);
  cairo_set_source_rgb(c, .75, .77, .69);
  cairo_move_to(c, 665, 450);
  cairo_line_to(c, 700, 180);
  cairo_line_to(c, 755, 180);
  cairo_line_to(c, 790, 450);
  cairo_close_path(c);
  cairo_fill(c);
  cairo_set_source_rgb(c, .25, .34, .36);
  cairo_rectangle(c, 684, 155, 89, 45);
  cairo_fill(c);
  cairo_move_to(c, 675, 155);
  cairo_line_to(c, 728, 115);
  cairo_line_to(c, 782, 155);
  cairo_close_path(c);
  cairo_fill(c);
  cairo_set_source_rgb(c, .035, .08, .11);
  cairo_rectangle(c, 711, 390, 32, 60);
  cairo_fill(c);
  if (scene == 2) {
    cairo_set_source_rgba(c, 1, .85, .40, .28);
    cairo_move_to(c, 730, 175);
    cairo_line_to(c, 0, 65);
    cairo_line_to(c, 0, 285);
    cairo_close_path(c);
    cairo_fill(c);
    cairo_set_source_rgb(c, 1, .86, .47);
  } else
    cairo_set_source_rgb(c, .30, .39, .39);
  cairo_rectangle(c, 698, 167, 60, 18);
  cairo_fill(c);
  const auto person = [&](double x, double y, double r, double g, double b) {
    cairo_set_source_rgb(c, .9, .74, .57);
    cairo_arc(c, x, y, 12, 0, 6.283185);
    cairo_fill(c);
    cairo_set_source_rgb(c, r, g, b);
    cairo_rectangle(c, x - 14, y + 13, 28, 44);
    cairo_fill(c);
    cairo_set_source_rgb(c, .04, .07, .11);
    cairo_rectangle(c, x - 13, y + 57, 9, 31);
    cairo_rectangle(c, x + 4, y + 57, 9, 31);
    cairo_fill(c);
  };
  person(590, 442, .82, .38, .23);
  person(640, 453, .26, .60, .64);
  if (scene >= 1) {
    cairo_set_source_rgb(c, 1, .80, .28);
    cairo_rectangle(c, 610, 470, 14, 20);
    cairo_fill(c);
  }
  cairo_destroy(c);
  std::string bytes;
  const auto status = cairo_surface_write_to_png_stream(
      surface,
      +[](void *p, const unsigned char *data, unsigned int length) {
        static_cast<std::string *>(p)->append(
            reinterpret_cast<const char *>(data), length);
        return CAIRO_STATUS_SUCCESS;
      },
      &bytes);
  cairo_surface_destroy(surface);
  require(status == CAIRO_STATUS_SUCCESS, "Falha na ilustração");
  comic::Asset asset;
  asset.id = project::new_uuid();
  asset.name = "farol-" + std::to_string(scene + 1) + ".png";
  asset.mime = "image/png";
  auto *encoded = g_base64_encode(
      reinterpret_cast<const guchar *>(bytes.data()), bytes.size());
  asset.data = encoded;
  g_free(encoded);
  return asset;
}
void check_and_capture(application::ProjectService &source,
                       const fs::path &out) {
  Service pub(source);
  comic::Service comics(pub);
  const auto sites = pub.sites();
  const auto editions = pub.editions(sites.at(0).id);
  const auto books = comics.books();
  require(source.catalog().works.size() == 1 && sites.size() == 1 &&
              editions.size() == 1 && books.size() == 1,
          "A amostra deve conter uma Obra, uma Edição e um comic");
  const auto &work = source.catalog().works.front();
  const auto &site = sites.front();
  const auto &e = editions.front();
  const auto &book = books.front();
  require(e.work_id == work.id && book.work_id == work.id,
          "Novel e comic não pertencem à mesma Obra");
  require(site.catalog == std::vector<std::string>{e.id} &&
              site.comics == std::vector<std::string>{book.id},
          "Catálogo não selecionou ambas as mídias");
  const auto docs = source.writing().documents();
  require(docs.size() == 1 && docs.front().semantics.annotations.size() == 8 &&
              docs.front().semantics.relations.size() == 1,
          "Semântica da novel incompleta");
  require(book.panels.size() == 3 && book.assets.size() == 3,
          "Comic incompleto");
  require(site.destination == "local" && site.repository.empty() &&
              site.community.api.empty(),
          "A amostra não deve ter destino remoto ou serviço real");
  const auto prepared = pub.prepare_catalog(site.id, site.revision);
  require(pub.is_current(prepared), "Preparação obsoleta");
  write(out, persistence::json::parse(prepared.payload));
  write(out.parent_path() / "conferencia-projeto.json",
        O{{"passed", true},
          {"work", work.title},
          {"work_id", work.id},
          {"document", docs.front().id},
          {"semantic_annotations", 8},
          {"semantic_relations", 1},
          {"comic_id", book.id},
          {"comic_panels", 3},
          {"both_selected", true},
          {"destination", "local"}});
}
int main(int argc, char **argv) {
  try {
    if (argc == 4 && std::string_view(argv[1]) == "--conferir") {
      application::ProjectService s;
      s.open(argv[2]);
      check_and_capture(s, argv[3]);
      return 0;
    }
    require(argc == 2, "Use uma pasta nova ou --conferir PROJETO RETRATO");
    const fs::path root = fs::absolute(argv[1]);
    require(!fs::exists(root), "A pasta da amostra deve ser nova");
    fs::create_directories(root);
    setenv("XDG_CONFIG_HOME", (root / "perfil").c_str(), 1);
    application::ProjectService source;
    source.create(root / "Autoria.inde",
                  "Publicação de teste — novel e comic semânticos");
    auto work = source.start_work("A luz de volta", "", "Universo do farol");
    work.synopsis =
        "Lia e Caio encontram uma maneira simples de devolver a luz ao farol.";
    source.update_work(work);
    auto node = source.create_structural_node(
        work.id, {}, project::StructuralNodeType::Chapter,
        "Uma noite no farol");
    const auto types = source.narrative().entity_types();
    const auto entity = [&](const std::string &type, const std::string &name,
                            const std::string &summary) {
      const auto t =
          std::find_if(types.begin(), types.end(),
                       [&](const auto &value) { return value.key == type; });
      require(t != types.end(), "Tipo ausente");
      auto e = source.narrative().create_entity(t->id, name, summary);
      static_cast<void>(source.narrative().add_entity_to_work(e.id, work.id));
      return e;
    };
    const auto lia = entity("character", "Lia",
                            "Cuida do farol e observa o movimento do mar."),
               caio = entity(
                   "character", "Caio",
                   "Amigo de Lia, acostumado a consertar pequenas coisas."),
               farol =
                   entity("location", "Farol da Enseada",
                          "Torre de pedra que orienta os barcos da enseada.");
    auto doc = source.writing().create_document(node.title, node.id);
    doc.content =
        "Lia encontrou Caio diante do Farol da Enseada. O mar estava calmo, "
        "mas a torre permanecia escura.\n\n— Você trouxe a lanterna? — "
        "perguntou Lia.\n\n— Trouxe. Vamos acender o caminho — respondeu "
        "Caio.\n\nO Farol da Enseada tinha paredes claras e uma pequena porta "
        "azul. Os dois subiram os degraus e colocaram a lanterna junto à "
        "janela.\n\nAgora ninguém vai voltar para casa no escuro, pensou "
        "Lia.\n\nQuando a luz atravessou a vidraça, um barco distante "
        "respondeu com um breve toque de sino.";
    doc = source.writing().update_document(doc);
    using K = project::SemanticFieldKind;
    using Fields = std::map<std::string, project::SemanticFieldValue>;
    const auto mark = [&](const std::string &kind, const std::string &part,
                          Fields fields) {
      const auto at = doc.content.find(part);
      require(at != std::string::npos, "Trecho não encontrado");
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
              {"viewpoint", {K::Entity, {lia.id}}}});
    mark("inde.semantic.narration",
         "Lia encontrou Caio diante do Farol da Enseada.",
         {{"kind", {K::Enum, {"action"}}}});
    const auto question = mark("inde.semantic.dialogue",
                               "— Você trouxe a lanterna? — perguntou Lia.",
                               {{"speaker", {K::Entity, {lia.id}}},
                                {"addressees", {K::Entity, {caio.id}}},
                                {"medium", {K::Enum, {"spoken"}}},
                                {"acts", {K::Enum, {"question"}}}});
    const auto answer =
        mark("inde.semantic.dialogue",
             "— Trouxe. Vamos acender o caminho — respondeu Caio.",
             {{"speaker", {K::Entity, {caio.id}}},
              {"addressees", {K::Entity, {lia.id}}},
              {"medium", {K::Enum, {"spoken"}}},
              {"interaction", {K::Enum, {"response"}}}});
    mark("inde.semantic.description",
         "O Farol da Enseada tinha paredes claras e uma pequena porta azul.",
         {{"targets", {K::Entity, {farol.id}}},
          {"aspects", {K::Enum, {"appearance", "architecture"}}}});
    mark("inde.semantic.entity-mention", "Farol da Enseada",
         {{"target", {K::Entity, {farol.id}}}});
    mark("inde.semantic.thought",
         "Agora ninguém vai voltar para casa no escuro, pensou Lia.",
         {{"thinker", {K::Entity, {lia.id}}},
          {"form", {K::Enum, {"internal_monologue"}}},
          {"kinds", {K::Enum, {"reflection"}}}});
    mark("inde.semantic.perspective",
         "Quando a luz atravessou a vidraça, um barco distante respondeu com "
         "um breve toque de sino.",
         {{"person", {K::Enum, {"third_person"}}},
          {"focalization", {K::Enum, {"external"}}}});
    doc = application::TextSemanticService::relate(doc, answer, question,
                                                   "inde.semantic.response-to");
    doc = source.writing().update_document(doc);
    source.save();
    Service pub(source);
    Site site;
    site.name = "Biblioteca de teste — A luz de volta";
    site.author = "Autoria de demonstração";
    site.description =
        "Uma Obra em novel e comic, para testar a publicação do INDE.";
    site = pub.create_site(site);
    Edition edition;
    edition.site_id = site.id;
    edition.work_id = work.id;
    edition.structure_id = source.structures().active_editorial(work.id)->id;
    edition.slug = "a-luz-de-volta";
    edition.title = "Novel — Uma noite no farol";
    edition.choices[node.id] = {true, {doc.id}};
    edition.entities = {lia.id, caio.id, farol.id};
    edition = pub.create_edition(edition);
    comic::Book book;
    book.id = project::new_uuid();
    book.work_id = work.id;
    book.title = "A luz de volta — comic";
    book.slug = "a-luz-de-volta-em-quadros";
    const std::array<std::string, 3> titles{"A pergunta", "A resposta",
                                            "A luz de volta"},
        speakers{"Lia", "Caio", "Pensamento de Lia"},
        texts{"Você trouxe a lanterna?", "Trouxe. Vamos acender o caminho.",
              "Agora ninguém vai voltar para casa no escuro."};
    for (int i = 0; i < 3; ++i) {
      auto asset = illustration(i);
      comic::Panel panel;
      panel.id = project::new_uuid();
      panel.title = titles[static_cast<std::size_t>(i)];
      panel.alt = i == 2
                      ? "Lia e Caio diante do farol iluminado, com o feixe "
                        "apontado para o mar."
                      : "Lia e Caio diante de um farol escuro, à beira do mar.";
      panel.image = asset.id;
      comic::Element bubble;
      bubble.id = project::new_uuid();
      bubble.text = texts[static_cast<std::size_t>(i)];
      bubble.speaker = speakers[static_cast<std::size_t>(i)];
      bubble.shape = i == 2 ? "cloud" : "rounded";
      bubble.x = 6;
      bubble.y = 8;
      bubble.w = 58;
      bubble.h = 26;
      bubble.size = 26;
      panel.elements.push_back(bubble);
      book.assets.emplace(asset.id, asset);
      book.panels.push_back(panel);
    }
    comic::Service comics(pub);
    book = comics.save(book, 0);
    site = pub.update_catalog(site.id, site.revision, {edition.id}, {book.id});
    source.save();
    check_and_capture(source, root / "catalogo.json");
    source.close();
    std::cout
        << "Obra de teste criada: novel semântica e comic na mesma Obra\n";
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

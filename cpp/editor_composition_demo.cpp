#include "editor_design.hpp"
#include "editorial_production.hpp"
#include "inde/application/narrative_sections.hpp"
#include "inde/persistence/document_snapshot.hpp"
#include "object_composite_pilot.hpp"
#include "project_file_transport.hpp"
#include <cairo.h>
#include <filesystem>
#include <glib.h>
#include <iostream>
using namespace inde;
using V = persistence::json::Value;
using O = V::Object;
using Session = objects::pilot::Session;
V view(Session &s) { return s.request(O{{"op", "view"}}).at("state"); }
V op(Session &s, const char *name, O args = {}) {
  args["op"] = name;
  args["expected"] = view(s).at("revision");
  auto r = s.request(args);
  if (!r.at("accepted").as_boolean())
    throw std::runtime_error(r.at("error").as_string());
  return r.at("state");
}
int main(int argc, char **argv) {
  try {
    if (argc != 2)
      throw std::runtime_error(
          "Informe uma pasta nova para a demonstração fictícia.");
    const std::filesystem::path root = argv[1];
    if (std::filesystem::exists(root))
      throw std::runtime_error("A pasta já existe.");
    std::filesystem::create_directories(root);
    setenv("XDG_CONFIG_HOME", (root / "perfil").c_str(), 1);
    application::ProjectService service;
    service.create(root / "fonte.inde",
                   "Oficina de composição — demonstração fictícia");
    const auto work =
        service.start_work("A casa da avó", "", "Caderno fictício");
    const auto principal =
        service.structures().active_editorial(work.id).value();
    const auto types = service.structural_element_types();
    const auto chapter = service.create_structural_node(
        work.id, {}, types.front().id, "4", "Cozinha, festa e estação",
        principal.id);
    auto doc = service.writing().create_document("A casa da avó — composição",
                                                 chapter.id);
    doc.content =
        "Lia manteve as mãos em volta da xícara.\n— Você reconheceu alguém na "
        "festa?\nNo salão, o homem tirou as luvas. Lia reconheceu as "
        "mãos.\nEla saiu para a varanda. De lá, ainda ouvia a música.\nNa "
        "cozinha, a irmã repetiu a pergunta.\nRaul observava o relógio da "
        "estação.\nO trem ainda não havia chegado.";
    doc.paragraphs = project::identify_paragraphs(doc.content);
    const auto rows = doc.paragraphs.rows;
    const auto fields = [](const std::string &pov, const std::string &time,
                           const std::string &place) {
      return std::array<project::NarrativeField, 3>{{{!pov.empty(), pov},
                                                     {!time.empty(), time},
                                                     {!place.empty(), place}}};
    };
    doc = application::create_narrative_section(
        doc, "Conversa na cozinha", {}, 0, rows[4].end,
        fields("Lia", "Manhã seguinte", "Cozinha"));
    const auto kitchen = doc.semantics.annotations.back().id;
    doc = application::create_narrative_section(
        doc, "Lembrança da festa", kitchen, rows[2].start, rows[3].end,
        fields("", "Noite anterior", "Salão"));
    const auto party = doc.semantics.annotations.back().id;
    doc = application::create_narrative_section(
        doc, "Varanda", party, rows[3].start, rows[3].end,
        fields("", "", "Varanda"), true);
    doc = application::create_narrative_section(
        doc, "Do outro lado da cidade", {}, rows[5].start, rows[6].end,
        fields("Raul", "Mesma manhã", "Estação"));
    doc = service.writing().update_document(doc);
    auto notes = service.writing().create_document("Notas de organização");
    notes.content = "Este é um projeto fictício para testar a oficina nativa. "
                    "A organização alternativa referencia os mesmos "
                    "documentos; não cria cópias da escrita.";
    notes.paragraphs = project::identify_paragraphs(notes.content);
    notes = service.writing().update_document(notes);
    const auto alternate =
        service.structures().create_editorial(work.id, "Ordem de revisão");
    const auto other = service.create_structural_node(
        work.id, {}, types.front().id, "1", "Cena em revisão", alternate.id);
    editorial::place(service, {alternate.id, doc.id, other.id, 1000},
                     editorial::read(service).revision);
    editorial::place(service, {alternate.id, notes.id, other.id, 2000},
                     editorial::read(service).revision);
    const auto parent = service.current()->path() / "documents/composed";
    std::filesystem::create_directories(parent);
    std::filesystem::permissions(parent, std::filesystem::perms::owner_all);
    {
      Session session(parent / doc.id, service.current()->manifest().project_id,
                      doc, objects::pilot::DocumentBinding::Live);
      const auto before =
          view(session).at("paragraphs").as_array().at(4).at("id").as_string();
      auto state = op(session, "create_table_sized",
                      {{"before", before},
                       {"title", "Contexto da cena"},
                       {"header", true},
                       {"rows", 3},
                       {"columns", 2}});
      const auto table = state.at("selection").as_string();
      const auto table_data = state.at("tables").as_array().front();
      std::size_t count = 0;
      const std::array<std::string, 6> values{
          "Campo", "Contexto", "Ponto de vista", "Lia", "Lugar", "Cozinha"};
      op(session, "set_context", {{"context", "text"}});
      for (const auto &cell : table_data.at("cells").as_array())
        op(session, "edit_cell",
           {{"id", table},
            {"cell", cell.at("id")},
            {"text", values.at(count++)}});
      auto *image = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 360, 180);
      auto *cr = cairo_create(image);
      auto *gradient = cairo_pattern_create_linear(0, 0, 360, 180);
      cairo_pattern_add_color_stop_rgb(gradient, 0, .08, .2, .35);
      cairo_pattern_add_color_stop_rgb(gradient, 1, .35, .65, .75);
      cairo_set_source(cr, gradient);
      cairo_paint(cr);
      cairo_pattern_destroy(gradient);
      cairo_set_source_rgba(cr, .95, .86, .6, .9);
      cairo_arc(cr, 280, 45, 19, 0, 6.283185307);
      cairo_fill(cr);
      cairo_set_source_rgb(cr, .12, .3, .35);
      cairo_move_to(cr, 0, 155);
      cairo_line_to(cr, 110, 90);
      cairo_line_to(cr, 210, 155);
      cairo_line_to(cr, 360, 115);
      cairo_line_to(cr, 360, 180);
      cairo_line_to(cr, 0, 180);
      cairo_close_path(cr);
      cairo_fill(cr);
      cairo_destroy(cr);
      std::string bytes;
      const auto append = [](void *p, const unsigned char *data,
                             unsigned n) -> cairo_status_t {
        static_cast<std::string *>(p)->append(
            reinterpret_cast<const char *>(data), n);
        return CAIRO_STATUS_SUCCESS;
      };
      const auto status =
          cairo_surface_write_to_png_stream(image, append, &bytes);
      cairo_surface_destroy(image);
      if (status != CAIRO_STATUS_SUCCESS)
        throw std::runtime_error("Figura fictícia não gerada.");
      auto *encoded = g_base64_encode(
          reinterpret_cast<const guchar *>(bytes.data()), bytes.size());
      const std::string png(encoded);
      g_free(encoded);
      op(session, "set_context", {{"context", "structure"}});
      state = op(session, "import",
                 {{"before", before},
                  {"data", png},
                  {"caption", "Estudo visual fictício da estação"},
                  {"alt", "Colinas azuis sob um círculo de luz"},
                  {"decorative", false}});
      const auto figure = state.at("selection").as_string();
      op(session, "set_context", {{"context", "composition"}});
      op(session, "arrange_objects",
         {{"id", figure},
          {"other", table},
          {"side", "right"},
          {"first", .52},
          {"second", .48},
          {"gap", 18}});
      op(session, "set_context", {{"context", "structure"}});
      state = op(session, "create_equation",
                 {{"before", ""},
                  {"source", "\\Delta t = t_2-t_1"},
                  {"mode", "block"},
                  {"label", "Intervalo entre cenas"}});
      const auto equation = state.at("selection").as_string();
      editor::Design design;
      design.vertical_guides = {120, 480};
      design.guides = false;
      design.grid = 12;
      design.paper.header = "A casa da avó · caderno fictício";
      design.paper.footer = "Demonstração EDITOR-03";
      design.styles.emplace("body", editor::Style{"body",
                                                  "Prosa da demonstração",
                                                  "",
                                                  {{"p_after", 8},
                                                   {"p_line", 1.35},
                                                   {"p_first_line", 20}}});
      state = view(session);
      for (const auto &paragraph : state.at("paragraphs").as_array())
        design.objects[paragraph.at("id").as_string()] = {{"style", "body"}};
      design.objects[figure] = {{"shadow_opacity", .25},
                                {"shadow_blur", 8},
                                {"radius", 6},
                                {"crop_left", 3},
                                {"crop_right", 3}};
      op(session, "set_context", {{"context", "composition"}});
      op(session, "edit_design", {{"value", editor::encode(design)}});
      doc =
          application::attach_narrative_objects(doc, kitchen, {table, figure});
      doc = service.writing().update_document(doc);
      session.synchronize_document(doc);
      op(session, "save");
      (void)equation;
    }
    service.save();
    service.close();
    project_file::pack_directory(root / "fonte.inde",
                                 root / "DEMONSTRACAO.inde",
                                 project_file::TransportProfile::Blocks);
    std::cout << (root / "DEMONSTRACAO.inde") << '\n';
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

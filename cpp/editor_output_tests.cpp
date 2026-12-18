#include "editor_output.hpp"
#include "inde/application/project_service.hpp"
#include "inde/persistence/document_snapshot.hpp"
#include "object_composite_pilot.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
using namespace inde;
namespace {
using V = persistence::json::Value;
using O = V::Object;
using Session = objects::pilot::Session;
int checks{};
void need(bool ok, const char *message) {
  if (!ok)
    throw std::runtime_error(message);
  ++checks;
}
V view(Session &s) { return s.request(O{{"op", "view"}}).at("state"); }
V op(Session &s, const char *name, O args = {}) {
  args["op"] = name;
  args["expected"] = view(s).at("revision");
  auto result = s.request(args);
  if (!result.at("accepted").as_boolean())
    throw std::runtime_error(result.at("error").as_string());
  return result.at("state");
}
std::string read(const std::filesystem::path &path) {
  std::ifstream in(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), {}};
}
} // namespace
int main() {
  try {
    const auto root = std::filesystem::temp_directory_path() /
                      ("inde-output-" + project::new_uuid());
    std::filesystem::create_directories(root);
    setenv("XDG_CONFIG_HOME", (root / "config").c_str(), 1);
    application::ProjectService service;
    service.create(root / "fixture.inde", "Saída fictícia");
    auto doc = service.writing().create_document("Saída <segura>");
    doc.content = "Lia & Raul <não são HTML>.\n";
    for (int i = 0; i < 80; ++i)
      doc.content += std::string("Parágrafo ") + std::to_string(i) +
                     " — memória e contexto. Uma linha útil para conferir "
                     "paginação, UTF-8 e preservação do manuscrito.\n";
    doc.content += "Última linha.";
    doc.paragraphs = project::identify_paragraphs(doc.content);
    doc.formatting = {{project::DocumentTextStyle::Bold, 0, 3, {}}};
    doc = service.writing().update_document(doc);
    const auto source = persistence::encode_document_snapshot(doc),
               owner = service.current()->manifest().project_id;
    const auto parent = service.current()->path() / "documents/composed";
    std::filesystem::create_directories(parent);
    std::filesystem::permissions(parent, std::filesystem::perms::owner_all);
    Session session(parent / doc.id, owner, doc,
                    objects::pilot::DocumentBinding::Live);
    op(session, "create_table_sized",
       {{"before", ""},
        {"title", "Tabela de teste"},
        {"header", true},
        {"rows", 3},
        {"columns", 2}});
    auto state = view(session);
    const auto table = state.at("selection").as_string();
    const auto cells =
        state.at("tables").as_array().front().at("cells").as_array();
    op(session, "set_context", {{"context", "text"}});
    for (const auto &cell : cells)
      op(session, "edit_cell",
         {{"id", table},
          {"cell", cell.at("id")},
          {"text", "Valor & contexto"}});
    op(session, "set_context", {{"context", "structure"}});
    state = op(session, "import",
               {{"before", ""},
                {"data", "iVBORw0KGgoAAAANSUhEUgAAAAIAAAACCAYAAABytg0kAAAAEUlEQ"
                         "VR4nGNwaDjwH4QZYAwAVPQJ/Q4itk8AAAAASUVORK5CYII="},
                {"caption", "Figura de teste"},
                {"alt", "Quatro pontos"},
                {"decorative", false}});
    const auto image = state.at("selection").as_string();
    editor::Design design;
    design.paper.header = "Caderno fictício";
    design.paper.footer = "Conferência";
    design.html.width = 740;
    const auto id =
        state.at("paragraphs").as_array().front().at("id").as_string();
    design.objects[id] = {{"p_after", 12},
                          {"p_first_line", 20},
                          {"font_size", 13},
                          {"p_align", "justify"}};
    design.objects[image] = {{"width", 120}, {"crop_left", 10}};
    op(session, "set_context", {{"context", "composition"}});
    op(session, "edit_design", {{"value", editor::encode(design)}});
    auto floated = design;
    floated.objects[image]["mode"] = "free";
    op(session, "edit_design", {{"value", editor::encode(floated)}});
    auto attempted =
        session.request(O{{"op", "arrange_objects"},
                          {"expected", view(session).at("revision")},
                          {"id", image},
                          {"other", table},
                          {"side", "right"},
                          {"first", .5},
                          {"second", .5},
                          {"gap", 12}});
    need(!attempted.at("accepted").as_boolean() &&
             attempted.at("error").as_string() == "floating_row_member",
         "Floating object entered an incompatible row");
    op(session, "edit_design", {{"value", editor::encode(design)}});
    const auto before = objects::pilot::encode_json(view(session));
    const auto composition = session.output_snapshot();
    const auto html = editor::prepare_html(doc, composition, design);
    need(html.find("<strong>Lia</strong>") != html.npos,
         "Inline formatting lost in HTML");
    need(html.find("&lt;não são HTML&gt;") != html.npos &&
             html.find("Saída &lt;segura&gt;") != html.npos,
         "HTML escaping failed");
    need(html.find("data:image/png;base64,") != html.npos &&
             html.find("<table") != html.npos,
         "Mixed HTML output incomplete");
    need(html.find("max-width:740") != html.npos, "HTML profile ignored");
    auto paper = editor::prepare_paper(doc, composition, design);
    need(paper.pages.size() > 1 && paper.pages.size() < 30,
         "Pagination invalid");
    need(paper.diagnostics.empty(),
         "Ordinary mixed output unexpectedly degraded");
    paper.write_pdf(root / "saida.pdf");
    need(read(root / "saida.pdf").starts_with("%PDF-"), "PDF not written");
    std::ofstream(root / "saida.html") << html;
    need(before == objects::pilot::encode_json(view(session)),
         "Preparing output changed history or saved state");
    need(source ==
             persistence::encode_document_snapshot(session.current_document()),
         "Output changed the manuscript");
    auto hidden = design;
    hidden.objects[image]["include_output"] = false;
    auto c = composition.as_object();
    c["design"] = editor::encode(hidden);
    need(editor::prepare_html(doc, c, hidden).find("Quatro pontos") ==
             std::string::npos,
         "Excluded image leaked into output");
    auto invalid = design;
    invalid.paper.left = invalid.paper.width;
    bool refused = false;
    try {
      editor::prepare_paper(doc, composition, invalid);
    } catch (const std::exception &) {
      refused = true;
    }
    need(refused, "Impossible margins accepted");
    std::cout << "PASS " << checks
              << " verificações de prévia, PDF, HTML e pureza; " << root
              << '\n';
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

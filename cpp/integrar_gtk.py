"""Overlay determinístico: preserva os 641 arquivos da base congelada."""
from pathlib import Path
import sys
from integrar_workspace import expand
from integrar_objetos import expand as expand_objects
from integrar_project_file import expand as expand_project_file
from integrar_narrative_sections import ui as expand_narrative_ui
from integrar_editor_visual import ui as expand_editor_ui
from integrar_editor_semantico import ui as expand_semantic_editor_ui
from integrar_navegacao import ui as expand_navigation_ui
from integrar_layout_paginas import ui as expand_page_layout_ui
base, out = map(Path, sys.argv[1:])
def emit(name, replacements):
    text = (base / name).read_text()
    for before, after in replacements:
        if before not in text:
            raise RuntimeError('A base mudou: ' + name + ': ' + before[:60])
        text = text.replace(before, after)
    text = expand_page_layout_ui(name, expand_navigation_ui(name, expand_semantic_editor_ui(name, expand_editor_ui(name, expand_narrative_ui(name, expand_project_file(name, expand_objects(name, expand(name, text))))))))
    # Overlays retain access to private sibling headers without changing the
    # pinned source or widening all compilation include paths.
    if name.startswith('src/ui/writing_workspace'):
        import re
        text = re.sub(r'#include "([^"/]+\.hpp)"',
            lambda m: '#include "ui/'+m[1]+'"' if (base/'src/ui'/m[1]).is_file() else m[0], text)
    path = out / name
    path.parent.mkdir(parents=True, exist_ok=True)
    if not path.exists() or path.read_text() != text:
        path.write_text(text)
emit('include/inde/ui/main_window.hpp', [
    ('class MainWindow final', 'class PublicationPage;\nclass MainWindow final'),
    ('#include <gtkmm.h>', '#include <gtkmm.h>\n#include "publication_service.hpp"'),
    ('  void build_ui();', '  void build_ui();\n  void show_publication();\n  void present_publication();'),
    ('  application::ProjectService service_;', '  application::ProjectService service_;\n  publication::Service publication_service_{service_};\n  std::unique_ptr<PublicationPage> publication_page_;\n  std::uint64_t publication_token_{};\n  sigc::connection publication_retry_;\n  Gtk::Button publication_button_{"Publicação"};'),
])
emit('include/inde/ui/writing_workspace.hpp', [
    ('  void flush_changes();', '  void flush_changes();\n  bool publication_ready() const { return !composing_input() && !edit_session_.dirty() && !save_worker_.busy() && save_error_.empty(); }'),
])
emit('src/ui/main_window.cpp', [
    ('  workspace_shell_.show(WorkspaceId::Catalog);', '''  planning_workspace_.signal_attribute_growth_requested().connect([this](const std::string &id) {
    try { show_attribute_growth(*this, service_, id); }
    catch (const std::exception &error) { status_bar_.set_text(error.what()); }
  });
  workspace_shell_.show(WorkspaceId::Catalog);'''),
    ('MainWindow::~MainWindow() {', 'MainWindow::~MainWindow() { publication_retry_.disconnect(); if(publication_token_)modal_host_.dismiss_dialog(publication_token_); publication_page_.reset();'),
    ('bool MainWindow::on_close_request() {', 'bool MainWindow::on_close_request() {\n  if(publication_token_ || publication_retry_.connected()){\n    if(publication_page_ && !publication_page_->can_leave())return true;\n    publication_retry_.disconnect();modal_host_.dismiss_dialog(publication_token_);publication_token_=0;\n  }'),
    ('#include \"inde/ui/main_window.hpp\"', '#include \"inde/ui/main_window.hpp\"\n#include \"publication_ui.hpp\"\n#include \"comic_service.hpp\"'),
    ('  header_.pack_start(open_button_);', '  header_.pack_start(open_button_);\n  header_.pack_start(publication_button_);\n  publication_button_.set_action_name("win.web-publication");'),
    ('  close_button_.set_sensitive(false);', '  close_button_.set_sensitive(false);\n  publication_button_.set_sensitive(false);'),
    ('  close_button_.set_sensitive(true);', '  close_button_.set_sensitive(true);\n  publication_button_.set_sensitive(true);'),
    ('void MainWindow::setup_actions() {', 'void MainWindow::setup_actions() {\n  add_action("web-publication", sigc::mem_fun(*this, &MainWindow::show_publication));'),
    ('#include "inde/ui/main_window.hpp"', '#include "inde/ui/main_window.hpp"\n#include "attribute_growth_ui.hpp"'),
    ('  add_action("web-publication", sigc::mem_fun(*this, &MainWindow::show_publication));',
     '''  add_action("web-publication", sigc::mem_fun(*this, &MainWindow::show_publication));
  add_action("sigmoid-calculator", [this] {
    try {
      show_attribute_growth(*this, service_);
    } catch (const std::exception &error) {
      status_bar_.set_text(error.what());
    }
  });'''),
    ('  tools->append("Dicionários…", "win.manage-dictionaries");',
     '  tools->append("Dicionários…", "win.manage-dictionaries");\n  tools->append("Dinâmica de atributo…", "win.sigmoid-calculator");'),
    ('      service_.save_as(file->get_path());', '      static_cast<void>(publication_service_.sites(true));\n      static_cast<void>(comic::Service(publication_service_).books(true));\n      const auto previous_publication_owner = service_.current()->manifest().project_id;\n      service_.save_as(file->get_path());\n      publication_service_.adopt_project_copy(previous_publication_owner);\n      comic::Service(publication_service_).adopt_project_copy(previous_publication_owner);'),
])
emit('src/main.cpp', [
    ('"io.github.inde"', '"io.github.inde.publicacao.laboratorio"'),
    ('#include <gtkmm/application.h>', '#include <gtkmm/application.h>\n#include "main_window_smoke.hpp"\n#include "service_manager.hpp"\n#include <iostream>'),
    ('int main(int argc, char* argv[]) {', '''int main(int argc, char* argv[]) {
    if (argc == 2 && std::string(argv[1]) == "--verificar-servicos") {
        const auto *resources = g_getenv("INDE_PUBLICACAO_RECURSOS");
        const auto report = inde::services::installation_report(
            resources ? std::filesystem::path(resources)
                      : std::filesystem::current_path());
        std::cout << inde::persistence::json::serialize(report) << '\\n';
        return report.at("ready").as_boolean() ? 0 : 1;
    }'''),
    ('    Gtk::Window::set_default_icon_name("inde");', '    Gtk::Window::set_default_icon_name("inde");\n    if(argc==4 && std::string(argv[1])=="--visual-planning-studio")return run_visual_planning_studio(application,argv[2],argv[3]);\n    if(argc==3 && std::string(argv[1])=="--integracao-revisao-smoke")return run_review_integration_smoke(application,argv[2]);\n    if(argc==3 && std::string(argv[1])=="--comic")return run_comic_workspace(application,argv[2]);\n    if(argc==3 && (std::string(argv[1])=="--importacao" || std::string(argv[1])=="--importacao-smoke"))return run_import_review(application,argv[2],std::string(argv[1])=="--importacao-smoke");\n    if(argc==4 && std::string(argv[1])=="--comic01-smoke")return run_comic_window_smoke(application,argv[2],argv[3]);\n    if(argc==4 && std::string(argv[1])=="--pub03b-smoke")return run_imported_window_smoke(application,argv[2],argv[3]);\n    if(argc==4 && std::string(argv[1])=="--pub02b-smoke")return run_catalog_window_smoke(application,argv[2],argv[3]);\n    if(argc==4 && std::string(argv[1])=="--pub02-smoke")return run_main_window_smoke(application,argv[2],argv[3]);'),
])

emit('src/ui/overlay_dialog.cpp', [
    ('  modal_layer_.set_visible(true);', '  const bool publication = g_object_get_data(G_OBJECT(gobj()), "inde-publication-layout");\n  modal_card_.set_size_request(std::max(240, std::min(publication ? 960 : 680, get_width()-56)), -1);\n  modal_scroll_.set_max_content_height(std::min(publication ? 760 : 620, std::max(90, get_height()-180)));\n  modal_layer_.set_visible(true);'),
    ('std::min(680, width - 56)', 'std::min(g_object_get_data(G_OBJECT(gobj()), "inde-publication-layout") ? 960 : 680, width - 56)'),
    ('std::min(620, budget)', 'std::min(g_object_get_data(G_OBJECT(gobj()), "inde-publication-layout") ? 760 : 620, budget)'),
])

emit("src/ui/main_window_context.cpp", [])
emit("src/ui/main_window_keyboard.cpp", [])

for name in ("writing_workspace", "writing_workspace_document", "writing_workspace_specializations", "writing_workspace_keyboard", "writing_workspace_visible_edit", "writing_workspace_semantics", "writing_workspace_semantic_fields", "writing_workspace_semantic_inspector", "writing_workspace_interaction", "writing_workspace_semantic_detail", "writing_workspace_inline", "writing_workspace_project_inline"):
    emit("src/ui/"+name+".cpp", [])

# Navigation from references, search, alternatives and inspectors returns to
# the same mixed sheet rather than attempting to focus a hidden TextView.
for source in sorted((base / 'src/ui').glob('writing_workspace*.cpp')):
    name = source.relative_to(base).as_posix()
    if ('editor_.grab_focus()' in source.read_text() or source.stem in {'writing_workspace_ime', 'writing_workspace_export', 'writing_workspace_clipboard', 'writing_workspace_reading_order', 'writing_workspace_controls', 'writing_workspace_editor'}) and source.stem not in {
        'writing_workspace', 'writing_workspace_document', 'writing_workspace_specializations',
        'writing_workspace_keyboard', 'writing_workspace_visible_edit'}:
        emit(name, [])

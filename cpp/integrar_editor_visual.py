"""Append reviewed editor styling to the generated palette; pinned source stays intact."""
from pathlib import Path

def expand(name, text):
    if name == 'src/application/inline_commands.cpp':
        text=text.replace('#include <stdexcept>', '#include <stdexcept>\n#include <memory>')
        text=text.replace('namespace inde::application {', 'namespace inde::application {\nnamespace {\nstd::string fold_inline(const std::string &s) {\n  std::unique_ptr<gchar, decltype(&g_free)> normalized(g_utf8_normalize(s.c_str(), -1, G_NORMALIZE_DEFAULT_COMPOSE), g_free);\n  std::unique_ptr<gchar, decltype(&g_free)> folded(g_utf8_casefold(normalized.get(), -1), g_free);\n  return folded.get();\n}\n}')
        text=text.replace('  std::size_t longest{};', '  const auto token=fold_inline(q.token);\n  std::size_t longest{};')
        text=text.replace('q.token.starts_with(c.prefix)', 'token.starts_with(fold_inline(c.prefix))')
        text=text.replace('std::max(longest, c.prefix.size())', 'std::max(longest, fold_inline(c.prefix).size())')
        text=text.replace('c.prefix.size() == longest', 'fold_inline(c.prefix).size() == longest')
        text=text.replace('const auto trigger = c.prefix + c.keyword;', 'const auto trigger = fold_inline(c.prefix + c.keyword);')
        text=text.replace('trigger.starts_with(q.token) || q.token == trigger', 'trigger.starts_with(token) || token == trigger')
        return text
    if name == 'src/application/editor_interaction.cpp':
        text=text.replace('token.starts_with("@inde")', '(token == "@inde" || token.starts_with("@inde:"))')
        # Type selectors are language keywords, independent of user spelling.
        text=text.replace('const auto kind = body.substr(0, colon);', 'auto kind = body.substr(0, colon);\n  auto *folded=g_utf8_casefold(kind.c_str(), -1);kind=folded;g_free(folded);')
        return text
    if name == 'src/ui/writing_workspace_recovery_ui.cpp':
        before='button->signal_clicked().connect([this] { show_recovery_records(); });'
        after='button->signal_clicked().connect([this] {\n      const auto project=service_.current()?service_.current()->manifest().project_id:std::string{};\n      document_popover_.popdown();\n      Glib::signal_idle().connect_once(sigc::track_obj([this,project] {\n        if(service_.current() && service_.current()->manifest().project_id==project)show_recovery_records();\n      },*this));\n    });'
        assert text.count(before)==1
        return text.replace(before,after)
    if name == 'src/ui/workspace_continuity.cpp':
        text='#include "object_native_ui.hpp"\n'+text
        text=text.replace('{"scroll",scroll_state(current_document_ ? captured_scroll(editor_scroll_):captured_scroll(library_scroll_))},',
            '{"scroll",scroll_state(current_document_ ? captured_scroll(editor_scroll_):captured_scroll(library_scroll_))},\n    {"sheet",object_editor_?object_editor_->capture_viewport():ViewState()},')
        text=text.replace('{"scroll",scroll_state(captured_scroll(editor_scroll_))}};',
            '{"scroll",scroll_state(captured_scroll(editor_scroll_))},{"sheet",object_editor_?object_editor_->capture_viewport():ViewState()}};')
        marker='    position_restore_=Glib::signal_timeout().connect(sigc::track_object([this,scroll,cursor,bound,id=*doc'
        assert text.count(marker)==1
        text=text.replace(marker,'''    if(object_editor_) {
      if(v.as_object().contains("sheet") && !v.at("sheet").is_null())object_editor_->restore_viewport(v.at("sheet"));
      return;
    }
'''+marker)
        text=text.replace('for(const auto *key:{"cursor","bound","scroll"})position[key]=v.at(key);',
            'for(const auto *key:{"cursor","bound","scroll"})position[key]=v.at(key);\n      if(v.as_object().contains("sheet"))position["sheet"]=v.at("sheet");')
        text=text.replace('if(editor_.get_mapped())remember_document_position();',
            'if(editor_.get_mapped() || (object_editor_ && object_editor_->get_mapped()))remember_document_position();')
        text=text.replace('  editor_.scroll_to(buffer->get_insert());\n  editor_.grab_focus();',
            '  editor_.scroll_to(buffer->get_insert());\n  if(object_editor_)object_editor_->focus_text(point);else editor_.grab_focus();')
        return text
    if name == 'src/ui/dictionary_manager_dialog.cpp':
        text=text.replace('create_name_->set_placeholder_text(', 'create_name_->set_name("dictionary-create-name");\n    create_name_->set_placeholder_text(')
        text=text.replace('enabled->set_active(dictionary.enabled);', 'enabled->set_name("dictionary-enabled-"+dictionary.id);\n        enabled->set_active(dictionary.enabled);')
        text=text.replace('word->set_placeholder_text(', 'word->set_name("dictionary-word-"+dictionary.id);\n        word->set_placeholder_text(')
        return text
    if name == 'src/ui/keyboard_commands.cpp':
        before='''    if (focus_inside(window_.get_focus(), search_) && (key == GDK_KEY_Down || key == GDK_KEY_Return)) {
      auto *row = results_.get_selected_row();'''
        after=before.replace('      auto *row', '      rebuild(); // SearchEntry search_changed is debounced; execute the current query.\n      auto *row')
        assert text.count(before)==1
        return text.replace(before,after)
    if name != 'src/ui/application_theme.cpp':
        return text
    marker='constexpr auto component_css = R"css('
    assert text.count(marker)==1
    css=Path(__file__).with_name('editor_chrome.css').read_text()
    text=text.replace(marker,'constexpr auto editor_chrome_css = R"editorcss('+css+')editorcss";\n'+marker)
    before='provider->load_from_data(colors(dark) + component_css);'
    assert text.count(before)==1
    return text.replace(before,'provider->load_from_data(colors(dark) + component_css + editor_chrome_css);')

def ui(name,text):
    def replace(before,after):
        nonlocal text
        if text.count(before)!=1:
            raise RuntimeError('Editor visual: base divergente: '+name+': '+before[:80])
        text=text.replace(before,after)
    if name=='include/inde/ui/writing_workspace.hpp':
        replace('#include <gtkmm.h>', '#include <gtkmm.h>\n#include "text_prediction.hpp"\n#include "text_popup_actions.hpp"')
        replace('class WritingWorkspace final', 'class TextPredictionPopup;\nclass WritingWorkspace final')
        replace('  void close_inline_suggestions();', '  void close_inline_suggestions();\n  std::optional<TextPopupActions> inline_popup_actions(const std::string &,std::size_t);\n  std::weak_ptr<TextPredictionPopup> active_writing_popup_;')
        replace('  void install_actions(Gtk::ApplicationWindow &window);', '  void set_prediction_dictionary_provider(std::function<prediction::DictionarySnapshot()> provider) {prediction_dictionary_provider_=std::move(provider); }\n  void install_actions(Gtk::ApplicationWindow &window);')
        replace('  bool semantic_tooltip(', '  struct LinkedEntity {std::string id,label,detail;};\n  std::vector<LinkedEntity> linked_entities_at(std::size_t);\n  void open_linked_entities(std::size_t);\n  void refresh_entity_links();\n  Glib::RefPtr<Gtk::TextTag> entity_link_tag_;\n  bool semantic_tooltip(')
        replace('  Gtk::Popover inline_popover_;', '  std::shared_ptr<prediction::Engine> prediction_engine_{prediction::system_engine()};\n  std::shared_ptr<prediction::VocabularySource> prediction_vocabulary_source_{std::make_shared<prediction::VocabularySource>()};\n  std::function<prediction::DictionarySnapshot()> prediction_dictionary_provider_;\n  prediction::VocabularyRequest prediction_vocabulary_request();\n  std::string prediction_vocabulary_token();\n  Gtk::Button prediction_settings_button_{"Previsões…"};\n  Gtk::Popover inline_popover_;')
        replace('  Glib::RefPtr<Gtk::TextTag> narrative_highlight_;',
                '  Glib::RefPtr<Gtk::TextTag> narrative_highlight_;\n  bool narrative_highlight_visible_{true};')
        replace('  void build_object_specializations();','''  void build_editor_chrome();
  void refresh_editor_chrome();
  void settle_common_sheet_focus(const application::TextSelection &);
  Gtk::Box editor_ribbon_{Gtk::Orientation::HORIZONTAL,8};
  Gtk::Box editor_native_commands_{Gtk::Orientation::HORIZONTAL,8};
  Gtk::Box editor_format_commands_{Gtk::Orientation::HORIZONTAL,8};
  Gtk::Box editor_context_commands_{Gtk::Orientation::VERTICAL,2};
  Gtk::Box editor_viewbar_{Gtk::Orientation::HORIZONTAL,6};
  Gtk::Box editor_file_commands_{Gtk::Orientation::VERTICAL,4};
  Gtk::ScrolledWindow editor_ribbon_scroll_;
  Gtk::Revealer editor_ribbon_reveal_;
  Gtk::MenuButton editor_file_menu_, editor_insert_menu_;
  Gtk::Popover editor_insert_popover_;
  Gtk::Button editor_navigation_button_{"Navegação"};
  Gtk::Button editor_properties_button_{"Propriedades"};
  Gtk::Button editor_ribbon_button_{"⌃"};
  Gtk::ToggleButton editor_clean_reading_{"Leitura limpa"};
  Gtk::Grid editor_context_grid_;
  std::vector<Gtk::Widget *> editor_classic_buttons_;
  Gtk::Label editor_context_caption_;
  Gtk::ScrolledWindow *editor_tabs_scroll_{};
  bool editor_chrome_ready_{},editor_ribbon_compact_{},editor_navigation_visible_{true};
  sigc::connection editor_theme_changed_;
  void build_object_specializations();''')
    elif name=='src/ui/writing_workspace.cpp':
        replace('void WritingWorkspace::build_ui() {', "void WritingWorkspace::build_ui() {\n  const auto document_menu_action=[this](std::function<void()> action) {\n    return [this,action] {\n      const auto document=current_document_?current_document_->id:std::string{};\n      const auto epoch=edit_epoch_;\n      document_popover_.popdown();\n      // Release the popover's input grab before opening another form.\n      Glib::signal_idle().connect_once(sigc::track_obj([this,action,document,epoch] {\n        if(current_document_ && current_document_->id==document && edit_epoch_==epoch)action();\n      },*this));\n    };\n  };")
        replace('sigc::mem_fun(*this, &WritingWorkspace::edit_document_organization));', 'document_menu_action([this]{edit_document_organization();}));')
        replace('sigc::mem_fun(*this, &WritingWorkspace::delete_document));', 'document_menu_action([this]{delete_document();}));')
        replace('export_button->signal_clicked().connect([this] {document_popover_.popdown();export_document();});', 'export_button->signal_clicked().connect(document_menu_action([this]{export_document();}));')
        replace('  open_placement_button_.signal_clicked().connect([this] {', '  open_placement_button_.signal_clicked().connect(document_menu_action([this] {')
        replace('      signal_editorial_source_requested_.emit(placement);\n  });', '      signal_editorial_source_requested_.emit(placement);\n  }));')
    elif name=='src/ui/writing_workspace_inline.cpp':
        text='#include "text_prediction_popup.hpp"\n#include "inline_popup_query.hpp"\n'+text
        replace('  inline_debounce_.disconnect();\n  inline_popover_.popdown();', '  inline_debounce_.disconnect();\n  inline_popover_.popdown();\n  if(auto popup=active_writing_popup_.lock())popup->dismiss();')
        replace('auto query = application::inline_query(before.document.content,', 'auto query = application::inline_popup_query(before.document.content,')
        replace('before.selection.cursor);', 'before.selection.cursor,before.document.inline_commands);')
        replace('query && query->token == c.prefix + c.keyword', 'query && !application::inline_candidates({c},*query).empty()')
        for variable,name in [('prefix','prefix'),('keyword','keyword'),('label','label')]:
            replace('  '+variable+'->set_text(original.'+variable+');', '  '+variable+'->set_name("inline-model-'+name+'");\n  '+variable+'->set_text(original.'+variable+');')
        replace('  content->get_buffer()->set_text(original.content);', '  content->set_name("inline-model-content");\n  content->get_buffer()->set_text(original.content);')
        replace('        show_error("Modelo inline não foi salvo", e);', '        dialog->set_secondary_text("Modelo não foi salvo: "+std::string(author::diagnostic(e.what())));\n        dialog->keep_open_on_response();')
        replace('"Gerenciar textos prontos");', '"Gerenciar textos prontos");\n  manage->set_name("inline-model-manage");')
        replace('    button->set_hexpand(true);', '    button->set_name("inline-model-open-"+std::to_string(i));\n    button->set_hexpand(true);')
    elif name=='src/ui/writing_workspace_project_inline.cpp':
        replace('  mode->set_active(0);', '  mode->set_name("inline-project-mode");\n  mode->set_active(0);')
        replace('      refresh_semantic_lenses();', '      refresh_semantic_lenses();\n      schedule_common_sheet();\n      settle_common_sheet_focus(capture_edit_state().selection);')
    elif name=='src/ui/writing_workspace_keyboard.cpp':
        replace('      {"linguistic","Especialização: linguística"},{"structure","Especialização: estrutura"},\n      {"bindings","Especialização: vínculos narrativos"}})', '      {"structure","Especialização: estrutura"},{"composition","Especialização: composição"}})')
        replace('  add("dictionary",', '  add("open-linked-entity", "Abrir elemento vinculado no Planejamento…", "<Alt>Return", [this] {try {const auto state=capture_edit_state();open_linked_entities(state.selection.cursor);}catch(const std::exception &e){signal_status_message_.emit(e.what());}},document);\n  add("dictionary",')
        text='#include "text_prediction_popup.hpp"\n'+text
        replace('  add("inline",', '  add("prediction-settings", "Previsões de escrita…", "", [this] { if(auto *owner=owner_window())show_prediction_settings(*owner,prediction_engine_); },document,true);\n  add("inline",')
    elif name=='src/ui/writing_workspace_semantics.cpp':
        replace('void WritingWorkspace::refresh_semantic_lenses() {', 'void WritingWorkspace::refresh_semantic_lenses() {\n  if(!loading_editor_ && !restoring_undo_)refresh_entity_links();')
    elif name=='src/ui/writing_workspace_specializations.cpp':
        text='#include "editor_specialty.hpp"\n'+text
        replace('           {"linguistic", "Linguística"},\n', '')
        replace('           {"structure", "Estrutura"},\n           {"bindings", "Vínculos narrativos"}})', '           {"structure", "Estrutura"}})')
        replace('void WritingWorkspace::set_editor_specialization(const std::string &id,', 'void WritingWorkspace::set_editor_specialization(const std::string &requested_id,')
        replace('                                                 bool focus) {', '                                                 bool focus) {\n  const auto id=canonical_editor_specialty(requested_id);')
        replace('w->set_visible(group == id || group == "all");', 'w->set_visible(editor_specialty_group_visible(group,id));')
        replace('    refresh_specialty_tools();','    refresh_specialty_tools();\n    refresh_editor_chrome();')
        replace('undo_button_.set_visible(!object_mode);redo_button_.set_visible(!object_mode);','undo_button_.set_visible(true);redo_button_.set_visible(true);')
    elif name=='src/ui/writing_workspace_document.cpp':
        replace('    if (!value)\n      throw std::runtime_error("Documento não encontrado");', '''    if (!value)
      throw std::runtime_error("Documento não encontrado");
    // Re-selecting the current manuscript is not a new document session.
    // Keep the full comparison so external changes still follow normal reload.
    if(current_document_ && object_editor_ && page_stack_.get_visible_child_name()=="editor" &&
        project::same_document_state(*current_document_,*value,true)) {
      remember_document_position();focus_common_sheet();return;
    }''')
        replace('    reset_editor_visibility();\n    reset_document_objects();\n    current_document_ = value;','    remember_document_position();\n    reset_editor_visibility();\n    reset_document_objects();\n    current_document_ = value;')
        # Focus must collapse actual scrolled/revealer containers, not just their children.
        replace('void WritingWorkspace::set_focus_mode(bool focused) {','void WritingWorkspace::set_focus_mode(bool focused) {')
        pos=text.index('void WritingWorkspace::set_focus_mode(bool focused) {')
        end=text.index('\n}',pos)
        text=text[:end]+'\n  refresh_editor_chrome();'+text[end:]
    elif name=='src/ui/writing_workspace_editor.cpp':
        replace('void WritingWorkspace::undo() try {','void WritingWorkspace::undo() try {\n  if(object_editor_ && object_editor_->object_history_context()){object_editor_->step_object_history(false);return;}')
        replace('void WritingWorkspace::redo() try {','void WritingWorkspace::redo() try {\n  if(object_editor_ && object_editor_->object_history_context()){object_editor_->step_object_history(true);return;}')
        replace('undo_button_.set_sensitive(edit_session_.can_undo());\n  redo_button_.set_sensitive(edit_session_.can_redo());','const bool object=object_editor_ && object_editor_->object_history_context();\n  undo_button_.set_sensitive(object?object_editor_->can_undo_object(false):edit_session_.can_undo());\n  redo_button_.set_sensitive(object?object_editor_->can_undo_object(true):edit_session_.can_redo());')
        text='#include "object_native_ui.hpp"\n'+text
    elif name=='src/ui/writing_workspace_search.cpp':
        text='#include "object_native_ui.hpp"\n'+text
        # A sliding panel changes the sheet origin over later frames, after
        # focus and selection delivery. Apply this chrome change in one layout.
        replace('find_revealer_.set_transition_type(Gtk::RevealerTransitionType::SLIDE_DOWN);', 'find_revealer_.set_transition_type(Gtk::RevealerTransitionType::NONE);\n  find_revealer_.set_name("editor-find-panel");\n  find_revealer_.set_visible(false);')
        replace('  find_revealer_.set_reveal_child(true);', '  find_revealer_.set_visible(true);\n  find_revealer_.set_reveal_child(true);')
        replace('  find_revealer_.set_reveal_child(false);', '  find_revealer_.set_reveal_child(false);\n  find_revealer_.set_visible(false);')
        replace('void WritingWorkspace::open_find(bool replace) {', 'void WritingWorkspace::open_find(bool replace) {\n  if(object_editor_)object_editor_->preserve_viewport();')
        replace('void WritingWorkspace::close_find() {', 'void WritingWorkspace::close_find() {\n  if(object_editor_)object_editor_->preserve_viewport();')
        replace('  buffer->select_range(buffer->get_iter_at_offset(static_cast<int>(match.end)),', '''  const auto cursor=static_cast<std::size_t>(buffer->get_iter_at_mark(buffer->get_insert()).get_offset());
  const auto bound=static_cast<std::size_t>(buffer->get_iter_at_mark(buffer->get_selection_bound()).get_offset());
  const bool same_selection=std::min(cursor,bound)==match.start && std::max(cursor,bound)==match.end;
  buffer->select_range(buffer->get_iter_at_offset(static_cast<int>(match.end)),''')
        replace('  editor_.scroll_to(buffer->get_insert());', '  editor_.scroll_to(buffer->get_insert());\n  if(object_editor_ && (!same_selection || focus))object_editor_->reveal_text(static_cast<int>(match.end));')
    elif name=='src/ui/writing_workspace_controls.cpp':
        replace('tag->property_foreground_rgba() = Gdk::RGBA(value);','tag->property_foreground_rgba() = readable_ink(Gdk::RGBA(value),Gdk::RGBA(application_theme_is_dark()?"#1a2028":"#ffffff"));')
        text='#include "editor_contrast.hpp"\n#include "inde/ui/application_theme.hpp"\n'+text
    elif name=='src/ui/main_window.cpp':
        replace('  install_application_theme();', '  install_application_theme();\n  writing_workspace_.set_prediction_dictionary_provider(prediction::personal_dictionary_provider(proofreading_service_));')
        replace('        show_workspace(WorkspaceId::Planning);\n        planning_workspace_.reveal_entity(entity_id);', '        const auto origin=capture_context();\n        try {\n          writing_workspace_.flush_changes();\n          if(!service_.narrative().entity(entity_id))throw std::runtime_error("Elemento retirado do projeto");\n          show_workspace(WorkspaceId::Planning);planning_workspace_.reveal_entity(entity_id);\n          builder_return_context_=origin;update_builder_return();remember_context();\n        }catch(...){restore_context(origin);throw;}')
        replace('  header_.pack_start(new_button_);','  header_.pack_start(workspace_shell_.area_selector());\n  header_.pack_start(new_button_);')
        replace('  header_.pack_start(open_button_);','''  header_.pack_start(open_button_);
  header_.pack_start(save_button_);
  commands_button_.set_name("editor-command-search");
  commands_button_.set_tooltip_text("Buscar ferramentas e comandos (Ctrl+Shift+P)");''')
    return text

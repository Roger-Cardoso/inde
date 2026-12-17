"""Owned integration for focused navigation and the Implementação e Reparo package."""


def expand(name, text):
    def replace(before, after):
        nonlocal text
        if text.count(before) != 1:
            raise RuntimeError(f'Navigation source changed: {name}: {before[:90]}')
        text = text.replace(before, after)

    if name == 'src/ui/incremental_selector.cpp':
        replace('    button->set_child(*content);', '    button->set_name("native-reference-option-"+value.id);\n    button->set_child(*content);')
    elif name == 'include/inde/ui/temporal_library_page.hpp':
        text='#include "inde/ui/view_state.hpp"\n'+text
        replace('private:', '  ViewState capture_view() const;\n  void restore_view(const ViewState &);\n  bool navigation_ready() const {return !save_.get_visible();}\nprivate:\n  std::string navigation_mode_{"catalog"},navigation_axis_;')
    elif name == 'src/ui/temporal_library_page.cpp':
        replace('  footer_.append(save_);', '  footer_.append(save_);save_.set_visible(false);')
        for method,mode in [('refresh()', 'catalog'),('show_usage()', 'usage'),('parallel_dates(const std::string &axis)', 'parallel'),('references(const std::string &axis)', 'references')]:
            prefix='void TemporalLibraryPage::'+method+' {\n  clear();'
            replace(prefix,prefix+'\n  navigation_mode_="'+mode+'";navigation_axis_='+('axis' if mode in ('parallel','references') else '""')+';')
    elif name == 'src/ui/workspace_continuity.cpp':
        text='#include "navigation_view_helpers.hpp"\n'+text
        replace('{"builder",narrative_structure_workspace_.capture_view()},', '{"builder",narrative_structure_workspace_.capture_view()},{"detail_scroll",scroll_state(captured_scroll(content_scroll_))},{"detail_folds",navigation_folds(content_panel_)},{"temporal_library",temporal_library_.capture_view()},')
        replace('  later_scroll(*this,entity_scroll_,scroll);','  later_scroll(*this,entity_scroll_,scroll);\n  if(v.as_object().contains("detail_folds"))restore_navigation_folds(content_panel_,v.at("detail_folds"));\n  if(v.as_object().contains("detail_scroll"))later_scroll(*this,content_scroll_,view_scroll(v.at("detail_scroll")));\n  if(page_stack_.get_visible_child_name()=="temporal-library" && v.as_object().contains("temporal_library"))temporal_library_.restore_view(v.at("temporal_library"));')
        replace('{"editor_specialization",editor_specialization_},', '{"editor_specialization",editor_specialization_},{"context_instruments",context_instruments_},')
        replace('    if(v.as_object().contains("editor_specialization"))', '    context_instruments_=v.as_object().contains("context_instruments") && v.at("context_instruments").as_boolean();\n    if(v.as_object().contains("editor_specialization"))')
        replace('    if(object_editor_) {\n      if(v.as_object().contains("sheet") && !v.at("sheet").is_null())object_editor_->restore_viewport(v.at("sheet"));\n      return;\n    }', '    if(object_editor_) {\n      if(v.as_object().contains("sheet") && !v.at("sheet").is_null())object_editor_->restore_viewport(v.at("sheet"));\n      position_restore_=Glib::signal_timeout().connect(sigc::track_obj([this,id=*doc,cursor,bound,epoch=edit_epoch_,revision=edit_revision_,attempts=40,focused=false,stable=0,sheet=v.as_object().contains("sheet")?v.at("sheet"):ViewState()]() mutable {\n        if(!current_document_||current_document_->id!=id||edit_epoch_!=epoch||edit_revision_!=revision||ime_active_||!object_editor_||--attempts<=0)return false;\n        if(!get_mapped()||!gtk_widget_is_sensitive(GTK_WIDGET(object_editor_->gobj())))return true;\n        if(!focused){object_editor_->focus_text(static_cast<int>(cursor),false);focused=true;return true;}\n        const auto buffer=editor_.get_buffer();const auto count=static_cast<std::size_t>(buffer->get_char_count());\n        restoring_undo_=true;buffer->select_range(buffer->get_iter_at_offset(static_cast<int>(std::min(cursor,count))),buffer->get_iter_at_offset(static_cast<int>(std::min(bound,count))));restoring_undo_=false;\n        edit_session_.update_selection({std::min(cursor,count),std::min(bound,count)});\n        if(++stable<2)return true;\n        if(!sheet.is_null())object_editor_->restore_viewport(sheet);\n        return false;\n      },*this),50);\n      return;\n    }')
    elif name == 'src/experimental/block_layers.cpp':
        text = '#include "narrative_composition_copy.hpp"\n' + text
        replace('  for (auto relation : source.semantics.relations) {',
                '  complete_narrative_slice(source,d,start,end,result.warnings);\n  annotation_ids.clear();for(const auto &a:d.semantics.annotations)annotation_ids.insert(a.id);\n  for (auto relation : source.semantics.relations) {')
    elif name == 'src/experimental/block_materialization.cpp':
        replace('    for (auto annotation : source.semantics.annotations) {',
                '    const auto annotation_begin=d.semantics.annotations.size();\n    for (auto annotation : source.semantics.annotations) {')
        replace('    for (auto relation : source.semantics.relations) {', '''    for(auto i=annotation_begin;i<d.semantics.annotations.size();++i) {
      auto &a=d.semantics.annotations[i];
      if(a.type_key!="inde.author.narrative-section")continue;
      auto p=a.fields.find("parent");
      if(p!=a.fields.end())for(auto &id:p->second.values)if(!id.empty()) {
        const auto found=annotations.find(id);
        if(found==annotations.end())throw std::runtime_error("Seção superior não incorporada na saída");
        id=found->second;
      }
    }
    for (auto relation : source.semantics.relations) {''')
    elif name in ('include/inde/ui/cartography_workspace.hpp','include/inde/ui/graphs_workspace.hpp','include/inde/ui/editorial_workspace.hpp'):
        text='#include "inde/ui/view_state.hpp"\n'+text
        replace('private:', '  ViewState capture_view() const;\n  void restore_view(const ViewState &);\nprivate:\n  friend class MainWindow;')
        if name.endswith('cartography_workspace.hpp'):
            replace('  void restore_view(const ViewState &);', '  void restore_view(const ViewState &);\n  void show_navigation_page(const std::string &);')
    elif name == 'include/inde/ui/planning_workspace.hpp':
        replace('private:', 'private:\n  friend class MainWindow;')
    return text


def ui(name, text):
    def replace(before, after):
        nonlocal text
        if text.count(before)!=1:
            raise RuntimeError(f'Navigation overlay changed: {name}: {before[:90]}')
        text=text.replace(before,after)
    if name=='include/inde/ui/main_window.hpp':
        text='#include "focused_navigation.hpp"\n'+text
        replace('  void build_ui();', '''  void setup_focused_navigation();
  void open_navigation();
  void close_navigation();
  void navigation_choose(const std::string &);
  void navigation_return();
  void apply_focused_pages();
  bool before_workspace_change(WorkspaceId);
  void load_navigation_memory();
  void append_navigation_preferences(std::map<std::string,std::string> &);
  std::string navigation_route() const;
  ViewState navigation_snapshot();
  void restore_navigation_snapshot(const ViewState &);
  FocusedNavigation navigation_menu_;
  std::uint64_t navigation_token_{};
  std::optional<ViewState> navigation_origin_,navigation_open_origin_,file_navigation_snapshot_;
  void resume_navigation_after_file_task();
  std::map<std::string,ViewState> navigation_memory_;
  std::string navigation_project_,navigation_destination_;
  bool navigation_restore_{};
  Glib::RefPtr<Gtk::EventControllerKey> navigation_keys_;
  GWeakRef navigation_focus_{};
  Glib::RefPtr<Gtk::TextBuffer> navigation_buffer_;
  int navigation_cursor_{},navigation_bound_{};
  Gtk::Label *navigation_hint_{};
  bool navigation_hint_delivered_{};
  void build_ui();''')
    elif name=='include/inde/ui/writing_workspace.hpp':
        replace('private:', 'private:\n  friend class MainWindow;\n  bool focused_page_{true},context_instruments_{};')
    elif name=='src/ui/writing_workspace_search.cpp':
        replace('  find_panel_.append(find_word_);', '  find_panel_.append(find_word_);\n  auto *objects=Gtk::make_managed<Gtk::Button>("Pesquisar também nos objetos…");objects->set_name("editor-find-objects");find_panel_.append(*objects);objects->signal_clicked().connect([this]{if(object_editor_)object_editor_->open_object_search(find_query_.get_text().raw());});')
    elif name=='src/ui/main_window_keyboard.cpp':
        replace('*this, commands_button_,', '*this, header_,')
    elif name=='src/ui/main_window.cpp':
        replace('    workspace_shell_.refresh_vocabulary();', '    workspace_shell_.refresh_vocabulary();\n    apply_focused_pages();')
        replace('  setup_keyboard();', '  setup_keyboard();\n  setup_focused_navigation();')
        replace('MainWindow::~MainWindow() {', 'MainWindow::~MainWindow() { if(navigation_token_)modal_host_.dismiss_dialog(navigation_token_);g_weak_ref_clear(&navigation_focus_);')
        replace('  const auto group = project_preference_group(current->manifest().project_id);', '  load_navigation_memory();\n  const auto group = project_preference_group(current->manifest().project_id);')
        replace('add_action("toggle-menubar", [this] { menu_bar_.set_visible(!menu_bar_.get_visible()); });', 'add_action("toggle-menubar", [this] { open_navigation(); });')
        replace('  auto workspace = WorkspaceId::Writing;', '  auto workspace = service_.catalog().works.empty()?WorkspaceId::Catalog:WorkspaceId::Writing;')
        replace('try { restore_context(parse_view_state(context));return; }', 'try { restore_context(parse_view_state(context));\n        const auto saved=navigation_memory_.find(navigation_destination_);\n        if(navigation_destination_.starts_with("publication/") && saved!=navigation_memory_.end()) {const auto snapshot=saved->second;Glib::signal_idle().connect_once(sigc::track_obj([this,snapshot]{try{restore_navigation_snapshot(snapshot);}catch(const std::exception &e){show_error("Localização indisponível",e);}},*this));}\n        return; }')
        replace('void MainWindow::show_workspace(WorkspaceId workspace) {', 'void MainWindow::show_workspace(WorkspaceId workspace) {\n  if(!before_workspace_change(workspace))return;')
        replace('  remember_context();\n  maximize_idle_.disconnect();', '  apply_focused_pages();\n  remember_context();\n  maximize_idle_.disconnect();')
        replace('  refresh_workspace(workspace);\n  context_warning_.clear();', '''  if(service_.current()&&!restoring_context_&&workspace!=workspace_shell_.current()) {
    const auto key=std::string(workspace_name(workspace_shell_.current()));
    const auto snapshot=capture_context();if(snapshot.as_object().contains(key))pending_views_[key]=snapshot.at(key);
  }
  refresh_workspace(workspace);
  context_warning_.clear();''')
        replace('bool MainWindow::on_close_request() {', 'bool MainWindow::on_close_request() {\n  if(navigation_token_){close_navigation();return true;}\n  if(stack_.get_visible_child_name()=="publication" && publication_page_ && !publication_page_->can_leave())return true;')
        replace('void MainWindow::set_focus_mode(bool focused) {', 'void MainWindow::set_focus_mode(bool focused) {')
        pos=text.index('void MainWindow::set_focus_mode(bool focused) {');end=text.index('\n}',pos)
        text=text[:end]+'\n  apply_focused_pages();'+text[end:]
    elif name=='src/ui/main_window_context.cpp':
        replace('  builder_return_.set_visible(visible);', '  (void)visible;builder_return_.set_visible(false);')
        replace('{"writing",writing},{"planning",planning},{"editorial",editorial},{"review",review},{"comic",pending_views_.contains("comic")?pending_views_.at("comic"):comic_workspace_.capture_view()}',
                '{"writing",writing},{"planning",planning},{"editorial",editorial},{"review",review},{"comic",pending_views_.contains("comic")?pending_views_.at("comic"):comic_workspace_.capture_view()},\n    {"catalog",pending_views_.contains("catalog")?pending_views_.at("catalog"):catalog_workspace_.capture_view()},\n    {"graphs",pending_views_.contains("graphs")?pending_views_.at("graphs"):graphs_workspace_.capture_view()},\n    {"cartography",pending_views_.contains("cartography")?pending_views_.at("cartography"):cartography_workspace_.capture_view()}')
        replace('    else if(target==WorkspaceId::Comic)comic_workspace_.restore_view(value);', '    else if(target==WorkspaceId::Comic)comic_workspace_.restore_view(value);\n    else if(target==WorkspaceId::Catalog)catalog_workspace_.restore_view(value);\n    else if(target==WorkspaceId::Graphs)graphs_workspace_.restore_view(value);\n    else if(target==WorkspaceId::Cartography)cartography_workspace_.restore_view(value);')
        replace('  restoring_context_=true;', '  for(const auto *key:{"catalog","graphs","cartography"})if(v.as_object().contains(key))pending_views_[key]=v.at(key);\n  restoring_context_=true;')
        text=text.replace('Mapas e gráficos guardam somente a tarefa, não seus filtros internos.', 'Mapas, Cronologia e Obras também conservam seu contexto de visualização.')
    return text

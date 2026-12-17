#include "text_prediction_popup.hpp"
#include "inde/ui/overlay_dialog.hpp"
#include "inde/ui/main_window.hpp"
#include "inde/ui/ui_preferences.hpp"
#include "inde/ui/application_theme.hpp"
#include "object_native_ui.hpp"
#include "publication_ui.hpp"
#include "attribute_growth_ui.hpp"
#include "cartography/workspace_integration.hpp"
#include <algorithm>
#include <utility>
namespace inde::ui {
namespace {
std::string area_label(const std::string &route) {
  if(route.starts_with("writing"))return "a escrita";
  if(route.starts_with("planning"))return "o planejamento";
  if(route=="cartography")return "o mapa";
  if(route=="graphs")return "a cronologia";
  if(route=="comic")return "o Comic";
  if(route=="editorial")return "o manuscrito";
  if(route.starts_with("publication"))return "a publicação";
  if(route=="review")return "a revisão";
  return "Obras";
}
std::string owner_key(const std::string &route) {
  return route.substr(0,route.find('/'));
}
}
void MainWindow::setup_focused_navigation() {
  g_weak_ref_init(&navigation_focus_,nullptr);
  navigation_hint_=Gtk::make_managed<Gtk::Label>("Pressione F2 ou clique na roda do mouse para navegar pelo INDE");
  navigation_hint_->set_name("native-navigation-onboarding");
  navigation_hint_->add_css_class("accent");navigation_hint_->set_visible(false);
  catalog_workspace_.catalog_content_.prepend(*navigation_hint_);
  Glib::signal_timeout().connect(sigc::track_obj([this]{if(!navigation_hint_delivered_&&service_.current()&&workspace_shell_.current()==WorkspaceId::Catalog&&!service_.catalog().works.empty())apply_focused_pages();return true;},*this),2000);
  planning_workspace_.page_choices_button_.set_name("native-planning-pages");
  planning_workspace_.history_back_button_.set_name("native-planning-back");
  planning_workspace_.history_forward_button_.set_name("native-planning-forward");
  planning_workspace_.search_.set_name("native-planning-search");
  planning_workspace_.search_.signal_activate().connect([this]{
    try{planning_workspace_.refresh_entities();if(!planning_workspace_.page_.empty())planning_workspace_.select_entity(planning_workspace_.page_.front().id);}
    catch(const std::exception &e){show_error("Não foi possível abrir o elemento",e);}
  });
  navigation_menu_.activate=[this](const std::string &id){
    // Do not destroy/reparent the emitting button inside its clicked signal.
    Glib::signal_idle().connect_once(sigc::track_obj([this,id]{navigation_choose(id);},*this));
  };
  navigation_menu_.dismiss=[this]{close_navigation();};
  navigation_keys_=Gtk::EventControllerKey::create();
  navigation_keys_->set_propagation_phase(Gtk::PropagationPhase::CAPTURE);
  navigation_keys_->signal_key_pressed().connect([this](guint key,guint,Gdk::ModifierType mods){
    if(key==GDK_KEY_F2 && shortcut_modifiers(mods)==0){
      if(navigation_token_)close_navigation();else open_navigation();return true;
    }
    return navigation_token_ && navigation_menu_.key(key,mods);
  },false);
  add_controller(navigation_keys_);
  auto mouse_navigation=Gtk::GestureClick::create();
  mouse_navigation->set_button(GDK_BUTTON_MIDDLE);
  mouse_navigation->set_propagation_phase(Gtk::PropagationPhase::CAPTURE);
  mouse_navigation->signal_pressed().connect([this,gesture=mouse_navigation.get()](int,double,double){
    if(!navigation_token_ && (file_task_ || modal_host_.has_dialog() || writing_workspace_.composing_input() || comic_workspace_.composing_input()))return;
    // Claim before presenting the overlay: text widgets must not paste the
    // primary selection or move the caret as a side effect of this shortcut.
    gesture->set_state(Gtk::EventSequenceState::CLAIMED);
    if(navigation_token_)close_navigation();else open_navigation();
  });
  add_controller(mouse_navigation);
  add_action("focused-navigation",[this]{open_navigation();});
  keyboard_->add({"focused-navigation","Navegar pelo INDE","Navegação","F2",{},[](Gtk::Widget *){return true;},{},[this]{open_navigation();}});
  apply_focused_pages();
}
std::string MainWindow::navigation_route() const {
  if(stack_.get_visible_child_name()=="publication")return "publication/"+std::to_string(publication_page_?publication_page_->page():0);
  const auto area=std::string(workspace_name(workspace_shell_.current()));
  if(area=="planning"){const auto page=planning_workspace_.capture_view().at("page").as_string();return area+"/"+(page=="detail"?"explorer":page);}
  if(area=="writing")return area+"/"+(writing_workspace_.current_document_id().empty()?"library":"editor");
  return area;
}
ViewState MainWindow::navigation_snapshot() {
  if(!service_.current())throw std::runtime_error("Abra um Projeto primeiro");
  return ViewState::Object{{"version",1},{"project",service_.current()->manifest().project_id},
    {"route",navigation_route()},{"context",serialize_view(capture_context())},
    {"publication",publication_page_?serialize_view(publication_page_->capture_view()):std::string{}}};
}
void MainWindow::open_navigation() {
  if(file_task_ || modal_host_.has_dialog() || writing_workspace_.composing_input() || comic_workspace_.composing_input())return;
  try {
    writing_workspace_.position_restore_.disconnect();
    writing_workspace_.close_inline_suggestions();
    // Opening a document from the Library starts a writing task. A previous
    // trip to the Library must not become the origin of its later consultations.
    if(navigation_destination_=="writing/library" && navigation_route()=="writing/editor")navigation_origin_.reset();
    if(builder_return_context_ && service_.current()) {
      const auto &context=*builder_return_context_;const auto area=context.at("workspace").as_string();
      const auto route=area=="writing"?area+"/"+(view_id(context.at("writing").at("document"))?"editor":"library"):area=="planning"?area+"/"+context.at("planning").at("page").as_string():area;
      navigation_origin_=ViewState::Object{{"version",1},{"project",service_.current()->manifest().project_id},{"route",route},{"context",serialize_view(context)},{"publication",""}};
    }
    navigation_open_origin_=service_.current()?std::optional(navigation_snapshot()):std::nullopt;
    g_weak_ref_set(&navigation_focus_,get_focus()?G_OBJECT(get_focus()->gobj()):nullptr);
    navigation_buffer_.reset();
    if(auto *view=dynamic_cast<Gtk::TextView *>(get_focus())){navigation_buffer_=view->get_buffer();navigation_cursor_=navigation_buffer_->get_iter_at_mark(navigation_buffer_->get_insert()).get_offset();navigation_bound_=navigation_buffer_->get_iter_at_mark(navigation_buffer_->get_selection_bound()).get_offset();}
    std::vector<FocusedNavigation::Entry> tools;
    if(service_.current() && workspace_shell_.current()==WorkspaceId::Writing && stack_.get_visible_child_name()!="publication") {
      if(!writing_workspace_.current_document_id().empty())tools={{"tools/text","Texto","Fonte e formatação"},{"tools/semantic","Semântica","Marcações, Linguística e Vínculos"},{"tools/structure","Estrutura","Parágrafos e alternativas"},{"tools/composition","Composição","Matemática, tabelas, objetos e fórmulas"},{"tools/find","Localizar / substituir",""},{"document","Arquivo do documento","Organização, exportação e recuperação",true},{"tools/properties","Propriedades",""},{"tools/hide","Recolher instrumentos",""}};
      else tools={{"tools/new","Novo documento",""}};
    }
    if(service_.current() && workspace_shell_.current()==WorkspaceId::Cartography)tools={{"map/composition","Composição cartográfica",""},{"map/regional","Região vetorial",""},{"map/legacy","Planeta clássico",""}};
    const bool resume=navigation_origin_ && service_.current() && navigation_origin_->at("project").as_string()==service_.current()->manifest().project_id;
    navigation_menu_.reset(service_.current()?service_.current()->manifest().name+" · "+area_label(navigation_route()):"INDE",resume?area_label(navigation_origin_->at("route").as_string()):std::string{},resume,tools);
    navigation_token_=modal_host_.present_dialog("Navegação · F2 ou roda do mouse","",navigation_menu_,{},[this](int){navigation_token_=0;});
  }catch(const std::exception &error){show_error("Navegação indisponível",error);}
}
void MainWindow::close_navigation() {
  const auto token=navigation_token_;navigation_token_=0;if(token)modal_host_.dismiss_dialog(token);
  if(auto *raw=g_weak_ref_get(&navigation_focus_)) {
    auto *widget=GTK_WIDGET(raw);
    if(gtk_widget_get_mapped(widget)&&gtk_widget_get_sensitive(widget))gtk_widget_grab_focus(widget);
    g_object_unref(raw);
  }
  if(navigation_buffer_){const auto count=navigation_buffer_->get_char_count();navigation_buffer_->select_range(navigation_buffer_->get_iter_at_offset(std::min(navigation_cursor_,count)),navigation_buffer_->get_iter_at_offset(std::min(navigation_bound_,count)));navigation_buffer_.reset();}
}
void MainWindow::restore_navigation_snapshot(const ViewState &snapshot) {
  if(!service_.current() || snapshot.at("project").as_string()!=service_.current()->manifest().project_id)
    throw std::runtime_error("Localização pertence a outro Projeto");
  const auto route=snapshot.at("route").as_string();
  if(route.starts_with("publication/")) {
    show_publication();
    if(publication_page_ && stack_.get_visible_child_name()=="publication") {
      const auto &raw=snapshot.at("publication").as_string();if(!raw.empty())publication_page_->restore_view(parse_view_state(raw));
    }
  } else {
    const auto origin=parse_view_state(snapshot.at("context").as_string());
    auto merged=capture_context().as_object();const auto key=owner_key(route);
    if(!origin.as_object().contains(key))throw std::runtime_error("Ambiente da localização não disponível");
    merged[key]=origin.at(key);merged["workspace"]=key;
    navigation_restore_=true;
    try{restore_context(merged);}catch(...){navigation_restore_=false;throw;}
    navigation_restore_=false;
  }
  navigation_destination_=route;apply_focused_pages();remember_context();
}
void MainWindow::navigation_return() {
  if(!navigation_origin_)return;
  const auto origin=*navigation_origin_;
  restore_navigation_snapshot(origin);
  if(navigation_route()==origin.at("route").as_string()){navigation_origin_.reset();builder_return_context_.reset();builder_return_.set_visible(false);remember_context();}
}
void MainWindow::navigation_choose(const std::string &id) {
  close_navigation();
  try {
    if(stack_.get_visible_child_name()=="publication" && publication_page_ &&
       !id.starts_with("action/theme-") && !publication_page_->can_leave())return;
    if(workspace_shell_.current()==WorkspaceId::Cartography&&!cartography_navigation_ready(cartography_workspace_))throw std::runtime_error("Aplique ou cancele a edição do mapa antes de navegar.");
    if(id=="help") {
      auto *dialog=new OverlayDialog("Ajuda de navegação",*this,true);
      dialog->set_secondary_text("F2 ou o clique da roda do mouse abre e fecha a navegação. Escolha uma área pelos números ou com o mouse. Esc volta um nível; na raiz fecha.\n\nF2 → 2 → 2 abre Personagens e mundo. Pesquise um nome e pressione Enter para abrir a primeira ficha. F2 → 0 retoma a origem da consulta.\n\nAs abas e os instrumentos ficam visíveis na própria página. F2 → I é um acesso alternativo. Na escrita, Texto, Semântica, Estrutura e Composição trabalham sobre a mesma folha. Ctrl+F localiza no texto; a busca também oferece uma consulta aos objetos.\n\nCada projeto conserva suas próprias vistas no perfil local. Retomar uma vista preserva as edições feitas durante a consulta. Salve normalmente com Ctrl+S. Aplique ou cancele os formulários em edição antes de mudar de ambiente.");
      dialog->add_button("Fechar",Gtk::ResponseType::CLOSE);dialog->show();return;
    }
    if(id=="prediction-settings"){show_prediction_settings(*this,writing_workspace_.prediction_engine_);return;}
    if(workspace_shell_.current()==WorkspaceId::Planning&&!planning_workspace_.temporal_library_.navigation_ready())throw std::runtime_error("Salve o formulário de Tempo ou volte à biblioteca de calendários antes de navegar.");
    if(id=="resume"){navigation_return();return;}
    if(id.starts_with("action/")){activate_action("win."+id.substr(7));apply_focused_pages();return;}
    if(!service_.current())throw std::runtime_error("Abra ou crie um Projeto pelo menu Projeto");
    if(id.starts_with("tools/")) {
      const auto tool=id.substr(6);
      if(tool=="new"){writing_workspace_.create_document();return;}
      if(tool=="organization"){writing_workspace_.edit_document_organization();return;}
      if(tool=="export"){writing_workspace_.export_document();return;}
      if(tool=="recovery"){writing_workspace_.show_recovery_records();return;}
      if(tool=="placement"){const auto placement=writing_workspace_.placement_.get_active_id().raw();if(!placement.empty()&&placement!="none")writing_workspace_.signal_editorial_source_requested_.emit(placement);return;}
      if(tool=="delete"){writing_workspace_.delete_document();return;}
      if(tool=="find")writing_workspace_.open_find(false);
      else if(tool=="document")writing_workspace_.editor_file_menu_.popup();
      else if(tool=="properties")writing_workspace_.toggle_tools();
      else{writing_workspace_.context_instruments_=tool!="hide";writing_workspace_.editor_ribbon_compact_=tool=="hide";if(tool!="hide")writing_workspace_.set_editor_specialization(tool,false);writing_workspace_.refresh_editor_chrome();}
      return;
    }
    if(workspace_shell_.current()==WorkspaceId::Cartography&&!cartography_navigation_ready(cartography_workspace_))throw std::runtime_error("Aplique ou cancele a edição do mapa antes de navegar.");
    if(id=="growth"){show_attribute_growth(*this,service_);return;}
    if(navigation_open_origin_ && (!navigation_origin_ || owner_key(navigation_open_origin_->at("route").as_string())!=owner_key(id)))navigation_origin_=navigation_open_origin_;
    builder_return_context_.reset();
    if(navigation_open_origin_)navigation_memory_[navigation_open_origin_->at("route").as_string()]=*navigation_open_origin_;
    const auto known=navigation_memory_.find(id);
    if(known!=navigation_memory_.end()){restore_navigation_snapshot(known->second);return;}
    if(id.starts_with("publication/")) {
      show_publication();if(publication_page_ && stack_.get_visible_child_name()=="publication")publication_page_->show_page(std::stoi(id.substr(12)));
    } else if(id.starts_with("planning/")) {
      show_workspace(WorkspaceId::Planning);if(workspace_shell_.current()!=WorkspaceId::Planning || modal_host_.has_dialog())return;
      const auto page=id.substr(9);
      if(page=="narrative")planning_workspace_.show_narrative_page();
      else if(page=="explorer"){planning_workspace_.show_explorer_page();planning_workspace_.search_.grab_focus();}
      else if(page=="relations")planning_workspace_.show_relations_page();
      else if(page=="time")planning_workspace_.show_time_page();
      else if(page=="temporal-library")planning_workspace_.show_temporal_library();
    } else if(id.starts_with("writing/")) {
      show_workspace(WorkspaceId::Writing);if(workspace_shell_.current()!=WorkspaceId::Writing || modal_host_.has_dialog())return;
      if(id=="writing/library")writing_workspace_.show_library();
      else if(writing_workspace_.current_document_id().empty()) {
        const auto saved=navigation_memory_.find("writing/editor");
        if(saved!=navigation_memory_.end())restore_navigation_snapshot(saved->second);else writing_workspace_.show_library();
      }
    } else if(id.starts_with("map/")) {
      show_workspace(WorkspaceId::Cartography);cartography_workspace_.show_navigation_page(id.substr(4));
    } else {
      const std::map<std::string,WorkspaceId> targets{{"catalog",WorkspaceId::Catalog},{"review",WorkspaceId::Review},{"editorial",WorkspaceId::Editorial},{"graphs",WorkspaceId::Graphs},{"cartography",WorkspaceId::Cartography},{"comic",WorkspaceId::Comic}};
      const auto found=targets.find(id);if(found==targets.end())throw std::runtime_error("Destino não disponível");show_workspace(found->second);
    }
    navigation_destination_=navigation_route();apply_focused_pages();remember_context();
  }catch(const std::exception &error){show_error("Não foi possível navegar",error);}
}
bool MainWindow::before_workspace_change(WorkspaceId destination) {
  if(workspace_shell_.current()==WorkspaceId::Planning&&!planning_workspace_.temporal_library_.navigation_ready()){status_bar_.set_text("Salve o formulário de Tempo ou volte à biblioteca de calendários antes de navegar.");return false;}
  if(workspace_shell_.current()==WorkspaceId::Planning&&destination!=WorkspaceId::Planning&&!planning_workspace_.projection_ready()){status_bar_.set_text("Salve ou descarte a Projeção narrativa antes de navegar.");return false;}
  if(workspace_shell_.current()==WorkspaceId::Cartography&&destination!=WorkspaceId::Cartography&&!cartography_navigation_ready(cartography_workspace_)){status_bar_.set_text("Aplique ou cancele a edição do mapa antes de navegar.");return false;}
  if(stack_.get_visible_child_name()=="publication") {
    if(publication_page_ && !publication_page_->can_leave())return false;
    if(service_.current()&&!restoring_context_)navigation_memory_[navigation_route()]=navigation_snapshot();
    stack_.set_visible_child("project");
  }
  return true;
}
void MainWindow::load_navigation_memory() {
  if(!service_.current())return;
  const auto project=service_.current()->manifest().project_id;
  if(navigation_project_==project)return;
  navigation_project_=project;navigation_memory_.clear();navigation_origin_.reset();navigation_open_origin_.reset();
  const auto group=project_preference_group(project);
  navigation_hint_delivered_=ui_preference(group,"navigation-hint-v1")=="shown";
  const auto prefs=ui_preferences(group,{"navigation-memory-v1","navigation-origin-v1","navigation-active-v1"});
  navigation_destination_=prefs.at("navigation-active-v1");
  const auto &raw=prefs.at("navigation-memory-v1");
  if(!raw.empty())try {
    if(raw.size()>512*1024)throw std::runtime_error("Memória de navegação excede o limite");
    const auto memory=persistence::json::parse(raw);
    if(memory.as_object().size()>48)throw std::runtime_error("Muitos destinos salvos");
    for(const auto &[route,value]:memory.as_object()) {
      const auto snapshot=parse_view_state(value.as_string());
      if(snapshot.at("project").as_string()==project && snapshot.at("route").as_string()==route)navigation_memory_[route]=snapshot;
    }
    const auto &origin=prefs.at("navigation-origin-v1");
    if(!origin.empty()){auto snapshot=parse_view_state(origin);if(snapshot.at("project").as_string()==project)navigation_origin_=std::move(snapshot);}
  }catch(const std::exception &error){status_bar_.set_text(std::string("Memória anterior indisponível: ")+error.what());}
}
void MainWindow::append_navigation_preferences(std::map<std::string,std::string> &values) {
  if(!service_.current() || navigation_project_!=service_.current()->manifest().project_id)return;
  if(file_task_&&file_navigation_snapshot_)navigation_memory_[file_navigation_snapshot_->at("route").as_string()]=*file_navigation_snapshot_;
  else if(!modal_host_.has_dialog()&&!file_task_&&!restoring_context_)navigation_memory_[navigation_route()]=navigation_snapshot();
  ViewState::Object routes;
  for(const auto &[route,snapshot]:navigation_memory_)routes.emplace(route,serialize_view(snapshot));
  values["navigation-memory-v1"]=serialize_view(routes);
  values["navigation-origin-v1"]=navigation_origin_?serialize_view(*navigation_origin_):std::string{};
  values["navigation-active-v1"]=file_task_&&file_navigation_snapshot_?file_navigation_snapshot_->at("route").as_string():navigation_route();
}
void MainWindow::resume_navigation_after_file_task() {
  auto saved=std::exchange(file_navigation_snapshot_,{});
  if(!saved||!service_.current()||saved->at("project").as_string()!=service_.current()->manifest().project_id)return;
  if(saved->at("route").as_string()=="writing/editor"&&workspace_shell_.current()==WorkspaceId::Writing) {
    try{const auto context=parse_view_state(saved->at("context").as_string());writing_workspace_.restore_view(context.at("writing"));}catch(const std::exception &e){status_bar_.set_text(std::string("Posição após salvar indisponível: ")+e.what());}
  }
}
void MainWindow::apply_focused_pages() {
  workspace_shell_.area_selector().set_visible(false);
  for(Gtk::Widget *w:std::vector<Gtk::Widget *>{&new_button_,&open_button_,&save_button_,&save_as_button_,&close_button_,&publication_button_,&commands_button_,&focus_button_,&appearance_menu_,&application_menu_,&menu_bar_,&builder_return_,&removal_return_})w->set_visible(false);
  // Local tabs, instruments and page history belong to their own workspaces.
  writing_workspace_.refresh_editor_chrome();
  if(navigation_hint_) {
    const bool ready=service_.current()&&!service_.catalog().works.empty()&&!service_.catalog().intellectual_properties.empty();
    const bool show=ready&&!navigation_hint_delivered_&&workspace_shell_.current()==WorkspaceId::Catalog;
    if(show)navigation_hint_->set_visible(true);else if(workspace_shell_.current()!=WorkspaceId::Catalog)navigation_hint_->set_visible(false);
    if(show){navigation_hint_delivered_=true;set_ui_preference(project_preference_group(service_.current()->manifest().project_id),"navigation-hint-v1","shown");}
  }
}
} // namespace inde::ui

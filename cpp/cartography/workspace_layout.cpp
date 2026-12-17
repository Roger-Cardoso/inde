#include "unified_workspace.hpp"
#include "inde/ui/accessibility.hpp"
#include <algorithm>
#include <array>
#include <stdexcept>
namespace inde::ui {
namespace {
using namespace carto;
// Retain a managed widget across parent removal; authoring state and signal
// connections stay on the same widgets, with no duplicated command handlers.
void move(Gtk::Widget &w, Gtk::Box &destination, bool with_label=false) {
  auto *parent=dynamic_cast<Gtk::Box *>(w.get_parent());
  if (!parent) throw std::runtime_error("Controle cartográfico sem grupo de origem.");
  auto *caption=with_label ? dynamic_cast<Gtk::Label *>(w.get_prev_sibling()) : nullptr;
  g_object_ref(w.gobj());
  if (caption) {g_object_ref(caption->gobj());parent->remove(*caption);destination.append(*caption);g_object_unref(caption->gobj());}
  parent->remove(w);destination.append(w);g_object_unref(w.gobj());
  if (auto *button=dynamic_cast<Gtk::Button *>(&w))
    if (auto *l=dynamic_cast<Gtk::Label *>(button->get_child())) {
      l->set_wrap(true);l->set_wrap_mode(Pango::WrapMode::WORD_CHAR);l->set_max_width_chars(29);
    }
  if (caption) {caption->set_wrap(true);caption->set_max_width_chars(38);}
}
void fields(Gtk::Box &box,std::initializer_list<Gtk::Widget *> widgets) {
  for (auto *w:widgets) move(*w,box,true);
}
void controls(Gtk::Box &box,std::initializer_list<Gtk::Widget *> widgets) {
  for (auto *w:widgets) move(*w,box);
}
Gtk::Box &page(Gtk::Stack &stack,const std::string &id,const std::string &title) {
  auto *box=Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL,10);
  stack.add(*box,id,title);return *box;
}
Gtk::Box &fold(Gtk::Box &host,const std::string &title) {
  auto *expander=Gtk::make_managed<Gtk::Expander>(title);
  auto *box=Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL,8);
  box->set_margin_top(8);expander->set_child(*box);host.append(*expander);return *box;
}
void wrap_buttons(Gtk::Widget &root) {
  if (auto *b=dynamic_cast<Gtk::Button *>(&root))
    if (auto *l=dynamic_cast<Gtk::Label *>(b->get_child())) {
      l->set_wrap(true);l->set_wrap_mode(Pango::WrapMode::WORD_CHAR);
      l->set_max_width_chars(29);
    }
  for (auto *c=root.get_first_child();c;c=c->get_next_sibling()) wrap_buttons(*c);
}
}
std::string UnifiedCartographyWorkspace::workspace_page() const {
  return workspace_pages_.get_visible_child_name();
}
void UnifiedCartographyWorkspace::show_workspace_page(const std::string &name) {
  show_details(true);
  if (!layout_ready_) return;
  workspace_pages_.set_visible_child(real_active_ && name!="layers" ? "layers" : name);
  if (auto a=scroll_.get_vadjustment()) a->set_value(0);
}
void UnifiedCartographyWorkspace::show_layer_task(carto::MapTheme theme,const std::string &task) {
  open_layer(theme);
  if (layer_tasks_.contains(theme)) layer_tasks_.at(theme)->set_visible_child(task);
  if (auto a=scroll_.get_vadjustment()) a->set_value(0);
}
void UnifiedCartographyWorkspace::organize_workspace() {
  using namespace carto;
  add_css_class("cartography-workspace");
  auto css=Gtk::CssProvider::create();
  css->load_from_data(R"CSS(
.cartography-workspace { border-spacing: 0; }
.cartography-workspace .carto-header { padding: 8px 10px; border-bottom: 1px solid alpha(@inde_fg,0.10); }
.cartography-workspace .carto-panel { padding: 12px; border-left: 1px solid alpha(@inde_fg,0.12); background: @inde_surface; }
.cartography-workspace .carto-navigation { padding: 5px; border-radius: 10px; background: @inde_surface; border: 1px solid alpha(@inde_fg,0.16); }
.cartography-workspace .carto-preview { padding: 8px 12px; background: alpha(@inde_accent,0.12); border-bottom: 1px solid alpha(@inde_accent,0.30); }
.cartography-workspace .carto-tool { padding: 6px 10px; border-radius: 8px; background: @inde_surface; border: 1px solid alpha(@inde_fg,0.15); }
.cartography-workspace .carto-status { padding: 4px 10px; font-size: 0.9em; }
.cartography-workspace stackswitcher button { min-width: 0; padding: 7px 8px; }
.cartography-workspace stackswitcher button:checked { background: alpha(@inde_accent,0.12); border-color: @inde_accent; font-weight: 600; }
)CSS");
  Gtk::StyleProvider::add_provider_for_display(get_display(),css,GTK_STYLE_PROVIDER_PRIORITY_APPLICATION+1);
  toolbar_.add_css_class("carto-header");
  toolbar_.set_spacing(8);
  generator_button_.add_css_class("suggested-action");
  generator_button_.set_tooltip_text("Preparar uma alternativa ou derivar o mundo atual");
  details_button_.set_tooltip_text("Abrir ou recolher o painel cartográfico (F9)");
  for (auto *cell:worlds_.get_cells()) if (auto *t=dynamic_cast<Gtk::CellRendererText *>(cell)) {
    t->property_ellipsize()=Pango::EllipsizeMode::MIDDLE;t->property_max_width_chars()=36;
  }
  worlds_.set_size_request(160,-1);
  view_toolbar_.add_css_class("carto-navigation");
  view_toolbar_.set_halign(Gtk::Align::START);view_toolbar_.set_valign(Gtk::Align::END);
  view_toolbar_.set_margin_start(12);view_toolbar_.set_margin_bottom(48);
  map_overlay_.add_overlay(view_toolbar_);
  view_toolbar_.set_spacing(4);
  plus_.set_tooltip_text("Aproximar o mapa");minus_.set_tooltip_text("Afastar o mapa");
  set_accessible_label(plus_,"Aproximar mapa");set_accessible_label(minus_,"Afastar mapa");
  status_.add_css_class("carto-status");status_.set_lines(2);status_.set_max_width_chars(110);
  panel_shell_.add_css_class("carto-panel");panel_shell_.set_size_request(344,-1);
  auto *panel_header=Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL,8);
  panel_title_.set_xalign(0);panel_title_.set_hexpand(true);panel_title_.add_css_class("title-4");
  close_panel_.set_icon_name("window-close-symbolic");close_panel_.add_css_class("flat");
  close_panel_.set_tooltip_text("Recolher painel (F9)");set_accessible_label(close_panel_,"Recolher painel cartográfico");
  close_panel_.signal_clicked().connect([this]{show_details(false);});
  view_options_.set_icon_name("emblem-system-symbolic");
  view_options_.set_tooltip_text("Qualidade da exibição");set_accessible_label(view_options_,"Opções de exibição do mapa");
  auto *quality_label=Gtk::make_managed<Gtk::Label>("Qualidade da exibição");quality_label->set_xalign(0);
  view_options_box_.set_margin(12);view_options_box_.append(*quality_label);
  display_quality_.append("0","Leve");display_quality_.append("1","Nítida");display_quality_.append("2","Detalhada");display_quality_.set_active_id("1");
  set_accessible_label(display_quality_,"Qualidade da exibição");view_options_box_.append(display_quality_);
  auto *quality_note=Gtk::make_managed<Gtk::Label>("Ajusta a nitidez e o detalhe de desenho. A geografia e as edições permanecem as mesmas.");
  quality_note->set_wrap(true);quality_note->set_max_width_chars(32);view_options_box_.append(*quality_note);
  view_options_popover_.set_child(view_options_box_);view_options_.set_popover(view_options_popover_);
  display_quality_.signal_changed().connect([this]{
    if(loading_ || display_quality_.get_active_id().empty())return;
    try {
      view_.display_quality=std::stoi(display_quality_.get_active_id());
      for(auto *before:{&before_generation_,&before_ecology_,&before_hydro_})if(*before)(*before)->display_quality=view_.display_quality;
      const auto saved=before_generation_?*before_generation_:before_ecology_?*before_ecology_:before_hydro_?*before_hydro_:view_;
      if(!project_path_.empty() && !world_id_.empty())Repository(project_path_).save_view(world_id_,saved);
      queue();
    }catch(const std::exception &e){report(e);}
  });
  panel_header->append(panel_title_);panel_header->append(view_options_);panel_header->append(close_panel_);
  panel_shell_.prepend(workspace_tabs_);panel_shell_.prepend(*panel_header);
  workspace_tabs_.set_stack(workspace_pages_);workspace_tabs_.set_halign(Gtk::Align::FILL);
  scroll_.set_hexpand(true);scroll_.set_vexpand(true);
  sidebar_.set_spacing(12);sidebar_.set_margin_top(4);
  workspace_pages_.set_hhomogeneous(false);workspace_pages_.set_vhomogeneous(false);
  layer_pages_.set_hhomogeneous(false);layer_pages_.set_vhomogeneous(false);
  // Remove legacy long-form siblings and retain them as task pages.
  g_object_ref(generation_expander_.gobj());g_object_ref(native_tools_->gobj());
  sidebar_.remove(generation_expander_);sidebar_.remove(*native_tools_);
  for (const auto &spec:map_themes) {
    g_object_ref(theme_sections_.at(spec.id)->gobj());sidebar_.remove(*theme_sections_.at(spec.id));
  }
  sidebar_.append(workspace_pages_);
  workspace_pages_.add(layers_page_,"layers","Camadas");
  workspace_pages_.add(*native_tools_,"regions","Regiões");
  workspace_pages_.add(generation_expander_,"world","Mundo");
  g_object_unref(generation_expander_.gobj());g_object_unref(native_tools_->gobj());
  generation_expander_.set_label("Criar ou derivar mundo");generation_expander_.set_expanded(true);
  auto *layer_label=Gtk::make_managed<Gtk::Label>("Camada de trabalho");layer_label->set_xalign(0);
  layers_page_.append(*layer_label);layers_page_.append(layer_choice_);layers_page_.append(layer_visible_);
  set_accessible_label(layer_choice_,"Camada de trabalho");layers_page_.append(layer_pages_);
  for (const auto &spec:map_themes) {
    const auto id=std::to_string(static_cast<int>(spec.id));
    layer_choice_.append(id,std::string(spec.name));
    layer_pages_.add(*theme_sections_.at(spec.id),id);
    g_object_unref(theme_sections_.at(spec.id)->gobj());
    auto *box=dynamic_cast<Gtk::Box *>(theme_sections_.at(spec.id)->get_child());
    auto &about=fold(*box,"Sobre esta camada");move(*theme_info_.at(spec.id),about);
    theme_info_.at(spec.id)->add_css_class("dim-label");
  }
  auto tasks=[&](MapTheme theme,Gtk::Box &host) -> Gtk::Stack & {
    auto *stack=Gtk::make_managed<Gtk::Stack>();
    stack->set_hhomogeneous(false);stack->set_vhomogeneous(false);
    auto *switcher=Gtk::make_managed<Gtk::StackSwitcher>();switcher->set_stack(*stack);
    host.prepend(*stack);host.prepend(*switcher);layer_tasks_[theme]=stack;return *stack;
  };
  auto &eco=tasks(MapTheme::Biomes,*ecology_controls_);
  auto &eco_view=page(eco,"view","Vista");auto &eco_edit=page(eco,"edit","Editar");
  auto &eco_gen=page(eco,"generate","Gerar");auto &eco_history=page(eco,"history","Versões");
  fields(eco_view,{&ecology_view_,&ecology_opacity_});controls(eco_view,{&ecology_borders_});
  fields(eco_view,{&ecology_filter_});
  auto &legend=fold(eco_view,"Legenda de classificação");move(ecology_legend_,legend);
  auto *custom=Gtk::make_managed<Gtk::Button>("Personalizar biomas…");eco_view.append(*custom);
  custom->signal_clicked().connect([this]{show_layer_task(MapTheme::Biomes,"edit");
    eco_editor_section_->set_expanded(true);});
  // Category customization comes first, with area tools in a separate section.
  Gtk::Expander *category{};
  for (auto *w=eco_editor_->get_first_child();w;w=w->get_next_sibling())
    if (auto *e=dynamic_cast<Gtk::Expander *>(w);e && e->get_label()=="Personalizar categorias e regras") category=e;
  if (category) move(*category,eco_edit);
  move(*eco_editor_section_,eco_edit);eco_editor_section_->set_expanded(false);
  fields(eco_edit,{&ecology_name_,&ecology_note_});controls(eco_edit,{&ecology_selection_,&ecology_save_name_,&ecology_inspect_});
  fields(eco_gen,{&ecology_temperature_,&ecology_moisture_,&ecology_seasonality_,&ecology_wind_,&ecology_orography_});
  controls(eco_gen,{&ecology_preview_});ecology_preview_.add_css_class("suggested-action");
  fields(eco_history,{&ecology_versions_});controls(eco_history,{&ecology_restore_});
  auto &water=tasks(MapTheme::Hydro,*hydro_controls_);
  auto &water_view=page(water,"view","Vista");auto &water_edit=page(water,"edit","Editar");
  auto &water_gen=page(water,"generate","Gerar");auto &water_history=page(water,"history","Versões");
  controls(water_view,{&hydro_basins_,&hydro_dry_,&hydro_summary_,&hydro_inspect_,&hydro_selection_});
  fields(water_gen,{&hydro_area_,&hydro_runoff_,&hydro_depth_,&hydro_closed_rain_,&hydro_seasonality_});
  controls(water_gen,{&hydro_closed_,&hydro_preview_});hydro_preview_.add_css_class("suggested-action");
  auto *climate=Gtk::make_managed<Gtk::Button>("Ajustar clima de referência…");water_gen.append(*climate);
  climate->signal_clicked().connect([this]{show_layer_task(MapTheme::Biomes,"generate");});
  fields(water_edit,{&hydro_draw_,&hydro_name_,&hydro_mode_,&hydro_level_});
  controls(water_edit,{&hydro_fixed_,&hydro_guide_closed_,&hydro_guide_seasonal_,&hydro_add_,&hydro_import_});
  fields(water_edit,{&hydro_saved_});controls(water_edit,{&hydro_update_,&hydro_remove_});
  auto &condition=fold(water_edit,"Compatibilizar com o terreno");move(hydro_adjust_,condition);
  fields(water_history,{&hydro_versions_});controls(water_history,{&hydro_restore_});
  auto &relief=tasks(MapTheme::Relief,*relief_controls_);
  auto &relief_gen=page(relief,"generate","Gerar");auto &relief_edit=page(relief,"edit","Editar");
  fields(relief_gen,{&generation_algorithm_,&terrain_family_,&formation_strength_,&generation_height_});
  auto &morph=fold(relief_gen,"Modelagem das formações");
  fields(morph,{&formation_heading_,&slope_softening_,&ridge_detail_,&talus_strength_,&fluvial_strength_,&fine_relief_});
  controls(relief_gen,{&guide_vectors_});
  auto *prepare=Gtk::make_managed<Gtk::Button>("Preparar alternativa do mundo…");relief_gen.append(*prepare);
  prepare->signal_clicked().connect([this]{open_generator();});
  Gtk::Expander *terrain{};
  for (auto *w=relief_controls_->get_first_child();w;w=w->get_next_sibling())
    if (auto *e=dynamic_cast<Gtk::Expander *>(w)) terrain=e;
  if (terrain) {move(*terrain,relief_edit);terrain->set_expanded(true);}
  auto &depth=tasks(MapTheme::Depths,*depth_controls_);
  auto &depth_view=page(depth,"view","Vista");auto &depth_gen=page(depth,"generate","Gerar");
  controls(depth_view,{&depths_style_});fields(depth_gen,{&generation_depth_});
  auto *ocean=Gtk::make_managed<Gtk::Button>("Preparar alternativa do mundo…");depth_gen.append(*ocean);
  ocean->signal_clicked().connect([this]{open_generator();});
  // Keep generation fields above actions and group preservation decisions.
  auto *generation=dynamic_cast<Gtk::Box *>(generation_expander_.get_child());
  auto &preservation=fold(*generation,"Preservação e regiões");
  controls(preservation,{&copy_regions_,&preserve_locks_,&preserve_region_});
  move(fork_world_,*generation);generation->reorder_child_at_start(fork_world_);
  auto &generation_notes=fold(*generation,"Como funciona");move(generation_info_,generation_notes);
  // Move preview command after parameters; theme shortcuts lead to canonical layer tools.
  move(generation_preview_button_,*generation);generation_preview_button_.add_css_class("suggested-action");
  auto *settings=Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL,6);
  generation->append(*settings);
  for (const auto &[theme,name]:std::array<std::pair<MapTheme,const char *>,2>{{
      {MapTheme::Relief,"Configurar relevo"},{MapTheme::Depths,"Configurar oceano"}}}) {
    auto *button=Gtk::make_managed<Gtk::Button>(name);settings->append(*button);
    button->set_hexpand(true);button->signal_clicked().connect([this,theme]{show_layer_task(theme,"generate");});
  }
  // Region inspector keeps selection visible; detailed vertex editing is optional.
  auto &vertices=fold(*native_tools_,"Coordenadas e vértices");
  controls(vertices,{&editing_});fields(vertices,{&parts_,&vertices_,&x_,&y_});
  controls(vertices,{&units_,&coordinates_,&undo_button_,&redo_button_});
  auto &binding=fold(*native_tools_,"Vínculo com a narrativa");controls(binding,{&entity_,&unbind_});
  // Pending operations remain reviewable even with the panel closed or another tab open.
  preview_bar_.add_css_class("carto-preview");preview_title_.set_hexpand(true);
  preview_title_.set_xalign(0);preview_title_.set_wrap(true);preview_title_.set_max_width_chars(40);
  preview_bar_.append(preview_title_);preview_bar_.append(preview_actions_);
  preview_actions_.set_hhomogeneous(false);preview_actions_.set_vhomogeneous(false);
  auto pending=[&](const std::string &id,std::initializer_list<Gtk::Widget *> buttons) {
    auto *row=Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL,6);
    for (auto *button:buttons) move(*button,*row);
    preview_actions_.add(*row,id);
  };
  pending("world",{&generation_accept_,&generation_discard_});
  pending("ecology",{&ecology_apply_,&ecology_discard_});
  pending("hydro",{&hydro_apply_,&hydro_cancel_});
  pending("conditioning",{&hydro_adjust_apply_,&hydro_adjust_cancel_});
  pending("insertion",{&apply_,&discard_});
  pending("terrain",{&terrain_apply_});
  for (auto *b:{&generation_accept_,&ecology_apply_,&hydro_apply_,&hydro_adjust_apply_,&apply_,&terrain_apply_})
    b->add_css_class("suggested-action");
  // Shared discard is routed to the active native terrain preview as well.
  auto *cancel_terrain=Gtk::make_managed<Gtk::Button>("Descartar prévia");
  auto *terrain_row=dynamic_cast<Gtk::Box *>(preview_actions_.get_child_by_name("terrain"));
  terrain_row->append(*cancel_terrain);cancel_terrain->signal_clicked().connect([this]{discard_preview();});
  active_tool_bar_.add_css_class("carto-tool");active_tool_bar_.set_halign(Gtk::Align::START);
  active_tool_bar_.set_valign(Gtk::Align::START);active_tool_bar_.set_margin_start(12);active_tool_bar_.set_margin_top(12);
  active_tool_bar_.append(active_tool_name_);active_tool_bar_.append(stop_tool_);map_overlay_.add_overlay(active_tool_bar_);
  stop_tool_.set_tooltip_text("Sair da ferramenta e voltar a navegar (Esc); prévias e pontos permanecem disponíveis.");
  stop_tool_.signal_clicked().connect([this]{deactivate_map_tool();canvas_.grab_focus();});
  auto keyboard=Gtk::EventControllerKey::create();
  keyboard->signal_key_pressed().connect([this](guint key,guint,Gdk::ModifierType){
    if (key==GDK_KEY_F9) {show_details(!details_button_.get_active());return true;}
    if (key==GDK_KEY_Escape && active_tool_bar_.get_visible()) {
      g_signal_emit_by_name(stop_tool_.gobj(),"clicked");return true;
    }
    return false;
  },false);add_controller(keyboard);
  layer_choice_.signal_changed().connect([this]{
    if (loading_ || layer_choice_.get_active_id().empty()) return;
    const auto theme=static_cast<MapTheme>(std::stoi(layer_choice_.get_active_id()));
    if ((map_mode_.starts_with("eco-") && theme!=MapTheme::Biomes) ||
        (map_mode_.starts_with("hydro-") && theme!=MapTheme::Hydro)) deactivate_map_tool();
    open_layer(theme);sync_workspace_layout();
  });
  layer_visible_.signal_toggled().connect([this]{
    if (!loading_ && !layer_choice_.get_active_id().empty())
      set_theme(static_cast<MapTheme>(std::stoi(layer_choice_.get_active_id())),layer_visible_.get_active());
  });
  workspace_pages_.property_visible_child_name().signal_changed().connect([this]{
    if (workspace_page()!="layers" && map_mode_!="inspect") deactivate_map_tool();
    if (workspace_page()!="regions" && editing_.get_active()) deactivate_map_tool();
    if (auto a=scroll_.get_vadjustment()) a->set_value(0);
  });
  for (const auto &[theme,stack]:layer_tasks_) {
    stack->property_visible_child_name().signal_changed().connect([this,theme,stack]{
      if (stack->get_visible_child_name()!="edit" &&
          ((theme==MapTheme::Biomes && map_mode_.starts_with("eco-")) ||
           (theme==MapTheme::Hydro && map_mode_.starts_with("hydro-")))) deactivate_map_tool();
      if (auto a=scroll_.get_vadjustment()) a->set_value(0);
    });
  }
  signal_map().connect([this] {
    Glib::signal_idle().connect_once(sigc::mem_fun(*this,&UnifiedCartographyWorkspace::initialize_workspace_split));
  });
  layout_ready_=true;
  layer_choice_.set_active_id(std::to_string(static_cast<int>(MapTheme::Biomes)));
  theme_sections_.at(MapTheme::Biomes)->set_expanded(true);
  wrap_buttons(*this);
  sync_workspace_layout();
}
void UnifiedCartographyWorkspace::deactivate_map_tool() {
  if (map_mode_!="inspect" && map_mode_!="eco-inspect") suspended_tool_=map_mode_;
  const bool previous=loading_;loading_=true;map_mode_="inspect";
  editing_.set_active(false);eco_draw_.set_active_id("inspect");hydro_draw_.set_active_id("inspect");
  loading_=previous;sync_workspace_layout();
}
void UnifiedCartographyWorkspace::initialize_workspace_split() {
  if (get_mapped() && body_.get_width()>0)
    body_.set_position(std::max(320,body_.get_width()-392));
}
void UnifiedCartographyWorkspace::sync_workspace_layout() {
  if (!layout_ready_) return;
  if (real_active_ && workspace_page()!="layers") workspace_pages_.set_visible_child("layers");
  real_map_.set_visible(!real_active_);
  generator_button_.set_visible(!real_active_);
  view_options_.set_visible(!real_active_);
  {const bool before=loading_;loading_=true;display_quality_.set_active_id(std::to_string(view_.display_quality));loading_=before;}
  mercator_button_.set_visible(!real_active_);
  fit_region_.set_visible(!real_active_);
  auto *world_page=workspace_pages_.get_child_by_name("world");
  world_page->set_visible(!real_active_);native_tools_->set_visible(!real_active_);
  const auto id=layer_choice_.get_active_id();
  if (!id.empty()) {
    const auto theme=static_cast<carto::MapTheme>(std::stoi(id));
    const bool previous=loading_;loading_=true;
    layer_visible_.set_active(theme_buttons_.at(theme)->get_active());
    layer_visible_.set_sensitive(theme_buttons_.at(theme)->get_sensitive());loading_=previous;
  }
  std::string pending,title;
  if (hydro_patch_) {pending="conditioning";title="Prévia de ajuste do terreno";}
  else if (hydro_recipe_) {pending="hydro";title="Prévia de rios e lagos";}
  else if (ecology_recipe_) {pending="ecology";title="Prévia de biomas e paisagem";}
  else if (generation_) {pending="world";title="Prévia de novo mundo";}
  else if (insertion_) {pending="insertion";title="Prévia de inserção vetorial";}
  else if (brush_) {pending="terrain";title="Prévia de relevo";}
  preview_bar_.set_visible(!pending.empty() && !real_active_);
  if (!pending.empty()) {preview_actions_.set_visible_child(pending);preview_title_.set_text(title+(busy_ ? " · calculando…" : " · revise no mapa"));}
  const bool active=!real_active_ && ((map_mode_!="inspect" && map_mode_!="eco-inspect") || editing_.get_active());
  active_tool_bar_.set_visible(active);
  if (active) active_tool_name_.set_text(editing_.get_active() ? "Editar vértices" :
      map_mode_=="eco-brush" ? "Pintar bioma" : map_mode_=="eco-split" ? "Recortar ecorregião" :
      map_mode_=="eco-polygon" ? "Desenhar área de bioma" : map_mode_=="hydro-lake" ? "Desenhar lago" : map_mode_=="hydro-hole" ? "Recortar ilha" : "Desenhar rio");
}
} // namespace inde::ui

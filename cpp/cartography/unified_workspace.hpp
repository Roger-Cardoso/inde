#pragma once
#include "compositor.hpp"
#include "earth_reference.hpp"
#include "region_authoring.hpp"
#include "inde/ui/view_state.hpp"
#include <condition_variable>
#include <gtkmm.h>
#include <mutex>
#include <thread>

namespace inde::ui {
class UnifiedCartographyWorkspace final : public Gtk::Box {
public:
  UnifiedCartographyWorkspace(application::ProjectService &,
                              std::function<void(const std::string &)>);
  ~UnifiedCartographyWorkspace() override;
  void refresh();
  ViewState capture_view() const;
  void restore_view(const ViewState &);
  void restore_pending_navigation();
  void reset();
  void switch_world(const std::string &);
  void start_insert();
  void preview_insertion(carto::Placement);
  void apply_insertion();
  void discard_preview();
  void fork_selected();
  void compare_origin(bool);
  void select_feature(const std::string &);
  void edit_vertex(std::size_t, std::size_t, carto::Point);
  void history(bool redo);
  void set_layer(carto::Layer, bool);
  void focus_region();
  void reveal(const std::string &);
  void show_details(bool);
  void preview_terrain();
  void apply_terrain();
  void terrain_history(bool redo);
  void protect_terrain();
  void unprotect_terrain();
  void preview_generation(project::geo::Planet);
  void accept_generation();
  void cancel_generation();
  void set_relief(bool);
  void set_depths(bool);
  void preview_ecology(carto::EcologyOptions);
  void preview_hydrology(carto::HydroOptions,
                         const std::vector<carto::HydroGuide> &guides = {});
  void accept_hydrology();
  void cancel_hydrology();
  void preview_ecology_edit(carto::Ecology);
  void ecology_edit_area(const std::vector<std::uint8_t> &, int,
                         const std::string &, bool = true);
  void define_biome(carto::BiomeDefinition);
  void ecology_edit_history(bool);
  bool edit_map_point(carto::Coordinate);
  void apply_drawn_area();
  void add_drawn_water();
  void inspect_hydrology(carto::Coordinate);
  void accept_ecology();
  void cancel_ecology();
  void inspect_ecoregion(std::uint32_t);
  void refresh_ecology_controls();
  void show_real_map();
  void show_project_map();
  void open_layer(carto::MapTheme);
  void set_theme(carto::MapTheme, bool);
  void sync_themes();
  bool real_map_visible() const { return real_active_; }
  EarthReferenceWorkspace *earth_reference() const { return reference_.get(); }
  void set_mercator(bool);
  void open_generator();
  void fork_current_world();
  void new_region();
  void import_region(Gtk::Widget &initiator);
  void transfer_region(Gtk::Widget &initiator);
  void new_feature();
  void insert_vertex();
  void remove_vertex();
  void set_authoring_options(carto::AuthoringOptions);
  void show_workspace_page(const std::string &);
  void show_layer_task(carto::MapTheme, const std::string &);
  std::string workspace_page() const;
  const carto::Frame *frame() const { return frame_ ? &*frame_ : nullptr; }
  const std::string &selected_id() const { return selected_id_; }
  const std::string &placement_id() const { return placement_id_; }
  Gtk::DrawingArea &canvas() { return canvas_; }
  bool busy() const { return busy_; }
  bool navigation_ready() const { return !insertion_&&!draft_feature_&&!generation_&&!ecology_recipe_&&!hydro_recipe_; }
  std::uint64_t rejected_frames() const { return rejected_frames_; }

private:
  const carto::Placement *placement() const;
  const carto::Region *region() const;
  const carto::World *world() const;
  void queue(bool restore = false);
  void install_advanced_layers(Gtk::Box &, Gtk::Box &);
  void refresh_advanced_layers();
  void refresh_ecoregion_choices();
  bool scroll_to_open_layer();
  void advanced_actions();
  void clear_advanced_previews();
  carto::Ecology editable_ecology() const;
  std::string selected_ecoregion_uid() const;
  void preview_hydro_terrain();
  void receive();
  void worker(std::stop_token);
  void menus();
  void organize_workspace();
  void initialize_workspace_split();
  void deactivate_map_tool();
  void sync_workspace_layout();
  void inspector();
  void actions();
  void persist_view();
  void report(const std::exception &);
  void draw(const Cairo::RefPtr<Cairo::Context> &, int, int);
  void click(double, double);
  void begin_drag(double, double);
  void drag(double, double);
  void end_drag();
  void commit(const carto::Feature &, const carto::Feature &,
              bool remember = true);
  void zoom(double);
  void adopt_package(const carto::RegionPackage &, bool detach, std::int64_t epoch);
  void prepare_atlas_region();
  void ensure_authoring_idle() const;
  application::ProjectService &service_;
  std::function<void(const std::string &)> open_entity_;
  std::string project_path_, project_id_, world_id_, placement_id_,
      selected_id_;
  std::string pending_reveal_;
  std::optional<ViewState> pending_navigation_;
  carto::Catalog catalog_;
  carto::View view_;
  std::optional<project::geo::Planet> generation_;
  std::optional<carto::View> before_generation_;
  std::string recipe_world_;
  carto::AuthoringOptions authoring_options_;
  std::optional<carto::EcologyOptions> ecology_recipe_;
  std::optional<carto::View> before_ecology_;
  std::uint32_t ecology_selected_{};
  std::string ecology_selected_version_;
  std::optional<carto::HydroOptions> hydro_recipe_;
  std::vector<carto::HydroGuide> hydro_guides_;
  std::optional<carto::View> before_hydro_;
  std::shared_ptr<const carto::Ecology> ecology_edit_, ecology_basis_;
  std::weak_ptr<const carto::Ecology> ecology_controls_cache_;
  std::vector<std::shared_ptr<const carto::Ecology>> ecology_undo_,
      ecology_redo_;
  std::vector<carto::Point> editor_points_;
  std::optional<carto::Point> eco_drag_origin_;
  std::string map_mode_{"inspect"}, hydro_controls_world_,
      ecology_selected_uid_;
  std::optional<project::geo::TerrainPatch> hydro_patch_;
  Gtk::Box *hydro_controls_{}, *eco_editor_{};
  Gtk::Expander *eco_editor_section_{};
  Gtk::SpinButton hydro_area_, hydro_runoff_, hydro_depth_, hydro_closed_rain_,
      hydro_seasonality_, hydro_level_, eco_brush_radius_, fluvial_strength_;
  Gtk::CheckButton hydro_closed_{"Preservar bacias fechadas em clima seco"},
      hydro_basins_{"Mostrar bacias"}, hydro_dry_{"Mostrar estação seca"},
      hydro_fixed_{"Preservar orientação em novas alternativas"},
      hydro_guide_closed_{"Lago sem saída superficial"},
      hydro_guide_seasonal_{"Curso sazonal"},
      eco_protect_{"Proteger área contra regeneração"},
      biome_automatic_{"Usar regras na geração"};
  Gtk::ComboBoxText hydro_draw_, hydro_mode_, hydro_saved_, hydro_versions_,
      eco_draw_, eco_paint_, eco_regions_, eco_merge_, eco_definition_,
      eco_entity_;
  Gtk::ComboBoxText ecology_view_, biome_formation_, biome_preset_;
  Gtk::CheckButton biome_visual_{"Usar perfil visual próprio"};
  Gtk::Entry biome_ground_, biome_vegetation_;
  Gtk::SpinButton biome_density_, biome_scale_, biome_variation_, biome_transition_;
  Gtk::Entry eco_search_;
  std::string ecology_choices_key_;
  Gtk::Entry hydro_name_, eco_area_name_, biome_name_, biome_colour_,
      biome_description_;
  Gtk::SpinButton biome_min_t_, biome_max_t_, biome_min_rain_, biome_max_rain_,
      biome_min_z_, biome_max_z_, biome_priority_;
  Gtk::Button hydro_preview_{"Gerar prévia de rios e lagos"},
      hydro_apply_{"Aplicar hidrografia"},
      hydro_cancel_{"Descartar hidrografia"},
      hydro_restore_{"Restaurar hidrografia selecionada"},
      hydro_add_{"Adicionar traçado à prévia"},
      hydro_import_{"Usar rios da região vetorial"},
      hydro_remove_{"Retirar orientação selecionada"},
      hydro_update_{"Atualizar orientação selecionada"},
      hydro_inspect_{"Consultar água no centro"},
      hydro_adjust_{"Prévia de ajuste do terreno"},
      hydro_adjust_apply_{"Aplicar ajuste do terreno"},
      hydro_adjust_cancel_{"Descartar ajuste do terreno"};
  Gtk::Button eco_area_apply_{"Aplicar polígono à prévia"},
      eco_vector_apply_{"Aplicar bioma à região vetorial"},
      eco_points_clear_{"Limpar pontos desenhados"},
      eco_undo_button_{"Desfazer edição ecológica"},
      eco_redo_button_{"Refazer edição ecológica"},
      eco_merge_button_{"Unir ecorregiões"},
      eco_lock_button_{"Proteger ecorregião"},
      eco_unlock_button_{"Liberar ecorregião"},
      eco_properties_{"Atualizar propriedades na prévia"},
      eco_open_entity_{"Abrir entidade vinculada"},
      biome_save_{"Atualizar categoria na prévia"};
  Gtk::Label hydro_summary_, hydro_selection_, editor_status_;
  std::optional<carto::Frame> frame_;
  std::optional<carto::Feature> selected_, draft_feature_;
  std::optional<carto::Placement> insertion_;
  std::optional<project::geo::TerrainPatch> terrain_preview_;
  std::optional<project::geo::TerrainBrush> brush_;
  int terrain_revision_{};
  std::string compare_;
  bool loading_{}, busy_{}, dragged_{}, interaction_active_{};
  carto::Camera drag_camera_;
  std::optional<std::pair<std::size_t, std::size_t>> drag_vertex_;
  carto::Feature drag_original_;
  std::size_t part_index_{}, vertex_index_{};
  struct Edit {
    carto::Feature before, after;
  };
  std::vector<Edit> undo_, redo_;
  struct TerrainEdit {
    project::geo::TerrainPatch patch;
  };
  std::vector<TerrainEdit> terrain_undo_, terrain_redo_;
  std::mutex mutex_;
  std::condition_variable_any condition_;
  std::optional<carto::Request> pending_;
  std::optional<carto::Frame> result_;
  std::stop_source request_stop_;
  Glib::Dispatcher dispatcher_;
  sigc::connection dispatch_connection_;
  std::jthread worker_;
  std::uint64_t ticket_{}, rejected_frames_{};
  Gtk::Box toolbar_{Gtk::Orientation::HORIZONTAL, 6},
      view_toolbar_{Gtk::Orientation::HORIZONTAL, 6};
  Gtk::ComboBoxText worlds_;
  Gtk::Button minus_{"−"}, plus_{"+"}, fit_world_{"Ver mundo"},
      fit_region_{"Ver região"};
  Gtk::MenuButton layers_button_;
  Gtk::Popover layers_popover_;
  Gtk::Box layers_box_{Gtk::Orientation::VERTICAL, 6};
  std::map<carto::Layer, Gtk::CheckButton *> layer_buttons_;
  Gtk::ToggleButton details_button_{"Ferramentas"},
      mercator_button_{"Mercator"};
  Gtk::Button generator_button_{"Gerar mundo…"};
  Gtk::Expander generation_expander_{"Gerar uma alternativa"};
  Gtk::Entry generation_name_;
  Gtk::SpinButton generation_seed_, generation_water_, generation_height_,
      generation_depth_;
  Gtk::ComboBoxText generation_shape_, generation_algorithm_;
  Gtk::CheckButton preserve_locks_{"Preservar áreas protegidas"},
      preserve_region_{"Preservar terreno da região selecionada"},
      guide_vectors_{"Orientar relevo pelos vetores da região"};
  Gtk::Button fork_world_{"Derivar mundo exatamente"};
  Gtk::CheckButton copy_regions_{"Derivar também as regiões inseridas"};
  Gtk::Button generation_preview_button_{"Prévia do novo mundo"},
      generation_accept_{"Criar esta alternativa"},
      generation_discard_{"Descartar geração"};
  Gtk::Label generation_info_;
  Gtk::Paned body_{Gtk::Orientation::HORIZONTAL};
  Gtk::Overlay map_overlay_;
  Gtk::Box panel_shell_{Gtk::Orientation::VERTICAL, 10};
  Gtk::Stack workspace_pages_, layer_pages_, preview_actions_;
  Gtk::StackSwitcher workspace_tabs_;
  Gtk::Box layers_page_{Gtk::Orientation::VERTICAL, 10};
  Gtk::ComboBoxText layer_choice_;
  Gtk::CheckButton layer_visible_{"Exibir esta camada"};
  Gtk::Label panel_title_{"Cartografia"};
  Gtk::Button close_panel_;
  Gtk::MenuButton view_options_;
  Gtk::Popover view_options_popover_;
  Gtk::Box view_options_box_{Gtk::Orientation::VERTICAL,8};
  Gtk::ComboBoxText display_quality_;
  Gtk::Box preview_bar_{Gtk::Orientation::HORIZONTAL, 12};
  Gtk::Label preview_title_;
  Gtk::Box active_tool_bar_{Gtk::Orientation::HORIZONTAL, 8};
  Gtk::Label active_tool_name_;
  Gtk::Button stop_tool_{"Navegar"};
  std::map<carto::MapTheme, Gtk::Stack *> layer_tasks_;
  bool layout_ready_{};
  std::string suspended_tool_;
  Gtk::DrawingArea canvas_;
  Gtk::Stack map_stack_;
  std::unique_ptr<EarthReferenceWorkspace> reference_;
  bool real_active_{};
  Gtk::Button real_map_{"Mapa real"}, project_map_{"Voltar ao mundo"},
      native_real_{"Recorte real no projeto…"};
  Gtk::Label map_context_;
  std::map<carto::MapTheme, Gtk::CheckButton *> theme_buttons_;
  std::map<carto::MapTheme, Gtk::Expander *> theme_sections_;
  std::map<carto::MapTheme, Gtk::Label *> theme_info_;
  Gtk::Box *relief_controls_{}, *depth_controls_{}, *native_tools_{};
  Gtk::ComboBoxText terrain_family_;
  Gtk::SpinButton formation_strength_, formation_heading_, slope_softening_;
  Gtk::Box *ecology_controls_{};
  Gtk::SpinButton ecology_temperature_, ecology_moisture_, ecology_seasonality_,
      ecology_wind_, ecology_orography_, ecology_opacity_;
  Gtk::SpinButton ridge_detail_, talus_strength_, fine_relief_;
  Gtk::CheckButton ecology_borders_{"Mostrar limites das ecorregiões"};
  Gtk::ComboBoxText ecology_filter_, ecology_versions_;
  Gtk::Button ecology_preview_{"Gerar prévia de biomas"},
      ecology_apply_{"Aplicar versão da camada"},
      ecology_discard_{"Descartar prévia de biomas"},
      ecology_restore_{"Restaurar versão selecionada"},
      ecology_inspect_{"Consultar ecorregião no centro"},
      ecology_save_name_{"Salvar nome e nota"};
  Gtk::Label ecology_legend_, ecology_selection_;
  Gtk::Entry ecology_name_, ecology_note_;
  Gtk::CheckButton depths_style_{"Mostrar profundidades por cor"};
  Gtk::Revealer revealer_;
  Gtk::ScrolledWindow scroll_;
  Gtk::Box sidebar_{Gtk::Orientation::VERTICAL, 8};
  Gtk::ComboBoxText regions_, features_, parts_, vertices_;
  Gtk::Button insert_{"Inserir região vetorial"}, fork_{"Derivar para editar"};
  Gtk::Button new_feature_{"Novo elemento…"}, insert_vertex_{"Inserir vértice"},
      remove_vertex_{"Remover vértice"};
  Gtk::CheckButton editing_{"Editar vértices no mapa"},
      origin_{"Comparar com a origem"};
  Gtk::Label heading_, source_, selection_, units_, metrics_, status_;
  Gtk::SpinButton anchor_lon_, anchor_lat_, heading_angle_, physical_scale_, x_,
      y_;
  Gtk::Button preview_{"Prévia da inserção"}, apply_{"Aplicar inserção"},
      discard_{"Descartar prévia"};
  Gtk::Button coordinates_{"Aplicar coordenadas"},
      undo_button_{"Desfazer traçado"}, redo_button_{"Refazer traçado"};
  Gtk::Button entity_{"Abrir no Planejamento"},
      unbind_{"Retirar vínculo desta derivação"};
  Gtk::ComboBoxText terrain_mode_;
  Gtk::SpinButton terrain_radius_, terrain_strength_;
  Gtk::Button terrain_preview_button_{"Prévia de relevo"},
      terrain_apply_{"Aplicar relevo"}, terrain_undo_button_{"Desfazer relevo"},
      terrain_redo_button_{"Refazer relevo"},
      terrain_protect_{"Proteger área do pincel"},
      terrain_unprotect_{"Retirar proteções sob o centro"};
};
} // namespace inde::ui

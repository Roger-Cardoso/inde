#include "unified_workspace.hpp"
#include "region_authoring_ui.hpp"
#include "inde/project/manifest.hpp"
#include "inde/ui/accessibility.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <iomanip>
#include <numbers>
#include <sstream>

namespace inde::ui {
namespace {
using namespace carto;
void label(Gtk::Label &l) {
  l.set_xalign(0);
  l.set_wrap(true);
  l.set_wrap_mode(Pango::WrapMode::WORD_CHAR);
  l.set_selectable(true);
}
void field(Gtk::Box &box, const std::string &name, Gtk::Widget &widget) {
  auto *l = Gtk::make_managed<Gtk::Label>(name);
  l->set_xalign(0);
  box.append(*l);
  box.append(widget);
  set_accessible_label(widget, name);
}
void spin(Gtk::SpinButton &s, double low, double high, double step,
          int digits) {
  s.set_range(low, high);
  s.set_increments(step, step * 10);
  s.set_digits(static_cast<guint>(digits));
  s.set_numeric(true);
}
std::string number(double n, int precision = 2) {
  std::ostringstream s;
  s << std::fixed << std::setprecision(precision) << n;
  return s.str();
}
} // namespace

UnifiedCartographyWorkspace::UnifiedCartographyWorkspace(
    application::ProjectService &s,
    std::function<void(const std::string &)> open)
    : Gtk::Box(Gtk::Orientation::VERTICAL, 6), service_(s),
      open_entity_(std::move(open)) {
  canvas_.set_name("native-cartography-canvas");
  set_hexpand(true);
  set_vexpand(true);
  worlds_.set_hexpand(true);
  worlds_.set_tooltip_text("Mundo de trabalho");
  set_accessible_label(worlds_, "Mundo de trabalho");
  toolbar_.append(real_map_);
  toolbar_.append(project_map_);
  toolbar_.append(worlds_);
  real_map_.set_tooltip_text(
      "Abrir a Terra e os seis conjuntos reais na composição de camadas");
  set_accessible_label(real_map_, "Abrir mapa real");
  real_map_.signal_clicked().connect(
      sigc::mem_fun(*this, &UnifiedCartographyWorkspace::show_real_map));
  project_map_.signal_clicked().connect(
      sigc::mem_fun(*this, &UnifiedCartographyWorkspace::show_project_map));
  native_real_.signal_clicked().connect([this] {
    const auto found =
        std::find_if(catalog_.worlds.begin(), catalog_.worlds.end(),
                     [](const auto &w) { return w.earth; });
    if (found == catalog_.worlds.end()) {
      status_.set_text("Este Projeto não tem o recorte nativo. O acervo "
                       "completo continua disponível em Mapa real.");
      return;
    }
    const auto id = found->id;
    show_project_map();
    switch_world(id);
    show_details(true);
  });
  for (auto *b : {&minus_, &plus_, &fit_world_, &fit_region_})
    view_toolbar_.append(*b);
  layers_button_.set_label("Camadas");
  layers_popover_.set_child(layers_box_);
  layers_button_.set_popover(layers_popover_);
  toolbar_.append(generator_button_);

  view_toolbar_.append(mercator_button_);
  mercator_button_.set_tooltip_text(
      "Alternar entre plano global e Mercator; a geometria é a mesma.");
  mercator_button_.signal_toggled().connect([this] {
    if (!loading_)
      set_mercator(mercator_button_.get_active());
  });
  toolbar_.append(layers_button_);
  toolbar_.append(details_button_);
  append(toolbar_);
  // Navigation floats over the map and no longer consumes another row.
  label(map_context_);
  map_context_.set_visible(false);

  native_real_.set_visible(false);
  project_map_.set_visible(false);
  for (const auto &spec : carto::map_themes) {
    auto *row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
    auto *check = Gtk::make_managed<Gtk::CheckButton>(std::string(spec.name));
    auto *configure = Gtk::make_managed<Gtk::Button>("Configurar");
    check->set_hexpand(true);
    row->append(*check);
    row->append(*configure);
    layers_box_.append(*row);
    theme_buttons_[spec.id] = check;
    check->signal_toggled().connect([this, check, id = spec.id] {
      if (!loading_)
        set_theme(id, check->get_active());
    });
    configure->signal_clicked().connect([this, id = spec.id] {
      layers_popover_.popdown();
      open_layer(id);
    });
  }
  auto *extras = Gtk::make_managed<Gtk::Expander>("Composição autoral");
  auto *extra_box = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 4);
  for (auto layer :
       {Layer::Roads, Layer::Areas, Layer::Labels, Layer::Context}) {
    auto *button = Gtk::make_managed<Gtk::CheckButton>(layer_name(layer));
    button->set_active(true);
    extra_box->append(*button);
    layer_buttons_[layer] = button;
    button->signal_toggled().connect([this, button, layer] {
      if (!loading_)
        set_layer(layer, button->get_active());
    });
  }
  extras->set_child(*extra_box);
  layers_box_.append(*extras);
  layers_box_.append(native_real_);
  canvas_.set_hexpand(true);
  canvas_.set_vexpand(true);
  canvas_.set_content_width(320);
  canvas_.set_content_height(240);
  set_accessible_label(canvas_, "Composição cartográfica nativa");
  map_stack_.set_hexpand(true);
  map_stack_.set_vexpand(true);
  map_stack_.add(canvas_, "native");
  map_overlay_.set_child(map_stack_);
  body_.set_start_child(map_overlay_);
  body_.set_resize_start_child(true);
  body_.set_shrink_start_child(false);
  scroll_.set_policy(Gtk::PolicyType::NEVER, Gtk::PolicyType::AUTOMATIC);
  scroll_.set_min_content_width(280);
  scroll_.set_max_content_width(420);
  scroll_.set_child(sidebar_);
  panel_shell_.append(scroll_);
  revealer_.set_child(panel_shell_);
  revealer_.set_transition_type(Gtk::RevealerTransitionType::SLIDE_LEFT);
  revealer_.set_reveal_child(false);
  body_.set_end_child(revealer_);
  body_.set_resize_end_child(false);
  body_.set_shrink_end_child(false);
  body_.set_vexpand(true);
  append(preview_bar_);
  append(body_);
  label(status_);
  status_.set_text("Abra a demonstração para compor o mapa.");
  append(status_);
  for (auto *l : {&heading_, &source_, &selection_, &units_, &metrics_})
    label(*l);
  std::map<carto::MapTheme, Gtk::Box *> theme_boxes;
  for (const auto &spec : carto::map_themes) {
    auto *section = Gtk::make_managed<Gtk::Expander>(std::string(spec.name));
    auto *box = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 5);
    auto *info = Gtk::make_managed<Gtk::Label>();
    label(*info);
    box->append(*info);
    section->set_child(*box);
    theme_sections_[spec.id] = section;
    theme_info_[spec.id] = info;
    theme_boxes[spec.id] = box;
  }
  relief_controls_ = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 5);
  depth_controls_ = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 5);
  theme_boxes[carto::MapTheme::Relief]->append(*relief_controls_);
  theme_boxes[carto::MapTheme::Depths]->append(*depth_controls_);
  terrain_family_.append("mixed", "Misto · relevo estruturado");
  terrain_family_.append("cordillera", "Cordilheiras e maciços");
  terrain_family_.append("plateau", "Planaltos e chapadas");
  terrain_family_.append("basin", "Bacias amplas · forma de relevo");
  terrain_family_.set_active_id("mixed");
  spin(formation_strength_, 0, 1, .05, 2);
  formation_strength_.set_value(.65);
  spin(formation_heading_, -180, 180, 5, 1);
  spin(slope_softening_, 0, 1, .05, 2);
  field(*relief_controls_, "Família de formação", terrain_family_);
  field(*relief_controls_, "Intensidade da formação", formation_strength_);
  field(*relief_controls_, "Orientação das cordilheiras (graus)",
        formation_heading_);
  field(*relief_controls_, "Suavização das encostas", slope_softening_);
  spin(ridge_detail_, 0, 1, .05, 2);
  spin(talus_strength_, 0, 1, .05, 2);
  spin(fine_relief_,0,1,.05,2);
  field(*relief_controls_,"Detalhamento das formas de relevo",fine_relief_);
  field(*relief_controls_, "Ramificação das cristas", ridge_detail_);
  field(*relief_controls_, "Modelagem das encostas", talus_strength_);
  spin(fluvial_strength_, 0, 1, .05, 2);
  field(*relief_controls_, "Formação de vales por drenagem", fluvial_strength_);
  ecology_controls_ =
      Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 5);
  theme_boxes[carto::MapTheme::Biomes]->append(*ecology_controls_);
  spin(ecology_temperature_, -20, 45, 1, 1);
  ecology_temperature_.set_value(28);
  spin(ecology_moisture_, .1, 3, .1, 2);
  ecology_moisture_.set_value(1);
  spin(ecology_seasonality_, 0, 1, .05, 2);
  ecology_seasonality_.set_value(.35);
  spin(ecology_wind_, -180, 180, 15, 0);
  ecology_wind_.set_value(90);
  spin(ecology_orography_, 0, 2, .1, 2);
  ecology_orography_.set_value(1);
  spin(ecology_opacity_, 0, 1, .05, 2);
  ecology_opacity_.set_value(.55);
  field(*ecology_controls_, "Temperatura equatorial de referência (°C)",
        ecology_temperature_);
  field(*ecology_controls_, "Disponibilidade de umidade", ecology_moisture_);
  field(*ecology_controls_, "Contraste sazonal", ecology_seasonality_);
  field(*ecology_controls_, "Direção do vento (graus; 90 = leste)",
        ecology_wind_);
  field(*ecology_controls_, "Influência das montanhas", ecology_orography_);
  ecology_controls_->append(ecology_preview_);
  ecology_controls_->append(ecology_apply_);
  ecology_controls_->append(ecology_discard_);
  ecology_view_.append("classification", "Classificação — cores e grupos");
  ecology_view_.append("landscape", "Paisagem — aparência dos biomas");
  ecology_view_.set_active_id("classification");
  field(*ecology_controls_, "Representação dos biomas", ecology_view_);
  ecology_view_.set_tooltip_text("As duas vistas compartilham as mesmas áreas e edições. Padrões são símbolos de paisagem, não vegetação individual inventariada.");
  ecology_view_.signal_changed().connect([this] {
    if (!loading_) {
      view_.biome_landscape = ecology_view_.get_active_id() == "landscape";
      persist_view(); queue();
    }
  });
  field(*ecology_controls_, "Opacidade da camada", ecology_opacity_);
  ecology_controls_->append(ecology_borders_);
  ecology_filter_.append("0", "Todos os biomas gerados");
  for (const auto &spec : carto::biome_catalog)
    if (spec.id)
      ecology_filter_.append(std::to_string(spec.id), std::string(spec.name));
  ecology_filter_.set_active_id("0");
  field(*ecology_controls_, "Filtrar bioma", ecology_filter_);
  label(ecology_legend_);
  ecology_controls_->append(ecology_legend_);
  field(*ecology_controls_, "Histórico da camada", ecology_versions_);
  ecology_controls_->append(ecology_restore_);
  ecology_controls_->append(ecology_inspect_);
  label(ecology_selection_);
  ecology_controls_->append(ecology_selection_);
  field(*ecology_controls_, "Nome da ecorregião", ecology_name_);
  field(*ecology_controls_, "Nota da ecorregião", ecology_note_);
  ecology_controls_->append(ecology_save_name_);
  ecology_preview_.signal_clicked().connect([this] {
    preview_ecology(
        {ecology_temperature_.get_value(), ecology_moisture_.get_value(),
         ecology_seasonality_.get_value(), ecology_wind_.get_value(),
         ecology_orography_.get_value(), 1});
  });
  ecology_apply_.signal_clicked().connect(
      sigc::mem_fun(*this, &UnifiedCartographyWorkspace::accept_ecology));
  ecology_discard_.signal_clicked().connect(
      sigc::mem_fun(*this, &UnifiedCartographyWorkspace::cancel_ecology));
  ecology_restore_.signal_clicked().connect([this] {
    try {
      if (!frame_)
        return;
      EcologyRepository(project_path_)
          .restore(world_id_, ecology_versions_.get_active_id(),
                   frame_->ecology_binding_revision);
      queue();
    } catch (const std::exception &e) {
      report(e);
    }
  });
  ecology_inspect_.signal_clicked().connect([this] {
    if (frame_ && frame_->ecology && !frame_->ecology->cells.empty()) {
      if (auto *cell = ecology_at(*frame_->ecology, view_.camera.center))
        inspect_ecoregion(cell->region);
    }
  });
  ecology_save_name_.signal_clicked().connect([this] {
    try {
      if (!frame_ || !frame_->ecology || !ecology_selected_)
        return;
      EcologyRepository(project_path_)
          .rename(world_id_, ecology_selected_, ecology_name_.get_text(),
                  ecology_note_.get_text(), frame_->ecology_binding_revision,
                  frame_->ecology->metadata_revision);
      queue();
    } catch (const std::exception &e) {
      report(e);
    }
  });
  auto ecology_changed = [this] {
    if (!loading_ && ecology_recipe_)
      cancel_ecology();
  };
  for (auto *input :
       {&ecology_temperature_, &ecology_moisture_, &ecology_seasonality_,
        &ecology_wind_, &ecology_orography_})
    input->signal_value_changed().connect(ecology_changed);
  ecology_opacity_.signal_value_changed().connect([this] {
    if (!loading_) {
      view_.ecology_opacity = ecology_opacity_.get_value();
      queue();
      persist_view();
    }
  });
  ecology_borders_.signal_toggled().connect([this] {
    if (!loading_) {
      view_.ecoregions = ecology_borders_.get_active();
      queue();
      persist_view();
    }
  });
  ecology_filter_.signal_changed().connect([this] {
    if (!loading_) {
      queue();
    }
  });
  depth_controls_->append(depths_style_);
  depths_style_.signal_toggled().connect([this] {
    if (!loading_)
      set_depths(depths_style_.get_active());
  });
  auto *generation_box =
      Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 5);
  generation_box->append(fork_world_);
  fork_world_.set_tooltip_text(
      "Copia exatamente o terreno editado, proteções, inserções e composição "
      "para outra versão de trabalho.");
  fork_world_.signal_clicked().connect(
      sigc::mem_fun(*this, &UnifiedCartographyWorkspace::fork_current_world));
  generation_algorithm_.append("3", "Relevo estruturado · gerador 3");
  generation_algorithm_.append("2", "Relevo anterior · gerador 2");
  generation_algorithm_.set_active_id("3");
  generation_box->append(generation_preview_button_);
  generation_box->append(generation_accept_);
  generation_box->append(generation_discard_);
  generation_box->append(generation_info_);
  field(*relief_controls_, "Método de geração", generation_algorithm_);
  generation_name_.set_text("Novo mundo");
  spin(generation_seed_, 0, 2147483647, 1, 0);
  generation_seed_.set_value(41852791);
  spin(generation_water_, 5, 95, 1, 0);
  generation_water_.set_value(65);
  spin(generation_height_, 100, 30000, 100, 0);
  generation_height_.set_value(8000);
  spin(generation_depth_, 100, 30000, 100, 0);
  generation_depth_.set_value(6000);
  generation_shape_.append("3", "Continentes");
  generation_shape_.append("7", "Arquipélagos");
  generation_shape_.append("1", "Supercontinente");
  generation_shape_.set_active_id("3");
  copy_regions_.set_active(true);
  field(*generation_box, "Nome da alternativa", generation_name_);
  field(*generation_box, "Semente", generation_seed_);
  field(*generation_box, "Distribuição das terras", generation_shape_);
  field(*generation_box, "Oceano (% da superfície)", generation_water_);
  field(*relief_controls_, "Escala máxima do relevo (m)", generation_height_);
  field(*depth_controls_, "Escala máxima das profundidades (m)",
        generation_depth_);
  generation_box->append(copy_regions_);
  generation_box->append(preserve_locks_);
  generation_box->append(preserve_region_);
  relief_controls_->append(guide_vectors_);
  preserve_region_.set_tooltip_text(
      "Conserva as células que cobrem a inserção local selecionada e mistura "
      "os arredores. Exige a mesma grade e raio.");
  guide_vectors_.set_tooltip_text(
      "Cidades, pontes e rios orientam terras baixas/vales; serras orientam "
      "elevações. Preservação tem prioridade. Não infere direção dos rios.");
  label(generation_info_);
  generation_info_.set_text(
      "Derive para conservar tudo, ou gere com preservação e orientação "
      "opcionais. As regiões continuam vetoriais e editáveis.");

  generation_expander_.set_child(*generation_box);
  generation_expander_.set_label("Composição, geração e versões");
  sidebar_.append(generation_expander_);
  for (const auto &spec : carto::map_themes)
    sidebar_.append(*theme_sections_.at(spec.id));
  generator_button_.signal_clicked().connect(
      sigc::mem_fun(*this, &UnifiedCartographyWorkspace::open_generator));
  generation_preview_button_.signal_clicked().connect([this] {
    try {
      project::geo::Planet p;
      if (frame_ && frame_->source_planet)
        p = *frame_->source_planet;
      p.id = project::new_uuid();
      p.name = generation_name_.get_text();
      p.seed = generation_seed_.get_value_as_int();
      p.water_percent = generation_water_.get_value_as_int();
      p.fragmentation = std::stoi(generation_shape_.get_active_id());
      p.height_m = generation_height_.get_value_as_int();
      p.depth_m = generation_depth_.get_value_as_int();
      p.created_at = project::utc_now();
      p.terrain_revision = 0;
      p.generator = std::stoi(generation_algorithm_.get_active_id());
      carto::AuthoringOptions options;
      options.preserve_locks = preserve_locks_.get_active();
      options.preserve_region = preserve_region_.get_active();
      options.guide_vectors = guide_vectors_.get_active();
      options.placement_id = placement_id_;
      options.landform = terrain_family_.get_active_id();
      options.formation_strength = formation_strength_.get_value();
      options.formation_heading = formation_heading_.get_value();
      options.slope_softening = slope_softening_.get_value();
      options.ridge_detail = ridge_detail_.get_value();
      options.fine_relief=fine_relief_.get_value();
      options.talus_strength = talus_strength_.get_value();
      options.fluvial_strength = fluvial_strength_.get_value();
      authoring_options_ = options;
      preview_generation(p);
    } catch (const std::exception &e) {
      report(e);
    }
  });
  auto recipe_changed = [this] {
    if (!loading_ && generation_) {
      cancel_generation();
      generation_info_.set_text("Parâmetros alterados; gere uma nova prévia "
                                "antes de criar a alternativa.");
    }
    if (!loading_)
      actions();
  };
  generation_name_.signal_changed().connect(recipe_changed);
  generation_shape_.signal_changed().connect(recipe_changed);
  generation_algorithm_.signal_changed().connect(recipe_changed);
  terrain_family_.signal_changed().connect(recipe_changed);
  for (auto *input :
       {&formation_strength_, &formation_heading_, &slope_softening_,
        &ridge_detail_, &talus_strength_, &fluvial_strength_, &fine_relief_})
    input->signal_value_changed().connect(recipe_changed);
  for (auto *check : {&preserve_locks_, &preserve_region_, &guide_vectors_})
    check->signal_toggled().connect(recipe_changed);
  for (auto *input : {&generation_seed_, &generation_water_,
                      &generation_height_, &generation_depth_})
    input->signal_value_changed().connect(recipe_changed);
  copy_regions_.signal_toggled().connect([this] {
    if (generation_)
      queue();
  });
  generation_accept_.signal_clicked().connect(
      sigc::mem_fun(*this, &UnifiedCartographyWorkspace::accept_generation));
  generation_discard_.signal_clicked().connect(
      sigc::mem_fun(*this, &UnifiedCartographyWorkspace::cancel_generation));
  native_tools_ = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 8);
  sidebar_.append(*native_tools_);
  native_tools_->append(heading_);
  for (auto *combo : {&regions_, &features_})
    for (auto *cell : combo->get_cells())
      if (auto *text = dynamic_cast<Gtk::CellRendererText *>(cell)) {
        text->property_ellipsize() = Pango::EllipsizeMode::MIDDLE;
        text->property_max_width_chars() = 30;
      }
  field(*native_tools_, "Região inserida", regions_);
  native_tools_->append(insert_);
  native_tools_->append(apply_);
  native_tools_->append(discard_);
  native_tools_->append(fork_);
  native_tools_->append(origin_);
  auto *place =
      Gtk::make_managed<Gtk::Expander>("Posição, orientação e escala");
  auto *box = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 5);
  spin(anchor_lon_, -180, 180, .1, 5);
  spin(anchor_lat_, -70, 70, .1, 5);
  spin(heading_angle_, -180, 180, 1, 2);
  spin(physical_scale_, .1, 10, .1, 3);
  physical_scale_.set_value(1);
  field(*box, "Longitude da ancoragem", anchor_lon_);
  field(*box, "Latitude da ancoragem", anchor_lat_);
  field(*box, "Orientação (graus)", heading_angle_);
  field(*box, "Escala física", physical_scale_);
  box->append(preview_);
  place->set_child(*box);
  native_tools_->append(*place);
  field(*native_tools_, "Elemento da vista", features_);
  native_tools_->append(new_feature_);
  new_feature_.signal_clicked().connect(sigc::mem_fun(*this,&UnifiedCartographyWorkspace::new_feature));
  native_tools_->append(selection_);
  native_tools_->append(editing_);
  field(*native_tools_, "Parte do traçado", parts_);
  field(*native_tools_, "Vértice", vertices_);
  native_tools_->append(units_);
  spin(x_, -180, 180, .001, 6);
  spin(y_, -85, 85, .001, 6);
  field(*native_tools_, "Coordenada X / longitude", x_);
  field(*native_tools_, "Coordenada Y / latitude", y_);
  x_.set_name("region-edit-x");y_.set_name("region-edit-y");
  native_tools_->append(coordinates_);
  native_tools_->append(insert_vertex_);
  native_tools_->append(remove_vertex_);
  insert_vertex_.signal_clicked().connect(sigc::mem_fun(*this,&UnifiedCartographyWorkspace::insert_vertex));
  remove_vertex_.signal_clicked().connect(sigc::mem_fun(*this,&UnifiedCartographyWorkspace::remove_vertex));
  native_tools_->append(undo_button_);
  native_tools_->append(redo_button_);
  native_tools_->append(entity_);
  native_tools_->append(unbind_);
  auto *terrain =
      Gtk::make_managed<Gtk::Expander>("Trabalhar o terreno procedural");
  auto *tools = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 5);
  terrain_mode_.append("raise", "Elevar");
  terrain_mode_.append("lower", "Rebaixar");
  terrain_mode_.append("smooth", "Suavizar");
  terrain_mode_.set_active_id("raise");
  spin(terrain_radius_, .5, 10, .5, 1);
  terrain_radius_.set_value(3);
  spin(terrain_strength_, 1, 3000, 100, 0);
  terrain_strength_.set_value(500);
  field(*tools, "Ferramenta de relevo", terrain_mode_);
  field(*tools, "Raio angular do pincel (graus)", terrain_radius_);
  field(*tools, "Intensidade (metros)", terrain_strength_);
  for (auto *b :
       {&terrain_preview_button_, &terrain_apply_, &terrain_undo_button_,
        &terrain_redo_button_, &terrain_protect_, &terrain_unprotect_})
    tools->append(*b);
  terrain->set_child(*tools);
  relief_controls_->append(*terrain);
  install_advanced_layers(*theme_boxes[carto::MapTheme::Hydro],
                          *theme_boxes[carto::MapTheme::Biomes]);
  auto *provenance = Gtk::make_managed<Gtk::Expander>("Origem e limites");
  provenance->set_child(source_);
  native_tools_->append(*provenance);
  auto *diagnostics =
      Gtk::make_managed<Gtk::Expander>("Diagnóstico de desempenho");
  diagnostics->set_child(metrics_);
  native_tools_->append(*diagnostics);
  details_button_.signal_toggled().connect([this] {
    if (details_button_.get_active()) {
      revealer_.set_visible(true);revealer_.set_reveal_child(true);
      const int saved=GPOINTER_TO_INT(g_object_get_data(G_OBJECT(body_.gobj()),"carto-panel-width"));
      body_.set_position(std::max(320,body_.get_width()-(saved>0 ? saved : 392)));
    } else {
      if (revealer_.get_width()>0)
        g_object_set_data(G_OBJECT(body_.gobj()),"carto-panel-width",GINT_TO_POINTER(revealer_.get_width()));
      revealer_.set_reveal_child(false);revealer_.set_visible(false);
    }
  });
  worlds_.signal_changed().connect([this] {
    if (!loading_)
      switch_world(worlds_.get_active_id());
  });
  regions_.signal_changed().connect([this] {
    if (loading_)
      return;
    placement_id_ = regions_.get_active_id();
    view_.selected_placement = placement_id_;
    selected_id_.clear();
    selected_.reset();
    compare_.clear();
    loading_ = true;
    origin_.set_active(false);
    loading_ = false;
    inspector();
    persist_view();
    queue();
  });
  features_.signal_changed().connect([this] {
    if (!loading_)
      select_feature(features_.get_active_id());
  });
  parts_.signal_changed().connect([this] {
    if (loading_)
      return;
    part_index_ =
        static_cast<std::size_t>(std::max(0, parts_.get_active_row_number()));
    vertex_index_ = 0;
    inspector();
  });
  vertices_.signal_changed().connect([this] {
    if (loading_)
      return;
    vertex_index_ = static_cast<std::size_t>(
        std::max(0, vertices_.get_active_row_number()));
    inspector();
  });
  minus_.signal_clicked().connect([this] { zoom(1 / 1.5); });
  plus_.signal_clicked().connect([this] { zoom(1.5); });
  fit_world_.signal_clicked().connect([this] {
    if (real_active_ && reference_) {
      reference_->go(0, 0, 2);
      return;
    }
    view_.camera = {{0, 0}, 1};
    queue();
    persist_view();
  });
  fit_region_.signal_clicked().connect(
      sigc::mem_fun(*this, &UnifiedCartographyWorkspace::focus_region));
  insert_.signal_clicked().connect(
      sigc::mem_fun(*this, &UnifiedCartographyWorkspace::start_insert));
  fork_.signal_clicked().connect(
      sigc::mem_fun(*this, &UnifiedCartographyWorkspace::fork_selected));
  origin_.signal_toggled().connect([this] {
    if (!loading_)
      compare_origin(origin_.get_active());
  });
  preview_.signal_clicked().connect([this] {
    try {
      auto p = insertion_    ? *insertion_
               : placement() ? *placement()
                             : Placement{};
      p.anchor = {anchor_lon_.get_value(), anchor_lat_.get_value()};
      p.heading = heading_angle_.get_value();
      p.scale = physical_scale_.get_value();
      preview_insertion(p);
    } catch (const std::exception &e) {
      report(e);
    }
  });
  apply_.signal_clicked().connect(
      sigc::mem_fun(*this, &UnifiedCartographyWorkspace::apply_insertion));
  discard_.signal_clicked().connect(
      sigc::mem_fun(*this, &UnifiedCartographyWorkspace::discard_preview));
  coordinates_.signal_clicked().connect([this] {
    try {
      if (!selected_ || !region())
        return;
      const bool geo = region()->geographic;
      edit_vertex(part_index_, vertex_index_,
                  {geo ? x_.get_value() : std::round(x_.get_value() * 1000),
                   geo ? y_.get_value() : std::round(y_.get_value() * 1000)});
    } catch (const std::exception &e) {
      report(e);
    }
  });
  undo_button_.signal_clicked().connect([this] { history(false); });
  redo_button_.signal_clicked().connect([this] { history(true); });
  entity_.signal_clicked().connect([this] {
    if (selected_ && !selected_->entity_id.empty())
      open_entity_(selected_->entity_id);
  });
  unbind_.signal_clicked().connect([this] {
    try {
      if (!selected_)
        return;
      Repository(service_.current()->path()).unbind(*selected_);
      selected_.reset();
      selected_id_.clear();
      queue();
    } catch (const std::exception &e) {
      report(e);
    }
  });
  terrain_preview_button_.signal_clicked().connect(
      sigc::mem_fun(*this, &UnifiedCartographyWorkspace::preview_terrain));
  terrain_apply_.signal_clicked().connect(
      sigc::mem_fun(*this, &UnifiedCartographyWorkspace::apply_terrain));
  terrain_undo_button_.signal_clicked().connect(
      [this] { terrain_history(false); });
  terrain_redo_button_.signal_clicked().connect(
      [this] { terrain_history(true); });
  terrain_protect_.signal_clicked().connect(
      sigc::mem_fun(*this, &UnifiedCartographyWorkspace::protect_terrain));
  terrain_unprotect_.signal_clicked().connect(
      sigc::mem_fun(*this, &UnifiedCartographyWorkspace::unprotect_terrain));
  canvas_.set_draw_func(
      sigc::mem_fun(*this, &UnifiedCartographyWorkspace::draw));
  canvas_.property_scale_factor().signal_changed().connect([this]{if(!loading_)queue();});
  canvas_.signal_resize().connect([this](int, int) {
    if (!loading_)
      queue();
  });
  auto click = Gtk::GestureClick::create();
  click->signal_released().connect([this](int, double x, double y) {
    if (!dragged_)
      this->click(x, y);
  });
  canvas_.add_controller(click);
  auto gesture = Gtk::GestureDrag::create();
  gesture->signal_drag_begin().connect(
      sigc::mem_fun(*this, &UnifiedCartographyWorkspace::begin_drag));
  gesture->signal_drag_update().connect(
      sigc::mem_fun(*this, &UnifiedCartographyWorkspace::drag));
  gesture->signal_drag_end().connect([this](double, double) { end_drag(); });
  canvas_.add_controller(gesture);
  auto wheel = Gtk::EventControllerScroll::create();
  wheel->set_flags(Gtk::EventControllerScroll::Flags::VERTICAL);
  wheel->signal_scroll().connect(
      [this](double, double dy) {
        zoom(dy < 0 ? 1.15 : 1 / 1.15);
        return true;
      },
      false);
  canvas_.add_controller(wheel);
  organize_workspace();
  dispatch_connection_ = dispatcher_.connect(
      sigc::mem_fun(*this, &UnifiedCartographyWorkspace::receive));
  worker_ = std::jthread([this](std::stop_token token) { worker(token); });
  if (std::getenv("INDE_CARTOGRAPHY_OPEN_REAL"))
    signal_map().connect([this, first = true]() mutable {
      if (first) {
        first = false;
        show_real_map();
      }
    });
  sync_themes();
  actions();
}
UnifiedCartographyWorkspace::~UnifiedCartographyWorkspace() {
  if (reference_) {
    reference_->close();
    map_stack_.remove(*reference_);
    reference_.reset();
  }
  dispatch_connection_.disconnect();
  {
    std::lock_guard guard(mutex_);
    request_stop_.request_stop();
  }
  worker_.request_stop();
  condition_.notify_all();
  if (worker_.joinable())
    worker_.join();
}
const carto::World *UnifiedCartographyWorkspace::world() const {
  auto i = std::find_if(catalog_.worlds.begin(), catalog_.worlds.end(),
                        [&](const auto &v) { return v.id == world_id_; });
  return i == catalog_.worlds.end() ? nullptr : &*i;
}
const carto::Placement *UnifiedCartographyWorkspace::placement() const {
  auto i =
      std::find_if(catalog_.placements.begin(), catalog_.placements.end(),
                   [&](const auto &v) {
                     return v.id == placement_id_ && v.world_id == world_id_;
                   });
  return i == catalog_.placements.end() ? nullptr : &*i;
}
const carto::Region *UnifiedCartographyWorkspace::region() const {
  const auto *p = placement();
  if (!p)
    return nullptr;
  const auto id =
      !compare_.empty()
          ? std::find_if(catalog_.regions.begin(), catalog_.regions.end(),
                         [&](const auto &r) { return r.id == p->region_id; })
          : catalog_.regions.end();
  const auto target = id != catalog_.regions.end() && !id->parent_id.empty()
                          ? id->parent_id
                          : p->region_id;
  auto i = std::find_if(catalog_.regions.begin(), catalog_.regions.end(),
                        [&](const auto &r) { return r.id == target; });
  return i == catalog_.regions.end() ? nullptr : &*i;
}
void UnifiedCartographyWorkspace::report(const std::exception &e) {
  status_.set_text(e.what());
  actions();
}
void UnifiedCartographyWorkspace::show_details(bool yes) {
  details_button_.set_active(yes);
}
void UnifiedCartographyWorkspace::reset() {
  pending_navigation_.reset();
  pending_reveal_.clear();
  ++ticket_;
  {
    std::lock_guard guard(mutex_);
    request_stop_.request_stop();
    pending_.reset();
  }
  frame_.reset();
  catalog_ = {};
  project_path_.clear();
  project_id_.clear();
  world_id_.clear();
  placement_id_.clear();
  selected_.reset();
  selected_id_.clear();
  insertion_.reset();
  brush_.reset();
  terrain_preview_.reset();
  compare_.clear();
  generation_.reset();
  ecology_recipe_.reset();
  before_ecology_.reset();
  clear_advanced_previews();
  ecology_selected_ = 0;
  ecology_selected_version_.clear();
  authoring_options_ = {};
  before_generation_.reset();
  recipe_world_.clear();
  undo_.clear();
  redo_.clear();
  terrain_undo_.clear();
  terrain_redo_.clear();
  busy_ = false;
  interaction_active_=false;
  loading_ = true;
  worlds_.remove_all();
  regions_.remove_all();
  features_.remove_all();
  loading_ = false;
  status_.set_text("Abra um Projeto com composição cartográfica.");
  canvas_.queue_draw();
  actions();
}
void UnifiedCartographyWorkspace::refresh() {
  const auto *current = service_.current();
  if (!current) {
    reset();
    return;
  }
  const bool changed = project_path_ != current->path().string() ||
                       project_id_ != current->manifest().project_id;
  if (changed) {
    reset();
    project_path_ = current->path().string();
    project_id_ = current->manifest().project_id;
  }
  queue(changed);
}
void UnifiedCartographyWorkspace::queue(bool restore) {
  if (project_path_.empty() || canvas_.get_width() < 1 ||
      canvas_.get_height() < 1)
    return;
  carto::Request request;
  request.project = project_path_;
  request.project_id = project_id_;
  request.world_id = world_id_;
  request.camera = view_.camera;
  request.mask = view_.mask;
  request.width = canvas_.get_width();
  request.height = canvas_.get_height();
  request.ticket = ++ticket_;
  request.preview = insertion_;
  request.compare_placement = compare_;
  request.restore_view =
      restore || world_id_.empty() || !frame_ || frame_->world.id != world_id_;
  request.brush = brush_;
  request.relief = view_.relief;
  request.depths = view_.depths;
  request.mercator = view_.mercator;
  request.generation = generation_;
  request.generation_copy_regions = copy_regions_.get_active();
  request.authoring = authoring_options_;
  request.biomes = view_.biomes;
  request.biome_landscape = view_.biome_landscape;
  request.display_quality=interaction_active_ ? 0 : view_.display_quality;request.device_scale=std::clamp(static_cast<double>(canvas_.get_scale_factor()),1.,4.);
  request.ecoregions = view_.ecoregions;
  request.ecology_opacity = view_.ecology_opacity;
  request.biome_filter = ecology_filter_.get_active_id().empty()
                             ? 0
                             : std::stoi(ecology_filter_.get_active_id());
  request.ecology_generation = ecology_recipe_;
  request.ecology_override = ecology_edit_;
  request.ecology_basis = ecology_basis_;
  request.hydro_generation = hydro_recipe_;
  request.hydro_guides = hydro_guides_;
  request.hydro_basins = view_.hydro_basins;
  request.dry_season = view_.dry_season;
  request.editor_points = editor_points_;
  request.terrain_override = hydro_patch_;
  {
    std::lock_guard guard(mutex_);
    request_stop_.request_stop();
    request_stop_ = std::stop_source{};
    pending_ = std::move(request);
  }
  busy_ = true;
  status_.set_text(generation_ ? "Preparando a geração e a composição…"
                               : "Preparando as camadas locais…");
  condition_.notify_one();
  actions();
  canvas_.queue_draw();
}
void UnifiedCartographyWorkspace::worker(std::stop_token token) {
  carto::SceneBuilder builder;
  while (!token.stop_requested()) {
    std::optional<carto::Request> request;
    std::stop_token task;
    {
      std::unique_lock lock(mutex_);
      condition_.wait(lock, token, [this] { return pending_.has_value(); });
      if (token.stop_requested())
        return;
      request = std::move(pending_);
      pending_.reset();
      task = request_stop_.get_token();
    }
    auto frame = builder.build(*request, task);
    {
      std::lock_guard guard(mutex_);
      result_ = std::move(frame);
    }
    dispatcher_.emit();
  }
}
void UnifiedCartographyWorkspace::receive() {
  std::optional<carto::Frame> result;
  {
    std::lock_guard guard(mutex_);
    result = std::move(result_);
    result_.reset();
  }
  if (!result)
    return;
  const auto *current = service_.current();
  if (result->ticket != ticket_ || !current ||
      current->manifest().project_id != result->project_id ||
      current->path().string() != project_path_) {
    ++rejected_frames_;
    return;
  }
  busy_ = false;
  catalog_ = result->catalog;
  if (!result->world.id.empty())
    world_id_ = result->world.id;
  if (result->restored) {
    view_ = *result->restored;
    placement_id_ = view_.selected_placement;
  }
  frame_ = std::move(result);
  terrain_revision_ = frame_->terrain_revision;
  terrain_preview_ = frame_->terrain_preview;
  if (recipe_world_ != world_id_ && !generation_) {
    recipe_world_ = world_id_;
    ecology_selected_ = 0;
    ecology_selected_version_.clear();
    if (frame_->ecology) {
      const auto &o = frame_->ecology->options;
      const bool guard = loading_;
      loading_ = true;
      ecology_temperature_.set_value(o.equator_c);
      ecology_moisture_.set_value(o.moisture);
      ecology_seasonality_.set_value(o.seasonality);
      ecology_wind_.set_value(o.wind_degrees);
      ecology_orography_.set_value(o.orography);
      loading_ = guard;
    }
    auto formation = Repository(project_path_).formation_options(world_id_);
    authoring_options_ = formation;
    const bool was_loading = loading_;
    loading_ = true;
    terrain_family_.set_active_id(formation.landform);
    formation_strength_.set_value(formation.formation_strength);
    formation_heading_.set_value(formation.formation_heading);
    slope_softening_.set_value(formation.slope_softening);
    ridge_detail_.set_value(formation.ridge_detail);
    fine_relief_.set_value(formation.fine_relief);
    talus_strength_.set_value(formation.talus_strength);
    fluvial_strength_.set_value(formation.fluvial_strength);
    loading_ = was_loading;
    if (frame_->source_planet) {
      const auto &p = *frame_->source_planet;
      generation_seed_.set_value(static_cast<double>(p.seed));
      generation_water_.set_value(p.water_percent);
      generation_height_.set_value(p.height_m);
      generation_depth_.set_value(p.depth_m);
      generation_shape_.set_active_id(p.fragmentation == 1  ? "1"
                                      : p.fragmentation > 4 ? "7"
                                                            : "3");
      generation_name_.set_text(p.name + " — alternativa");
      generation_info_.set_text("Gerador " + std::to_string(p.generator) +
                                " · semente " + std::to_string(p.seed) +
                                ". Uma prévia cria outro relevo; o mundo atual "
                                "permanece preservado.");
    }
    copy_regions_.set_sensitive(!frame_->world.earth);
  }
  if (frame_->generated)
    generation_info_.set_text(
        "Prévia · " + terrain_family_.get_active_text().raw() +
        " · água medida " + number(frame_->generated_stats.water_percent) +
        "% · " + std::to_string(frame_->generated_stats.land_components) +
        " massas de terra. Gerador " +
        std::to_string(frame_->generated->planet.generator) + " · células de " +
        number(frame_->authoring_report.cell_km) + " km no eixo norte/sul.\n" +
        std::to_string(frame_->authoring_report.preserved_samples) +
        " amostras preservadas; " +
        std::to_string(frame_->authoring_report.guided_samples) +
        " orientadas por " +
        std::to_string(frame_->authoring_report.guide_features) +
        " feições.\n" + "Influência até " +
        number(frame_->authoring_report.influence_km) + " km; " +
        std::to_string(frame_->authoring_report.conflict_samples) +
        " sobreposições resolvidas em favor da preservação. Contornos verdes "
        "indicam as áreas escolhidas; a cobertura inclui células de borda.");
  if (frame_->generated && frame_->generated->planet.generator == 2)
    generation_info_.set_text("Prévia pronta · água medida " +
                              number(frame_->generated_stats.water_percent) +
                              "% · gerador 2. Para preservar áreas ou orientar "
                              "pelos vetores, escolha o gerador 3.");
  refresh_advanced_layers();
  refresh_ecology_controls();
  menus();
  if (!selected_id_.empty() && !draft_feature_) {
    auto i = std::find_if(
        frame_->items.begin(), frame_->items.end(),
        [&](const auto &p) { return p.feature.id == selected_id_; });
    if (i != frame_->items.end())
      selected_ = i->feature;
    else
      selected_.reset();
  }
  inspector();
  if (frame_->error.empty()) {
    status_.set_text(
        generation_ ? "Prévia do novo mundo; criar confirma uma alternativa "
                      "independente."
        : terrain_preview_
            ? "Prévia de relevo pronta; aplicar confirma a alteração."
        : insertion_
            ? "Prévia de inserção; aplicar confirma posição e derivação "
              "editável."
            : "Mapa pronto · " + frame_->world.name + " · " +
                  std::to_string(frame_->items.size()) + " elementos visíveis");
  } else
    status_.set_text(frame_->error);
  if (real_active_ && reference_)
    status_.set_text(reference_->error().empty()
                         ? "Mapa real · consulta do acervo completo; use "
                           "Camadas para compor a vista."
                         : reference_->error());
  if (!real_active_)
    map_context_.set_text(
        frame_->world.earth
            ? "Recorte real no projeto · Brasil e contexto regional. O botão "
              "Mapa real abre o acervo completo."
            : "Mundo do projeto · composição nativa editável · apresentação e "
              "ferramentas organizadas por camada.");
  metrics_.set_text(
      "Preparação: " + number(frame_->metrics.prepare_ms) +
      " ms\nLeitura e vetores: " + number(frame_->metrics.read_ms) +
      " ms\nGeometria da vista: " +
      std::to_string(frame_->metrics.decoded_bytes / 1024) +
      " KiB\nTerreno lido: " + std::to_string(frame_->metrics.loaded_chunks) +
      " chunks\nCache de terreno: " +
      std::to_string(frame_->metrics.cache_bytes / 1024) +
      " KiB\nAcertos: " + std::to_string(frame_->metrics.cache_hits) +
      " · vértices: " + std::to_string(frame_->metrics.vertices)+
      "\nBlocos vetoriais: "+std::to_string(frame_->metrics.atlas.hits)+" reutilizados / "+std::to_string(frame_->metrics.atlas.misses)+" preparados"+
      "\nCache vetorial: "+std::to_string(frame_->metrics.atlas.bytes/1024)+" KiB · "+number(frame_->metrics.atlas.prepare_ms)+" ms"+
      "\nLeitura de geometrias: "+std::to_string(frame_->metrics.reads.hits)+" reutilizadas / "+std::to_string(frame_->metrics.reads.misses)+" decodificadas"+
      "\nCache de leitura: "+std::to_string(frame_->metrics.reads.bytes/1024)+" KiB · "+number(frame_->metrics.reads.decode_ms)+" ms de decodificação"+
      "\nBlocos de regiões: "+std::to_string(frame_->metrics.features.tile_hits)+" reutilizados / "+std::to_string(frame_->metrics.features.tile_misses)+" preparados"+
      "\nVértices de regiões: "+std::to_string(frame_->metrics.features.original_vertices)+" originais / "+std::to_string(frame_->metrics.features.draw_vertices)+" no desenho"+
      "\nPerfis de rio: "+std::to_string(frame_->metrics.atlas.river_lod_builds)+" preparados / "+std::to_string(frame_->metrics.atlas.river_lod_reuses)+" compartilhados entre blocos"+
      "\nÁgua vetorial: "+std::to_string(frame_->metrics.atlas.lake_rings)+" anéis de lago / "+std::to_string(frame_->metrics.atlas.basin_lines)+" trechos de divisor"+
      "\nCache de regiões: "+std::to_string((frame_->metrics.features.source_bytes+frame_->metrics.features.tile_bytes)/1024)+" KiB");
  actions();
  canvas_.queue_draw();
  if (!pending_reveal_.empty())
    reveal(std::exchange(pending_reveal_, {}));
  if(pending_navigation_){const auto snapshot=*pending_navigation_;restore_view(snapshot);}
}
void UnifiedCartographyWorkspace::menus() {
  loading_ = true;
  worlds_.remove_all();
  for (const auto &w : catalog_.worlds)
    worlds_.append(w.id, w.name + (w.earth ? " · recorte nativo" : ""));
  worlds_.set_active_id(world_id_);
  regions_.remove_all();
  bool have = false;
  for (const auto &p : catalog_.placements)
    if (p.world_id == world_id_) {
      const auto r =
          std::find_if(catalog_.regions.begin(), catalog_.regions.end(),
                       [&](const auto &a) { return a.id == p.region_id; });
      if (r == catalog_.regions.end())
        continue;
      regions_.append(p.id, r->name + (p.enabled ? "" : " · oculta"));
      if (p.id == placement_id_)
        have = true;
    }
  if (!have) {
    placement_id_.clear();
    for (const auto &p : catalog_.placements)
      if (p.world_id == world_id_ && p.enabled) {
        placement_id_ = p.id;
        break;
      }
  }
  regions_.set_active_id(placement_id_);
  features_.remove_all();
  if (frame_)
    for (const auto &p : frame_->items)
      if (p.placement.id == placement_id_)
        features_.append(p.feature.id, p.feature.name);
  features_.set_active_id(selected_id_);

  mercator_button_.set_active(view_.mercator);
  for (auto [layer, button] : layer_buttons_)
    button->set_active((view_.mask & (1U << static_cast<unsigned>(layer))) !=
                       0);
  loading_ = false;
  sync_themes();
}
void UnifiedCartographyWorkspace::inspector() {
  loading_ = true;
  const auto *r = region();
  heading_.set_text(r ? r->name
                      : "Escolha uma região ou insira a amostra vetorial.");
  source_.set_text(
      r ? r->source + "\n" +
              (r->frozen
                   ? "Versão de referência; crie uma derivação para editar."
                   : "Versão de trabalho editável.") +
              "\nOrigem regional: " +
              (r->parent_id.empty() ? "não derivada" : r->parent_id)
        : "");
  const auto *p = placement();
  if (insertion_)
    p = &*insertion_;
  if (p) {
    anchor_lon_.set_value(p->anchor.longitude);
    anchor_lat_.set_value(p->anchor.latitude);
    heading_angle_.set_value(p->heading);
    physical_scale_.set_value(p->scale);
  }
  selection_.set_text(selected_ ? kind_name(selected_->kind) + " · " +
                                      selected_->name + "\n" + selected_->note
                                : "Selecione um elemento no mapa ou na lista.");
  parts_.remove_all();
  vertices_.remove_all();
  if (selected_) {
    if (part_index_ >= selected_->paths.size())
      part_index_ = 0;
    for (std::size_t i = 0; i < selected_->paths.size(); ++i)
      parts_.append(std::to_string(i), "Parte " + std::to_string(i + 1));
    parts_.set_active(static_cast<int>(part_index_));
    if (!selected_->paths.empty()) {
      const auto &part = selected_->paths[part_index_];
      if (vertex_index_ >= part.size())
        vertex_index_ = 0;
      for (std::size_t i = 0; i < part.size(); ++i)
        vertices_.append(std::to_string(i), "Vértice " + std::to_string(i + 1));
      vertices_.set_active(static_cast<int>(vertex_index_));
      if (!part.empty()) {
        const bool geo = r && r->geographic;
        spin(x_, geo ? -180 : 0, geo ? 180 : r->width_m / 1000,
             geo ? .001 : .001, geo ? 6 : 3);
        spin(y_, geo ? -85 : 0, geo ? 85 : r->height_m / 1000,
             geo ? .001 : .001, geo ? 6 : 3);
        x_.set_value(part[vertex_index_].x / (geo ? 1 : 1000));
        y_.set_value(part[vertex_index_].y / (geo ? 1 : 1000));
        units_.set_text(
            geo ? "Longitude e latitude em graus; precisão herdada da fonte."
                : "Coordenadas locais em quilômetros; edição em metros.");
      }
    }
  } else
    units_.set_text("");
  loading_ = false;
  actions();
}
void UnifiedCartographyWorkspace::actions() {
  const bool ready = !project_path_.empty() && !busy_ && !real_active_;
  for (auto &[layer, button] : layer_buttons_) {
    (void)layer;
    button->set_sensitive(!real_active_);
  }
  worlds_.set_sensitive(!real_active_);
  worlds_.set_visible(!real_active_);
  native_real_.set_sensitive(!catalog_.worlds.empty());
  project_map_.set_visible(real_active_);
  native_real_.set_visible(real_active_);
  mercator_button_.set_sensitive(!real_active_);
  native_tools_->set_visible(!real_active_);
  generation_expander_.set_visible(!real_active_);
  formation_strength_.set_sensitive(terrain_family_.get_active_id() != "mixed");
  relief_controls_->set_visible(!real_active_);
  depth_controls_->set_visible(!real_active_);
  formation_heading_.set_sensitive(terrain_family_.get_active_id() ==
                                   "cordillera");
  sync_themes();
  generator_button_.set_sensitive(!project_path_.empty() && !real_active_ &&
                                  !ecology_recipe_ && !hydro_recipe_ &&
                                  !hydro_patch_);
  generation_preview_button_.set_sensitive(ready && !ecology_recipe_ &&
                                           !hydro_recipe_ && !hydro_patch_);
  fork_world_.set_sensitive(
      ready && world() && !generation_ && !ecology_recipe_ && !hydro_recipe_ &&
      !hydro_patch_ && !insertion_ && !brush_ && compare_.empty());
  generation_accept_.set_visible(generation_.has_value());
  generation_discard_.set_visible(generation_.has_value());
  generation_accept_.set_sensitive(
      ready && frame_ && frame_->error.empty() && frame_->generated &&
      generation_ && frame_->generated->planet.id == generation_->id);
  const bool ecology_ready = ready && world() && !world()->earth &&
                             !generation_ && !brush_ && !hydro_recipe_ &&
                             !hydro_patch_ && !insertion_ && compare_.empty() &&
                             frame_ && frame_->source_planet;
  ecology_controls_->set_visible(!real_active_);
  ecology_preview_.set_sensitive(ecology_ready);
  ecology_apply_.set_sensitive(ecology_ready && frame_->ecology_preview &&
                               ecology_recipe_.has_value());
  ecology_apply_.set_visible(ecology_recipe_.has_value());
  ecology_discard_.set_visible(ecology_recipe_.has_value());
  ecology_restore_.set_sensitive(ecology_ready && !ecology_recipe_ &&
                                 !hydro_recipe_ && !hydro_patch_ &&
                                 !ecology_versions_.get_active_id().empty());
  ecology_save_name_.set_sensitive(
      ecology_ready && !ecology_recipe_ && !hydro_recipe_ && !hydro_patch_ &&
      ecology_selected_ && frame_->ecology && !frame_->ecology_stale);
  ecology_inspect_.set_sensitive(ecology_ready && frame_->ecology &&
                                 !frame_->ecology->cells.empty() &&
                                 !frame_->ecology_stale);
  const auto *r = region();
  const bool editable = ready && !generation_ && !ecology_recipe_ &&
                        !hydro_recipe_ && !hydro_patch_ && r && !r->frozen &&
                        compare_.empty() && !insertion_ && !brush_;
  insert_.set_sensitive(ready && !generation_ && !ecology_recipe_ &&
                        !hydro_recipe_ && !hydro_patch_ && world() &&
                        !world()->earth);
  fork_.set_sensitive(ready && !generation_ && !ecology_recipe_ &&
                      !hydro_recipe_ && !hydro_patch_ && placement() &&
                      !insertion_ && compare_.empty() && !brush_);
  origin_.set_sensitive(ready && !generation_ && !ecology_recipe_ &&
                        !hydro_recipe_ && !hydro_patch_ && r &&
                        !r->parent_id.empty());
  fit_region_.set_sensitive(ready && (placement() || insertion_));
  coordinates_.set_sensitive(editable && selected_.has_value());
  new_feature_.set_sensitive(editable);
  insert_vertex_.set_sensitive(editable && selected_ && !point_kind(selected_->kind));
  remove_vertex_.set_sensitive(editable && selected_ && !point_kind(selected_->kind));
  editing_.set_sensitive(editable);
  entity_.set_sensitive(selected_ && !selected_->entity_id.empty());
  unbind_.set_sensitive(editable && selected_ && !selected_->entity_id.empty());
  undo_button_.set_sensitive(ready && !generation_ && !ecology_recipe_ &&
                             !hydro_recipe_ && !hydro_patch_ &&
                             !undo_.empty() && compare_.empty());
  redo_button_.set_sensitive(ready && !generation_ && !ecology_recipe_ &&
                             !hydro_recipe_ && !hydro_patch_ &&
                             !redo_.empty() && compare_.empty());
  apply_.set_visible(insertion_.has_value());
  discard_.set_visible(insertion_.has_value() || brush_.has_value());
  apply_.set_sensitive(ready && insertion_.has_value());
  discard_.set_sensitive(insertion_.has_value() || brush_.has_value());
  preview_.set_sensitive(ready && !generation_ && !ecology_recipe_ &&
                         !hydro_recipe_ && !hydro_patch_ &&
                         ((r && !r->geographic) || insertion_));
  const bool terrain = ready && !generation_ && !ecology_recipe_ &&
                       !hydro_recipe_ && !hydro_patch_ && world() &&
                       !world()->earth;
  terrain_preview_button_.set_sensitive(terrain && !insertion_);
  terrain_apply_.set_sensitive(terrain && terrain_preview_);
  terrain_undo_button_.set_sensitive(terrain && !terrain_undo_.empty() &&
                                     !brush_);
  terrain_redo_button_.set_sensitive(terrain && !terrain_redo_.empty() &&
                                     !brush_);
  terrain_protect_.set_sensitive(terrain);
  terrain_unprotect_.set_sensitive(terrain);
  advanced_actions();
  sync_workspace_layout();
}
void UnifiedCartographyWorkspace::persist_view() {
  if (generation_ || ecology_recipe_ || hydro_recipe_ || hydro_patch_ ||
      project_path_.empty() || world_id_.empty() || !frame_ ||
      frame_->world.id != world_id_)
    return;
  try {
    view_.selected_placement = placement_id_;
    Repository(project_path_).save_view(world_id_, view_);
  } catch (const std::exception &e) {
    status_.set_text(e.what());
  }
}
void UnifiedCartographyWorkspace::switch_world(const std::string &id) {
  if (real_active_)
    show_project_map();
  if (id.empty() || id == world_id_)
    return;
  if (before_ecology_)
    view_ = *before_ecology_;
  before_ecology_.reset();
  if (before_hydro_)
    view_ = *before_hydro_;
  clear_advanced_previews();
  ecology_recipe_.reset();
  ecology_selected_ = 0;
  persist_view();
  generation_.reset();
  ecology_recipe_.reset();
  before_generation_.reset();
  world_id_ = id;
  placement_id_.clear();
  selected_id_.clear();
  selected_.reset();
  insertion_.reset();
  terrain_preview_.reset();
  brush_.reset();
  undo_.clear();
  redo_.clear();
  terrain_undo_.clear();
  terrain_redo_.clear();
  compare_.clear();
  loading_ = true;
  origin_.set_active(false);
  loading_ = false;
  queue(true);
}
void UnifiedCartographyWorkspace::set_layer(Layer l, bool value) {
  if (real_active_)
    return;
  const unsigned bit = 1U << static_cast<unsigned>(l);
  if (value)
    view_.mask |= bit;
  else
    view_.mask &= ~bit;
  queue();
  persist_view();
}
void UnifiedCartographyWorkspace::zoom(double factor) {
  if (real_active_ && reference_) {
    reference_->zoom(factor > 1 ? 1 : -1);
    return;
  }
  view_.camera.zoom = std::clamp(view_.camera.zoom * factor, .5, 16384.0);
  queue();
  persist_view();
}
void UnifiedCartographyWorkspace::focus_region() {
  if (!world())
    return;
  const auto *p = insertion_ ? &*insertion_ : placement();
  if (!p)
    return;
  auto r = std::find_if(catalog_.regions.begin(), catalog_.regions.end(),
                        [&](const auto &v) { return v.id == p->region_id; });
  if (r == catalog_.regions.end())
    return;
  try {
    const auto full=r->geographic?Repository(project_path_).region(r->id):*r;
    view_.camera =
        fit_region(full, *p, *world(), std::max(1, canvas_.get_width()),
                   std::max(1, canvas_.get_height()), view_.mercator);
    queue();
    persist_view();
  } catch (const std::exception &e) {
    report(e);
  }
}
void UnifiedCartographyWorkspace::start_insert() {
  try {
    if (!world() || world()->earth)
      return;
    auto r = std::find_if(
        catalog_.regions.begin(), catalog_.regions.end(),
        [](const auto &v) { return !v.geographic && v.parent_id.empty(); });
    if (r == catalog_.regions.end())
      throw std::runtime_error("Região de origem não encontrada.");
    Placement p;
    p.world_id = world_id_;
    p.region_id = r->id;
    p.anchor = view_.camera.center;
    insertion_ = p;
    compare_.clear();
    preview_insertion(p);
    focus_region();
    show_workspace_page("regions");
  } catch (const std::exception &e) {
    report(e);
  }
}
void UnifiedCartographyWorkspace::preview_insertion(Placement p) {
  try {
    const auto r =
        std::find_if(catalog_.regions.begin(), catalog_.regions.end(),
                     [&](const auto &a) { return a.id == p.region_id; });
    if (r == catalog_.regions.end() || !world())
      throw std::runtime_error("Região indisponível.");
    validate(*r, p, *world());
    insertion_ = p;
    brush_.reset();
    terrain_preview_.reset();
    inspector();
    queue();
  } catch (const std::exception &e) {
    report(e);
  }
}
void UnifiedCartographyWorkspace::apply_insertion() {
  try {
    if (!insertion_)
      return;
    Placement p;
    if (insertion_->id.empty())
      p = Repository(project_path_)
              .insert(insertion_->region_id, world_id_, *insertion_, true);
    else {
      const auto old =
          std::find_if(catalog_.placements.begin(), catalog_.placements.end(),
                       [&](const auto &v) { return v.id == insertion_->id; });
      if (old == catalog_.placements.end())
        throw std::runtime_error("Inserção de origem indisponível.");
      p = Repository(project_path_).move(*old, *insertion_);
    }
    placement_id_ = p.id;
    view_.selected_placement = p.id;
    insertion_.reset();
    selected_.reset();
    selected_id_.clear();
    persist_view();
    queue();
  } catch (const std::exception &e) {
    report(e);
  }
}
void UnifiedCartographyWorkspace::discard_preview() {
  insertion_.reset();
  brush_.reset();
  terrain_preview_.reset();
  queue();
}
void UnifiedCartographyWorkspace::fork_selected() {
  try {
    const auto *p = placement();
    const auto *r = region();
    if (!p || !r)
      return;
    auto fork = Repository(project_path_).fork(*p, r->name + " — alternativa");
    placement_id_ = fork.id;
    selected_.reset();
    selected_id_.clear();
    undo_.clear();
    redo_.clear();
    compare_.clear();
    loading_ = true;
    origin_.set_active(false);
    loading_ = false;
    persist_view();
    queue();
  } catch (const std::exception &e) {
    report(e);
  }
}
void UnifiedCartographyWorkspace::compare_origin(bool yes) {
  compare_ = yes ? placement_id_ : "";
  selected_.reset();
  selected_id_.clear();
  loading_ = true;
  origin_.set_active(yes);
  loading_ = false;
  queue();
}
void UnifiedCartographyWorkspace::select_feature(const std::string &id) {
  if (!frame_)
    return;
  auto i = std::find_if(frame_->items.begin(), frame_->items.end(),
                        [&](const auto &p) { return p.feature.id == id; });
  if (i == frame_->items.end())
    return;
  selected_ = i->feature;
  selected_id_ = id;
  placement_id_ = i->placement.id;
  view_.selected_placement = placement_id_;
  part_index_ = 0;
  vertex_index_ = 0;
  loading_ = true;
  regions_.set_active_id(placement_id_);
  features_.set_active_id(selected_id_);
  loading_ = false;
  inspector();
  show_workspace_page("regions");
  persist_view();
  canvas_.queue_draw();
}
void UnifiedCartographyWorkspace::commit(const Feature &before,
                                         const Feature &desired,
                                         bool remember) {
  const auto previous = before;
  const auto after = Repository(project_path_).replace(previous, desired);
  selected_ = after;
  selected_id_ = after.id;
  if (remember) {
    undo_.push_back({previous, after});
    if (undo_.size() > 20)
      undo_.erase(undo_.begin());
    redo_.clear();
  }
  inspector();
  queue();
}
void UnifiedCartographyWorkspace::edit_vertex(std::size_t part,
                                              std::size_t vertex, Point xy) {
  if (!selected_)
    throw std::runtime_error("Selecione um elemento.");
  if (!compare_.empty())
    throw std::runtime_error("Volte à versão de trabalho para editar.");
  auto desired = *selected_;
  desired.paths.at(part).at(vertex) = xy;
  commit(*selected_, desired);
}
void UnifiedCartographyWorkspace::history(bool redo) {
  try {
    auto &from = redo ? redo_ : undo_;
    auto &to = redo ? undo_ : redo_;
    if (from.empty())
      return;
    auto edit = from.back();
    const auto recorded = redo ? edit.before : edit.after,
               desired = redo ? edit.after : edit.before;
    Repository repo(project_path_);
    const auto current = repo.region(recorded.region_id);
    auto found =
        std::find_if(current.features.begin(), current.features.end(),
                     [&](const auto &f) { return f.id == recorded.id; });
    if (found == current.features.end() || !same_geometry(*found, recorded))
      throw std::runtime_error("O traçado mudou fora deste histórico; reabra a "
                               "versão antes de editar.");
    auto applied = repo.replace(*found, desired);
    if (redo)
      edit.after = applied;
    else
      edit.before = applied;
    from.pop_back();
    to.push_back(edit);
    selected_ = applied;
    selected_id_ = applied.id;
    inspector();
    queue();
  } catch (const std::exception &e) {
    report(e);
  }
}
void UnifiedCartographyWorkspace::click(double x, double y) {
  if (!frame_ || busy_ || insertion_)
    return;
  try {
    const auto coordinate = carto::Projection(frame_->camera, frame_->width,
                                              frame_->height, frame_->mercator)
                                .coordinate({x, y});
    if (edit_map_point(coordinate))
      return;
  } catch (const std::exception &e) {
    report(e);
    return;
  }
  if (auto *item = carto::pick(*frame_, {x, y}))
    select_feature(item->feature.id);
  else if (view_.biomes && frame_->ecology && !frame_->ecology_stale &&
           !frame_->ecology->cells.empty()) {
    const auto coordinate = carto::Projection(frame_->camera, frame_->width,
                                              frame_->height, frame_->mercator)
                                .coordinate({x, y});
    if (auto *cell = ecology_at(*frame_->ecology, coordinate)) {
      open_layer(carto::MapTheme::Biomes);
      inspect_ecoregion(cell->region);
    }
  }
}
void UnifiedCartographyWorkspace::begin_drag(double x, double y) {
  dragged_ = false;
  drag_vertex_.reset();
  draft_feature_.reset();
  drag_camera_ = view_.camera;
  interaction_active_=frame_.has_value();
  if (!frame_ || busy_)
    return;
  if (map_mode_ == "eco-brush") {
    eco_drag_origin_ = carto::Point{x, y};
    editor_points_.clear();
    auto c = carto::Projection(frame_->camera, frame_->width, frame_->height,
                               frame_->mercator)
                 .coordinate({x, y});
    editor_points_.push_back({c.longitude, c.latitude});
    return;
  }
  if (editing_.get_active() && selected_ && region() && !region()->frozen &&
      compare_.empty()) {
    auto i = std::find_if(
        frame_->items.begin(), frame_->items.end(),
        [&](const auto &p) { return p.feature.id == selected_id_; });
    if (i != frame_->items.end()) {
      drag_vertex_ = pick_vertex(*i, {x, y});
      if (drag_vertex_) {
        drag_original_ = *selected_;
        draft_feature_ = *selected_;
      }
    }
  }
}
void UnifiedCartographyWorkspace::drag(double dx, double dy) {
  if (std::hypot(dx, dy) < 3)
    return;
  dragged_ = true;
  if (eco_drag_origin_ && frame_) {
    auto c =
        carto::Projection(frame_->camera, frame_->width, frame_->height,
                          frame_->mercator)
            .coordinate({eco_drag_origin_->x + dx, eco_drag_origin_->y + dy});
    if (editor_points_.size() < 128)
      editor_points_.push_back({c.longitude, c.latitude});
    return;
  }
  if (drag_vertex_ && draft_feature_ && frame_ && world()) {
    const auto *r = region();
    const auto *p = placement();
    if (!r || !p)
      return;
    const auto [part, vertex] = *drag_vertex_;
    Projection projection(drag_camera_, canvas_.get_width(),
                          canvas_.get_height(), view_.mercator);
    auto original = projection.screen(to_world(
        drag_original_.paths.at(part).at(vertex), *r, *p, world()->radius_m));
    try {
      auto point =
          to_local(projection.coordinate({original.x + dx, original.y + dy}),
                   *r, *p, world()->radius_m);
      if (!r->geographic) {
        point.x = std::round(point.x);
        point.y = std::round(point.y);
      }
      draft_feature_->paths.at(part).at(vertex) = point;
      canvas_.queue_draw();
    } catch (const std::exception &e) {
      status_.set_text(e.what());
    }
  } else {
    Projection p(drag_camera_, canvas_.get_width(), canvas_.get_height(),
                 view_.mercator);
    view_.camera.center = p.coordinate(
        {canvas_.get_width() / 2.0 - dx, canvas_.get_height() / 2.0 - dy});
    queue();
  }
}
void UnifiedCartographyWorkspace::end_drag() {
  const bool pan_moved=interaction_active_ && dragged_ && !drag_vertex_ && !eco_drag_origin_;
  interaction_active_=false;
  if (eco_drag_origin_) {
    eco_drag_origin_.reset();
    if (dragged_) {
      try {
        auto e = editable_ecology();
        std::vector<std::uint8_t> mask(e.cells.size());
        for (auto c : editor_points_) {
          auto part =
              ecology_circle(e, {c.x, c.y}, eco_brush_radius_.get_value());
          for (std::size_t i = 0; i < mask.size(); ++i)
            mask[i] = static_cast<std::uint8_t>(mask[i] || part[i]);
        }
        editor_points_.clear();
        ecology_edit_area(mask, std::stoi(eco_paint_.get_active_id()),
                          eco_area_name_.get_text(), eco_protect_.get_active());
      } catch (const std::exception &e) {
        report(e);
      }
    } else
      editor_points_.clear();
    return;
  }
  if (drag_vertex_ && draft_feature_) {
    try {
      if (!same_geometry(drag_original_, *draft_feature_))
        commit(drag_original_, *draft_feature_);
    } catch (const std::exception &e) {
      report(e);
    }
  }
  draft_feature_.reset();
  drag_vertex_.reset();
  if(pan_moved)queue();
  persist_view();
  canvas_.queue_draw();
}
void UnifiedCartographyWorkspace::draw(const Cairo::RefPtr<Cairo::Context> &cr,
                                       int w, int h) {
  const auto start = std::chrono::steady_clock::now();
  if (!frame_) {
    cr->set_source_rgb(.88, .9, .87);
    cr->paint();
    cr->set_source_rgb(.2, .25, .25);
    cr->set_font_size(16);
    cr->move_to(24, 48);
    cr->show_text("Composição cartográfica — preparando o mapa");
    return;
  }
  cr->save();
  try {
    Projection old(frame_->camera, frame_->width, frame_->height,
                   frame_->mercator),
        current(view_.camera, w, h, view_.mercator);
    const double ratio = current.pixels / old.pixels;
    const auto center = current.screen(frame_->camera.center);
    cr->translate(center.x - frame_->width * ratio / 2,
                  center.y - frame_->height * ratio / 2);
    cr->scale(ratio, ratio);
    carto::paint(cr, *frame_, selected_id_,
                 editing_.get_active() && compare_.empty());
  } catch (const std::exception &) {
  }
  cr->restore();
  if (draft_feature_ && world() && region() && placement()) {
    Projection projection(view_.camera, w, h, view_.mercator);
    cr->set_source_rgba(.9, .15, .08, .9);
    cr->set_line_width(3);
    for (const auto &part : draft_feature_->paths) {
      bool first = true;
      for (auto xy : part) {
        const auto p = projection.screen(
            to_world(xy, *region(), *placement(), world()->radius_m));
        if (first) {
          cr->move_to(p.x, p.y);
          first = false;
        } else
          cr->line_to(p.x, p.y);
      }
      cr->stroke();
    }
  }
  if (frame_)
    frame_->metrics.draw_ms = std::chrono::duration<double, std::milli>(
                                  std::chrono::steady_clock::now() - start)
                                  .count();
}
void UnifiedCartographyWorkspace::set_authoring_options(
    carto::AuthoringOptions options) {
  if (generation_)
    cancel_generation();
  authoring_options_ = std::move(options);
  const bool was_loading = loading_;
  loading_ = true;
  preserve_locks_.set_active(authoring_options_.preserve_locks);
  preserve_region_.set_active(authoring_options_.preserve_region);
  guide_vectors_.set_active(authoring_options_.guide_vectors);
  terrain_family_.set_active_id(authoring_options_.landform);
  formation_strength_.set_value(authoring_options_.formation_strength);
  formation_heading_.set_value(authoring_options_.formation_heading);
  slope_softening_.set_value(authoring_options_.slope_softening);
  ridge_detail_.set_value(authoring_options_.ridge_detail);
  fine_relief_.set_value(authoring_options_.fine_relief);
  talus_strength_.set_value(authoring_options_.talus_strength);
  fluvial_strength_.set_value(authoring_options_.fluvial_strength);
  loading_ = was_loading;
}
void UnifiedCartographyWorkspace::fork_current_world() {
  try {
    if (busy_ || !frame_ || !frame_->error.empty() || generation_ ||
        ecology_recipe_ || insertion_ || brush_ || !compare_.empty())
      throw std::runtime_error(
          "Finalize a prévia e aguarde o mapa para derivar.");
    persist_view();
    const auto created =
        Repository(project_path_)
            .fork_world(
                world_id_, frame_->world.name + " — derivação", frame_->epoch,
                frame_->source_planet ? frame_->source_planet->terrain_revision
                                      : -1);
    world_id_ = created.id;
    placement_id_.clear();
    selected_id_.clear();
    selected_.reset();
    undo_.clear();
    redo_.clear();
    terrain_undo_.clear();
    terrain_redo_.clear();
    authoring_options_ = {};
    queue(true);
  } catch (const std::exception &e) {
    report(e);
  }
}
void UnifiedCartographyWorkspace::show_real_map() {
  if (!reference_) {
    reference_ = std::make_unique<EarthReferenceWorkspace>();
    reference_->signal_cut_requested().connect(sigc::mem_fun(*this,&UnifiedCartographyWorkspace::prepare_atlas_region));
    map_stack_.add(*reference_, "earth");
    reference_->signal_changed().connect([this] {
      if (real_active_) {
        sync_themes();
        status_.set_text(
            reference_->error().empty()
                ? (reference_->loading()
                       ? "Carregando o mapa real e as camadas escolhidas…"
                       : "Mapa real pronto · acervo completo em consulta; "
                         "composição por camadas.")
                : reference_->error());
      }
    });
  }
  real_active_ = true;
  map_stack_.set_visible_child("earth");
  map_context_.set_text(
      "Mapa real · Terra · consulta do acervo. Use Criar região deste recorte para preparar uma referência e uma versão editável no Projeto.");
  reference_->open();
  actions();
}
void UnifiedCartographyWorkspace::show_project_map() {
  real_active_ = false;
  if (reference_)
    reference_->close();
  map_stack_.set_visible_child("native");
  map_context_.set_text(
      "Mundo do projeto · composição nativa editável. Camadas reúnem "
      "apresentação e ferramentas de geração.");
  actions();
  canvas_.queue_draw();
}
void UnifiedCartographyWorkspace::open_layer(carto::MapTheme theme) {
  show_workspace_page("layers");
  if (layout_ready_) {
    const auto key = std::to_string(static_cast<int>(theme));
    layer_pages_.set_visible_child(key);
    if (layer_choice_.get_active_id().raw() != key) layer_choice_.set_active_id(key);
  }
  generation_expander_.set_expanded(false);
  for (const auto &[id, section] : theme_sections_)
    section->set_expanded(id == theme);
  auto *section = theme_sections_.at(theme);
  section->grab_focus();
  Glib::signal_timeout().connect(
      sigc::mem_fun(*this, &UnifiedCartographyWorkspace::scroll_to_open_layer),
      300);
}
bool UnifiedCartographyWorkspace::scroll_to_open_layer() {
  if (auto adjustment = scroll_.get_vadjustment()) adjustment->set_value(0);
  return false;
}

void UnifiedCartographyWorkspace::set_depths(bool value) {
  if (real_active_) {
    set_theme(carto::MapTheme::Depths, value);
    return;
  }
  view_.depths = value;
  view_.mask |= 1;
  queue();
  persist_view();
}
void UnifiedCartographyWorkspace::set_theme(carto::MapTheme theme, bool value) {
  if (real_active_ && reference_) {
    reference_->set_layer(theme, value);
    return;
  }
  switch (theme) {
  case carto::MapTheme::Boundaries:
    set_layer(Layer::Boundaries, value);
    break;
  case carto::MapTheme::Places:
    set_layer(Layer::Places, value);
    break;
  case carto::MapTheme::Hydro:
    set_layer(Layer::Water, value);
    break;
  case carto::MapTheme::Relief:
    set_relief(value);
    break;
  case carto::MapTheme::Depths:
    set_depths(value);
    break;
  case carto::MapTheme::Biomes:
    if (!value && ecology_recipe_)
      cancel_ecology();
    view_.biomes = value;
    view_.mask |= 1;
    queue();
    persist_view();
    if (value)
      open_layer(carto::MapTheme::Biomes);
    break;
  }
  sync_themes();
}
void UnifiedCartographyWorkspace::sync_themes() {
  const bool previous = loading_;
  loading_ = true;
  for (const auto &spec : carto::map_themes) {
    bool active = false;
    std::string available;
    if (real_active_ && reference_) {
      active = (reference_->state().layers & carto::theme_bit(spec.id)) != 0;
      switch (spec.id) {
      case carto::MapTheme::Boundaries:
        available = "Acervo real: ADM1/ADM2 em países e territórios, com datas "
                    "e níveis administrativos variáveis.";
        break;
      case carto::MapTheme::Biomes:
        available = "Acervo real: RESOLVE Ecoregions 2017, 846 ecorregiões "
                    "classificadas e 14 biomas. Não representa cobertura atual "
                    "do solo.";
        break;
      case carto::MapTheme::Depths:
        available = "Acervo real: isolinhas oceânicas; consulta da cota da "
                    "curva, sem DEM ou profundidade arbitrária.";
        break;
      case carto::MapTheme::Places:
        available =
            "Acervo real: localidades GeoNames com leitura regional. Os IDs "
            "originais não foram preservados pela conversão da fonte.";
        break;
      case carto::MapTheme::Relief:
        available = "Acervo real: curvas positivas ETOPO 2022 a partir de 250 "
                    "m. Não é um DEM consultável.";
        break;
      case carto::MapTheme::Hydro:
        available = "Acervo real: rede modelada RiverATLAS e HydroLAKES. Não "
                    "garante permanência de água ou navegabilidade.";
        break;
      }
    } else {
      switch (spec.id) {
      case carto::MapTheme::Boundaries:
        active = (view_.mask & (1U << 5)) != 0;
        available = "Mostra limites internos inseridos. O recorte nativo real "
                    "conserva os limites brasileiros da fonte histórica.";
        break;
      case carto::MapTheme::Biomes:
        active = view_.biomes;
        available = "Biomas fictícios gerados por um modelo climático "
                    "heurístico; ecorregiões são áreas derivadas de clima, "
                    "altitude e continuidade. Classificação e paisagem compartilham as mesmas áreas. "
                    "Perfis visuais próprios preservam a edição. Não "
                    "reproduz a biogeografia real nem simula espécies.";
        break;
      case carto::MapTheme::Depths:
        active = view_.depths;
        available =
            "Profundidade do campo procedural por cor; a escala pertence à "
            "receita do mundo. Especializações oceânicas ainda planejadas.";
        break;
      case carto::MapTheme::Places:
        active = (view_.mask & (1U << 2)) != 0;
        available =
            "Localidades e pontes vetoriais, com seleção, edição e vínculos "
            "narrativos. Distribuição automática de povoações ainda planejada.";
        break;
      case carto::MapTheme::Relief:
        active = view_.relief && (view_.mask & 1);
        available = "Relevo procedural: misto, cordilheiras, planaltos e "
                    "bacias amplas. Formação morfológica heurística na grade "
                    "global; não simula tectônica ou drenagem.";
        break;
      case carto::MapTheme::Hydro:
        active = (view_.mask & (1U << 1)) != 0;
        available = "Rede gerada com drenagem, acumulação, bacias, lagos e "
                    "ordem dos rios; "
                    "orientações autorais e consulta na mesma composição. "
                    "Escala global e escoamento heurístico.";
        break;
      }
    }
    if (theme_buttons_.contains(spec.id)) {
      theme_buttons_.at(spec.id)->set_active(active);
      const bool native_real = world() && world()->earth && !generation_;
      theme_buttons_.at(spec.id)->set_sensitive(
          real_active_ ||
          (!(native_real && (spec.id == carto::MapTheme::Relief ||
                             spec.id == carto::MapTheme::Depths ||
                             spec.id == carto::MapTheme::Biomes))));
    }
    if (theme_info_.contains(spec.id))
      theme_info_.at(spec.id)->set_text(available + "\nFuturo no fictício: " +
                                        std::string(spec.planned) + ".");
  }
  mercator_button_.set_active(real_active_ || view_.mercator);
  depths_style_.set_active(view_.depths);
  ecology_view_.set_active_id(view_.biome_landscape ? "landscape" : "classification");
  ecology_opacity_.set_value(view_.ecology_opacity);
  ecology_borders_.set_active(view_.ecoregions);
  loading_ = previous;
  sync_workspace_layout();
}

void UnifiedCartographyWorkspace::preview_ecology(
    carto::EcologyOptions options) {
  try {
    if (real_active_ || generation_ || brush_ || hydro_recipe_ ||
        hydro_patch_ || !frame_ || !frame_->source_planet ||
        frame_->world.earth || insertion_ || !compare_.empty())
      throw std::runtime_error("Aceite um mundo fictício e finalize a prévia "
                               "de relevo antes de gerar biomas.");
    validate(options);
    if (!ecology_recipe_)
      before_ecology_ = view_;
    const bool guard = loading_;
    loading_ = true;
    ecology_temperature_.set_value(options.equator_c);
    ecology_moisture_.set_value(options.moisture);
    ecology_seasonality_.set_value(options.seasonality);
    ecology_wind_.set_value(options.wind_degrees);
    ecology_orography_.set_value(options.orography);
    loading_ = guard;
    if (ecology_edit_)
      ecology_basis_ = ecology_edit_;
    ecology_edit_.reset();
    ecology_recipe_ = options;
    view_.biomes = true;
    view_.mask |= 1;
    open_layer(carto::MapTheme::Biomes);
    queue();
  } catch (const std::exception &e) {
    report(e);
  }
}
void UnifiedCartographyWorkspace::accept_ecology() {
  try {
    if (busy_ || !frame_ || !frame_->error.empty() ||
        !frame_->ecology_preview || !frame_->ecology || !ecology_recipe_ ||
        frame_->ecology->options != *ecology_recipe_)
      throw std::runtime_error("Aguarde a prévia atual de biomas.");
    EcologyRepository(project_path_)
        .accept(world_id_, *frame_->ecology, frame_->epoch,
                frame_->ecology_binding_revision);
    ecology_recipe_.reset();
    before_ecology_.reset();
    ecology_edit_.reset();
    ecology_basis_.reset();
    ecology_undo_.clear();
    ecology_redo_.clear();
    view_.biomes = true;
    persist_view();
    queue();
  } catch (const std::exception &e) {
    report(e);
  }
}
void UnifiedCartographyWorkspace::cancel_ecology() {
  if (before_ecology_)
    view_ = *before_ecology_;
  before_ecology_.reset();
  ecology_recipe_.reset();
  ecology_edit_.reset();
  ecology_basis_.reset();
  ecology_undo_.clear();
  ecology_redo_.clear();
  editor_points_.clear();
  queue();
}
void UnifiedCartographyWorkspace::refresh_ecology_controls() {
  const bool guard = loading_;
  loading_ = true;
  if (!frame_ || !frame_->ecology)
    ecology_legend_.set_text(
        "Sem camada ecológica neste mundo. Gere uma prévia e aplique para "
        "criar uma versão, sem alterar o relevo.");
  else {
    const auto &e = *frame_->ecology;
    std::array<double, 64> areas{};
    for (const auto &r : e.regions)
      areas[static_cast<std::size_t>(r.biome)] += r.area_km2;
    std::string summary = frame_->ecology_preview
                              ? "Prévia não salva"
                              : "Versão " + std::to_string(e.ordinal);
    if (frame_->ecology_stale)
      summary += " · terreno alterado; atualize a camada antes de exibi-la";
    summary += std::string("\n") + std::to_string(e.regions.size()) +
               " ecorregiões fictícias. Classes presentes:\n";
    for (std::size_t i = 1; i < areas.size(); ++i)
      if (areas[i] > 0)
        summary += "• " + biome_name(e, static_cast<int>(i)) + " (" +
                   number(areas[i], 0) + " km²)\n";
    ecology_legend_.set_text(summary);
    if (ecology_selected_version_ != e.version_id) {
      ecology_selected_ = 0;
      if (!ecology_selected_uid_.empty()) {
        auto selected = std::find_if(
            e.regions.begin(), e.regions.end(),
            [&](const auto &r) { return r.uid == ecology_selected_uid_; });
        if (selected != e.regions.end())
          ecology_selected_ = selected->id;
        else
          ecology_selected_uid_.clear();
      }
      ecology_selected_version_ = e.version_id;
      if (!frame_->ecology_preview) {
        ecology_temperature_.set_value(e.options.equator_c);
        ecology_moisture_.set_value(e.options.moisture);
        ecology_seasonality_.set_value(e.options.seasonality);
        ecology_wind_.set_value(e.options.wind_degrees);
        ecology_orography_.set_value(e.options.orography);
      }
      ecology_name_.set_text("");
      ecology_note_.set_text("");
      ecology_selection_.set_text("");
    }
  }
  const auto prior = ecology_versions_.get_active_id().raw();
  ecology_versions_.remove_all();
  if (!project_path_.empty() && !world_id_.empty()) {
    const auto versions = EcologyRepository(project_path_).versions(world_id_);
    bool exists = false;
    for (const auto &v : versions) {
      ecology_versions_.append(v.id, "Versão " + std::to_string(v.ordinal) +
                                         " · " + v.created_at);
      if (v.id == prior)
        exists = true;
    }
    if (exists)
      ecology_versions_.set_active_id(prior);
    else if (frame_ && frame_->ecology)
      ecology_versions_.set_active_id(frame_->ecology->version_id);
  }
  loading_ = guard;
  if (ecology_selected_)
    inspect_ecoregion(ecology_selected_);
}
void UnifiedCartographyWorkspace::inspect_ecoregion(std::uint32_t id) {
  if (!frame_ || !frame_->ecology || !id ||
      id > frame_->ecology->regions.size())
    return;
  ecology_selected_ = id;
  const auto &r = frame_->ecology->regions[id - 1];
  ecology_selected_uid_ = r.uid;
  refresh_ecoregion_choices();
  const bool guard = loading_;
  loading_ = true;
  eco_regions_.set_active_id(std::to_string(id));
  eco_entity_.set_active_id(r.entity_id);
  loading_ = guard;
  ecology_name_.set_text(r.name);
  ecology_note_.set_text(r.note);
  ecology_selection_.set_text(
      biome_name(*frame_->ecology, r.biome) +
      "\nÁrea: " + number(r.area_km2, 0) + " km² · temperatura de referência " +
      number(r.temperature_c, 1) + " °C · precipitação estimada " +
      number(r.rain_mm, 0) + " mm/ano. Modelo de autoria, não observação.");
  actions();
}

void UnifiedCartographyWorkspace::open_generator() {
  show_workspace_page("world");
  generation_expander_.set_expanded(true);
  if (auto adjustment = scroll_.get_vadjustment())
    adjustment->set_value(0);
}
void UnifiedCartographyWorkspace::set_mercator(bool value) {
  if (real_active_)
    return;
  if (value != view_.mercator && canvas_.get_width() > 0 &&
      canvas_.get_height() > 0) {
    const int width = canvas_.get_width(), height = canvas_.get_height();
    const double before = view_.mercator ? std::min(width, height)
                                         : std::min(width, 2 * height),
                 after = value ? std::min(width, height)
                               : std::min(width, 2 * height);
    view_.camera.zoom =
        std::clamp(view_.camera.zoom * before / after, .5, 16384.0);
  }
  view_.mercator = value;
  queue();
  persist_view();
}
void UnifiedCartographyWorkspace::set_relief(bool value) {
  if (real_active_) {
    set_theme(carto::MapTheme::Relief, value);
    return;
  }
  view_.relief = value;
  view_.mask |= 1;
  queue();
  persist_view();
}
void UnifiedCartographyWorkspace::preview_generation(project::geo::Planet p) {
  try {
    if (ecology_recipe_ || hydro_recipe_ || hydro_patch_)
      throw std::runtime_error(
          "Finalize a prévia de biomas antes de gerar outro mundo.");
    project::geo::validate(p);
    if (p.generator != 2 && p.generator != 3)
      throw std::runtime_error("Escolha o gerador 2 ou 3.");
    if (!before_generation_) {
      persist_view();
      before_generation_ = view_;
    }
    const bool previous_loading = loading_;
    loading_ = true;
    if (p.generator == 2 && (authoring_options_.preserve_locks ||
                             authoring_options_.preserve_region ||
                             authoring_options_.guide_vectors ||
                             authoring_options_.landform != "mixed" ||
                             authoring_options_.slope_softening > 0 ||
                             authoring_options_.ridge_detail > 0 ||
                             authoring_options_.talus_strength > 0 ||
                             authoring_options_.fluvial_strength > 0 || authoring_options_.fine_relief>0))
      throw std::runtime_error(
          "Preservação e orientação vetorial exigem Relevo estruturado · "
          "gerador 3. Troque o método ou desmarque essas opções.");
    generation_algorithm_.set_active_id(std::to_string(p.generator));
    preserve_locks_.set_active(authoring_options_.preserve_locks);
    preserve_region_.set_active(authoring_options_.preserve_region);
    guide_vectors_.set_active(authoring_options_.guide_vectors);
    terrain_family_.set_active_id(authoring_options_.landform);
    formation_strength_.set_value(authoring_options_.formation_strength);
    formation_heading_.set_value(authoring_options_.formation_heading);
    slope_softening_.set_value(authoring_options_.slope_softening);
    ridge_detail_.set_value(authoring_options_.ridge_detail);
  fine_relief_.set_value(authoring_options_.fine_relief);
    talus_strength_.set_value(authoring_options_.talus_strength);
    fluvial_strength_.set_value(authoring_options_.fluvial_strength);
    generation_name_.set_text(p.name);
    generation_seed_.set_value(static_cast<double>(p.seed));
    generation_water_.set_value(p.water_percent);
    generation_height_.set_value(p.height_m);
    generation_depth_.set_value(p.depth_m);
    generation_shape_.set_active_id(p.fragmentation == 1  ? "1"
                                    : p.fragmentation > 4 ? "7"
                                                          : "3");
    loading_ = previous_loading;
    generation_ = std::move(p);
    brush_.reset();
    terrain_preview_.reset();
    insertion_.reset();
    compare_.clear();
    selected_.reset();
    selected_id_.clear();
    view_.camera = {{0, 0}, 1};
    view_.mercator = false;
    view_.mask |= 1;
    open_generator();
    queue();
  } catch (const std::exception &e) {
    report(e);
  }
}
void UnifiedCartographyWorkspace::cancel_generation() {
  generation_.reset();
  if (before_generation_)
    view_ = *before_generation_;
  before_generation_.reset();
  generation_info_.set_text(
      "Prévia descartada; a origem permanece preservada.");
  queue();
}
void UnifiedCartographyWorkspace::accept_generation() {
  try {
    if (busy_ || !frame_ || !frame_->error.empty() || !frame_->generated ||
        !generation_ || frame_->generated->planet.id != generation_->id)
      throw std::runtime_error(
          "Aguarde uma prévia válida da solicitação atual.");
    const auto parent = frame_->source_planet ? world_id_ : "";
    const auto created =
        Repository(project_path_)
            .accept_generation(*frame_->generated, parent, frame_->epoch,
                               frame_->parent_terrain_revision,
                               copy_regions_.get_active() && !parent.empty(),
                               authoring_options_, frame_->authoring_report);
    generation_.reset();
    before_generation_.reset();
    world_id_ = created.id;
    placement_id_.clear();
    selected_id_.clear();
    selected_.reset();
    undo_.clear();
    redo_.clear();
    terrain_undo_.clear();
    terrain_redo_.clear();
    view_.selected_placement.clear();
    Repository(project_path_).save_view(created.id, view_);
    queue(true);
  } catch (const std::exception &e) {
    report(e);
  }
}
void UnifiedCartographyWorkspace::preview_terrain() {
  try {
    if (!world() || world()->earth || !frame_)
      return;
    project::geo::TerrainBrush b;
    b.planet_id = world()->planet_id;
    b.center = view_.camera.center;
    b.radius_degrees = terrain_radius_.get_value();
    b.strength_m = terrain_strength_.get_value_as_int();
    const auto mode = terrain_mode_.get_active_id();
    b.mode = mode == "lower"    ? project::geo::TerrainEditMode::Lower
             : mode == "smooth" ? project::geo::TerrainEditMode::Smooth
                                : project::geo::TerrainEditMode::Raise;
    brush_ = b;
    insertion_.reset();
    queue();
  } catch (const std::exception &e) {
    report(e);
  }
}
void UnifiedCartographyWorkspace::apply_terrain() {
  try {
    if (!terrain_preview_)
      return;
    service_.cartography().apply_terrain(*terrain_preview_, terrain_revision_);
    terrain_undo_.push_back({*terrain_preview_});
    if (terrain_undo_.size() > 10)
      terrain_undo_.erase(terrain_undo_.begin());
    terrain_redo_.clear();
    brush_.reset();
    terrain_preview_.reset();
    queue();
  } catch (const std::exception &e) {
    report(e);
  }
}
void UnifiedCartographyWorkspace::terrain_history(bool redo) {
  try {
    auto &from = redo ? terrain_redo_ : terrain_undo_;
    auto &to = redo ? terrain_undo_ : terrain_redo_;
    if (from.empty())
      return;
    auto edit = from.back();
    service_.cartography().apply_terrain(edit.patch, terrain_revision_, !redo);
    from.pop_back();
    to.push_back(std::move(edit));
    queue();
  } catch (const std::exception &e) {
    report(e);
  }
}
void UnifiedCartographyWorkspace::protect_terrain() {
  try {
    if (!world() || world()->earth)
      return;
    project::geo::TerrainLock lock{
        project::new_uuid(), world()->planet_id,          "Área preservada",
        view_.camera.center, terrain_radius_.get_value(), project::utc_now()};
    service_.cartography().add_terrain_lock(lock);
    brush_.reset();
    terrain_preview_.reset();
    queue();
    status_.set_text(
        "Área protegida: pincéis que a interceptarem serão recusados.");
  } catch (const std::exception &e) {
    report(e);
  }
}
void UnifiedCartographyWorkspace::unprotect_terrain() {
  try {
    if (!world() || world()->earth)
      return;
    for (const auto &lock :
         service_.cartography().terrain_locks(world()->planet_id)) {
      const auto distance = project::geo::distance_m(
          lock.center, view_.camera.center, std::llround(world()->radius_m));
      const double radius =
          lock.radius_degrees * std::numbers::pi / 180 * world()->radius_m;
      if (distance <= radius)
        service_.cartography().remove_terrain_lock(lock);
    }
    brush_.reset();
    terrain_preview_.reset();
    queue();
  } catch (const std::exception &e) {
    report(e);
  }
}
void UnifiedCartographyWorkspace::reveal(const std::string &id) {
  if (!frame_ && !project_path_.empty()) {
    pending_reveal_ = id;
    queue();
    return;
  }
  if (real_active_)
    show_project_map();
  for (const auto &p : catalog_.placements) {
    auto r = std::find_if(catalog_.regions.begin(), catalog_.regions.end(),
                          [&](const auto &v) { return v.id == p.region_id; });
    if (r == catalog_.regions.end())
      continue;
    for (const auto &f : r->features)
      if (f.id == id || f.origin_id == id || f.entity_id == id) {
        persist_view();
        world_id_ = p.world_id;
        placement_id_ = p.id;
        selected_id_ = f.id;
        selected_.reset();
        if (const auto *w = world()) {
          const auto full=r->geographic?Repository(project_path_).region(r->id):*r;
          view_.camera =
              fit_region(full, p, *w, std::max(1, canvas_.get_width()),
                         std::max(1, canvas_.get_height()), view_.mercator);
        }
        view_.mask = all_layers;
        show_details(true);
        queue();
        return;
      }
  }
  status_.set_text("O uso pertence a uma região de origem ainda não inserida; "
                   "consulte sua derivação no mapa.");
}
} // namespace inde::ui

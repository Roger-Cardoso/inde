#include "inde/persistence/project_database_repository.hpp"
#include "inde/project/manifest.hpp"
#include "inde/ui/accessibility.hpp"
#include "unified_workspace.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <iomanip>
#include <numbers>
#include <set>
#include <sstream>
namespace inde::ui {
namespace {
using namespace carto;
void label(Gtk::Label &l) {
  l.set_xalign(0);
  l.set_wrap(true);
  l.set_selectable(true);
}
void field(Gtk::Box &b, const std::string &s, Gtk::Widget &w) {
  auto *l = Gtk::make_managed<Gtk::Label>(s);
  l->set_xalign(0);
  l->set_wrap(true);
  b.append(*l);
  b.append(w);
  set_accessible_label(w, s);
}
void spin(Gtk::SpinButton &s, double lo, double hi, double step, int digits,
          double value) {
  s.set_range(lo, hi);
  s.set_increments(step, step * 10);
  s.set_digits(static_cast<guint>(digits));
  s.set_numeric(true);
  s.set_value(value);
}
std::string number(double n, int decimals = 1) {
  std::ostringstream s;
  s << std::fixed << std::setprecision(decimals) << n;
  return s.str();
}
} // namespace
void UnifiedCartographyWorkspace::install_advanced_layers(Gtk::Box &water,
                                                          Gtk::Box &ecology) {
  hydro_controls_ = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 5);
  water.append(*hydro_controls_);
  spin(hydro_area_, 100, 1e7, 1000, 0, 25000);
  spin(hydro_runoff_, .01, 1, .05, 2, .35);
  spin(hydro_depth_, 1, 3000, 10, 0, 20);
  spin(hydro_closed_rain_, 0, 3000, 50, 0, 450);
  spin(hydro_seasonality_, 0, 1, .05, 2, .35);
  hydro_closed_.set_active(true);
  field(*hydro_controls_, "Área contribuinte mínima dos rios (km²)",
        hydro_area_);
  field(*hydro_controls_, "Fração de chuva convertida em escoamento",
        hydro_runoff_);
  field(*hydro_controls_, "Profundidade mínima dos lagos (m)", hydro_depth_);
  hydro_controls_->append(hydro_closed_);
  field(*hydro_controls_, "Chuva limite para bacia fechada (mm/ano)",
        hydro_closed_rain_);
  field(*hydro_controls_, "Contraste sazonal do escoamento",
        hydro_seasonality_);
  for (auto *b : {&hydro_preview_, &hydro_apply_, &hydro_cancel_})
    hydro_controls_->append(*b);
  hydro_basins_.set_tooltip_text(
      "Tonalidades de bacia e divisores vetoriais da drenagem modelada; "
      "pequenos divisores são reduzidos na vista leve.");
  hydro_controls_->append(hydro_basins_);
  hydro_dry_.set_tooltip_text("Mostra o cenário seco estimado; cursos sazonais ficam tracejados. A largura dos rios perenes acompanha a vazão local, em escala cartográfica.");
  hydro_controls_->append(hydro_dry_);
  label(hydro_summary_);
  hydro_controls_->append(hydro_summary_);
  hydro_draw_.append("inspect", "Consultar a rede");
  hydro_draw_.append("river", "Desenhar um rio");
  hydro_draw_.append("lake", "Desenhar um lago");
  hydro_draw_.append("hole", "Recortar ilha em lago autoral");
  hydro_draw_.set_active_id("inspect");
  field(*hydro_controls_, "Ação no mapa — água", hydro_draw_);
  field(*hydro_controls_, "Nome do rio ou lago", hydro_name_);
  hydro_name_.set_text("Água autoral");
  hydro_mode_.append("guide", "Orientar a geração");
  hydro_mode_.append("fixed", "Conservar curso autoral");
  hydro_mode_.append("information", "Representação cartográfica");
  hydro_mode_.set_active_id("guide");
  field(*hydro_controls_, "Papel do traçado", hydro_mode_);
  spin(hydro_level_, 0, 30000, 10, 0, 0);
  field(*hydro_controls_, "Cota do lago (m; zero usa a superfície calculada)",
        hydro_level_);
  hydro_fixed_.set_active(true);
  hydro_controls_->append(hydro_fixed_);
  hydro_controls_->append(hydro_guide_closed_);
  hydro_controls_->append(hydro_guide_seasonal_);
  hydro_controls_->append(hydro_add_);
  hydro_controls_->append(hydro_import_);
  field(*hydro_controls_, "Orientação autoral selecionada", hydro_saved_);
  hydro_controls_->append(hydro_remove_);
  hydro_controls_->append(hydro_update_);
  hydro_controls_->append(hydro_adjust_);
  hydro_controls_->append(hydro_adjust_apply_);
  hydro_controls_->append(hydro_adjust_cancel_);
  field(*hydro_controls_, "Histórico da hidrografia", hydro_versions_);
  hydro_controls_->append(hydro_restore_);
  hydro_controls_->append(hydro_inspect_);
  label(hydro_selection_);
  hydro_controls_->append(hydro_selection_);
  hydro_preview_.signal_clicked().connect([this] {
    carto::HydroOptions o;
    o.version = 2;
    o.stream_area_km2 = hydro_area_.get_value();
    o.runoff = hydro_runoff_.get_value();
    o.lake_depth_m = hydro_depth_.get_value();
    o.closed_rain_mm = hydro_closed_rain_.get_value();
    o.closed_basins = hydro_closed_.get_active();
    o.seasonality = hydro_seasonality_.get_value();
    o.climate = {
        ecology_temperature_.get_value(), ecology_moisture_.get_value(),
        ecology_seasonality_.get_value(), ecology_wind_.get_value(),
        ecology_orography_.get_value(),   1};
    auto guides = hydro_guides_;
    if (!hydro_recipe_ && frame_ && frame_->hydro)
      guides = frame_->hydro->guides;
    preview_hydrology(o, guides);
  });
  hydro_apply_.signal_clicked().connect(
      sigc::mem_fun(*this, &UnifiedCartographyWorkspace::accept_hydrology));
  hydro_cancel_.signal_clicked().connect(
      sigc::mem_fun(*this, &UnifiedCartographyWorkspace::cancel_hydrology));
  hydro_restore_.signal_clicked().connect([this] {
    try {
      if (!frame_)
        return;
      HydroRepository(project_path_)
          .restore(world_id_, hydro_versions_.get_active_id(),
                   frame_->hydro_binding_revision);
      queue();
    } catch (const std::exception &e) {
      report(e);
    }
  });
  hydro_basins_.signal_toggled().connect([this] {
    if (!loading_) {
      view_.hydro_basins = hydro_basins_.get_active();
      queue();
      persist_view();
    }
  });
  hydro_dry_.signal_toggled().connect([this] {
    if (!loading_) {
      view_.dry_season = hydro_dry_.get_active();
      queue();
      persist_view();
    }
  });
  hydro_draw_.signal_changed().connect([this] {
    hydro_add_.set_label(hydro_draw_.get_active_id() == "hole"
                             ? "Recortar ilha no lago"
                             : "Adicionar orientação desenhada");
    if (!loading_) {
      map_mode_ = hydro_draw_.get_active_id() == "inspect"
                      ? "inspect"
                      : "hydro-" + hydro_draw_.get_active_id().raw();
      if (suspended_tool_ != map_mode_)
        editor_points_.clear();
      suspended_tool_.clear();
      editor_status_.set_text("Clique no mapa para acrescentar pontos; rios "
                              "seguem a ordem nascente → foz.");
      queue();
    }
  });
  hydro_add_.signal_clicked().connect(
      sigc::mem_fun(*this, &UnifiedCartographyWorkspace::add_drawn_water));
  hydro_import_.signal_clicked().connect([this] {
    try {
      if (!frame_ || !placement())
        throw std::runtime_error("Selecione uma região vetorial inserida.");
      auto guides = hydro_recipe_ ? hydro_guides_
                                  : (frame_->hydro ? frame_->hydro->guides
                                                   : std::vector<HydroGuide>{});
      const auto r = Repository(project_path_).region(placement()->region_id);
      std::size_t added = 0;
      for (const auto &f : r.features)
        if (f.kind == Kind::River) {
          HydroGuide g;
          g.uid = "vector:" + placement()->id + ":" + f.id;
          g.name = f.name;
          g.note = "Orientação importada da região vetorial; a feição e seus "
                   "vínculos permanecem na composição.";
          g.mode = hydro_mode_.get_active_id();
          g.protected_area = true;
          for (const auto &path : f.paths) {
            std::vector<Point> points;
            for (auto p : path) {
              auto c = to_world(p, r, *placement(), frame_->world.radius_m);
              points.push_back({c.longitude, c.latitude});
            }
            g.paths.push_back(std::move(points));
          }
          auto old =
              std::find_if(guides.begin(), guides.end(),
                           [&](const auto &v) { return v.uid == g.uid; });
          if (old == guides.end())
            guides.push_back(g);
          else
            *old = g;
          ++added;
        }
      if (!added)
        throw std::runtime_error(
            "A região selecionada não contém rios vetoriais.");
      HydroOptions o = frame_->hydro ? frame_->hydro->options : HydroOptions{};
      o.version = 2;
      preview_hydrology(o, guides);
    } catch (const std::exception &e) {
      report(e);
    }
  });
  hydro_remove_.signal_clicked().connect([this] {
    try {
      auto guides = hydro_recipe_
                        ? hydro_guides_
                        : (frame_ && frame_->hydro ? frame_->hydro->guides
                                                   : std::vector<HydroGuide>{});
      const auto id = hydro_saved_.get_active_id().raw();
      std::erase_if(guides, [&](const auto &g) { return g.uid == id; });
      auto options =
          frame_ && frame_->hydro ? frame_->hydro->options : HydroOptions{};
      options.version = 2;
      preview_hydrology(options, guides);
    } catch (const std::exception &e) {
      report(e);
    }
  });
  hydro_update_.signal_clicked().connect([this] {
    try {
      if (!frame_ || !frame_->hydro)
        throw std::runtime_error(
            "Selecione uma orientação aceita ou da prévia.");
      auto guides = hydro_recipe_ ? hydro_guides_ : frame_->hydro->guides;
      auto id = hydro_saved_.get_active_id().raw();
      auto it = std::find_if(guides.begin(), guides.end(),
                             [&](const auto &g) { return g.uid == id; });
      if (it == guides.end())
        throw std::runtime_error("Selecione uma orientação.");
      it->name = hydro_name_.get_text();
      it->mode = hydro_mode_.get_active_id();
      it->protected_area = hydro_fixed_.get_active();
      it->closed = hydro_guide_closed_.get_active();
      it->seasonal = hydro_guide_seasonal_.get_active();
      it->level_m = hydro_level_.get_value();
      if (!editor_points_.empty())
        it->paths = {editor_points_};
      editor_points_.clear();
      auto options = frame_->hydro->options;
      options.version = 2;
      preview_hydrology(options, guides);
    } catch (const std::exception &e) {
      report(e);
    }
  });
  hydro_saved_.signal_changed().connect([this] {
    if (loading_ || !frame_ || !frame_->hydro)
      return;
    const auto id = hydro_saved_.get_active_id().raw();
    for (const auto &g : frame_->hydro->guides)
      if (g.uid == id) {
        hydro_name_.set_text(g.name);
        hydro_mode_.set_active_id(g.mode);
        hydro_fixed_.set_active(g.protected_area);
        hydro_level_.set_value(g.level_m);
        hydro_guide_closed_.set_active(g.closed);
        hydro_guide_seasonal_.set_active(g.seasonal);
      }
    advanced_actions();
  });
  hydro_adjust_cancel_.signal_clicked().connect([this] {
    hydro_patch_.reset();
    queue();
  });
  hydro_inspect_.signal_clicked().connect(
      [this] { inspect_hydrology(view_.camera.center); });
  hydro_adjust_.signal_clicked().connect(sigc::mem_fun(
      *this, &UnifiedCartographyWorkspace::preview_hydro_terrain));
  hydro_adjust_apply_.signal_clicked().connect([this] {
    try {
      if (!hydro_patch_ || !frame_)
        return;
      const auto patch = *hydro_patch_;
      terrain_revision_ = service_.cartography().apply_terrain(
          patch, frame_->source_planet->terrain_revision);
      terrain_undo_.push_back({patch});
      terrain_redo_.clear();
      hydro_patch_.reset();
      queue();
    } catch (const std::exception &e) {
      report(e);
    }
  });
  auto climate_changed = [this] {
    if (!loading_ && hydro_recipe_)
      cancel_hydrology();
  };
  for (auto *s : {&hydro_area_, &hydro_runoff_, &hydro_depth_,
                  &hydro_closed_rain_, &hydro_seasonality_})
    s->signal_value_changed().connect(climate_changed);
  hydro_closed_.signal_toggled().connect(climate_changed);
  // Ecological tools remain below their canonical layer, independently of water
  // controls.
  eco_editor_ = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 5);
  auto *editor =
      Gtk::make_managed<Gtk::Expander>("Editar áreas e categorias ecológicas");
  editor->set_child(*eco_editor_);
  eco_editor_section_ = editor;
  editor->set_expanded(false);
  ecology.prepend(*editor);
  eco_draw_.append("inspect", "Consultar ecorregião");
  eco_draw_.append("brush", "Pintar bioma");
  eco_draw_.append("polygon", "Desenhar área de bioma");
  eco_draw_.append("split", "Recortar ecorregião selecionada");
  eco_draw_.set_active_id("inspect");
  field(*eco_editor_, "Ação no mapa — ecologia", eco_draw_);
  field(*eco_editor_, "Bioma a aplicar", eco_paint_);
  spin(eco_brush_radius_, .2, 90, .5, 1, 2);
  field(*eco_editor_, "Raio do pincel ecológico (graus)", eco_brush_radius_);
  field(*eco_editor_, "Nome da nova área ecológica", eco_area_name_);
  eco_protect_.set_active(true);
  eco_editor_->append(eco_protect_);
  eco_editor_->append(eco_area_apply_);
  eco_editor_->append(eco_vector_apply_);
  eco_editor_->append(eco_points_clear_);
  eco_editor_->append(eco_undo_button_);
  eco_editor_->append(eco_redo_button_);
  label(editor_status_);
  eco_editor_->append(editor_status_);
  field(*eco_editor_, "Buscar ecorregião pelo nome", eco_search_);
  field(*eco_editor_, "Ecorregiões próximas ou encontradas", eco_regions_);
  field(*eco_editor_, "Unir à ecorregião", eco_merge_);
  eco_editor_->append(eco_merge_button_);
  eco_editor_->append(eco_lock_button_);
  eco_editor_->append(eco_unlock_button_);
  field(*eco_editor_, "Vínculo narrativo da ecorregião", eco_entity_);
  eco_editor_->append(eco_properties_);
  eco_editor_->append(eco_open_entity_);
  auto *category =
      Gtk::make_managed<Gtk::Expander>("Personalizar categorias e regras");
  auto *box = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 5);
  category->set_child(*box);
  eco_editor_->append(*category);
  field(*box, "Categoria a personalizar", eco_definition_);
  field(*box, "Nome da categoria de bioma", biome_name_);
  field(*box, "Cor da categoria (#RRGGBB)", biome_colour_);
  biome_colour_.set_text("#548c72");
  field(*box, "Descrição da categoria", biome_description_);
  box->append(biome_automatic_);
  spin(biome_min_t_, -150, 80, 1, 1, -150);
  spin(biome_max_t_, -150, 80, 1, 1, 80);
  spin(biome_min_rain_, 0, 12000, 100, 0, 0);
  spin(biome_max_rain_, 0, 12000, 100, 0, 12000);
  spin(biome_min_z_, 0, 30000, 100, 0, 0);
  spin(biome_max_z_, 0, 30000, 100, 0, 30000);
  spin(biome_priority_, 0, 100, 1, 0, 10);
  field(*box, "Temperatura mínima (°C)", biome_min_t_);
  field(*box, "Temperatura máxima (°C)", biome_max_t_);
  field(*box, "Chuva mínima (mm/ano)", biome_min_rain_);
  field(*box, "Chuva máxima (mm/ano)", biome_max_rain_);
  field(*box, "Altitude mínima (m)", biome_min_z_);
  field(*box, "Altitude máxima (m)", biome_max_z_);
  field(*box, "Prioridade da regra", biome_priority_);
  auto *visual =
      Gtk::make_managed<Gtk::Expander>("Aparência na vista de paisagem");
  auto *appearance = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 5);
  visual->set_child(*appearance);
  box->append(*visual);
  appearance->append(biome_visual_);
  biome_preset_.append("neutral", "Superfície neutra");
  biome_preset_.append("forest", "Floresta");
  biome_preset_.append("conifer", "Coníferas");
  biome_preset_.append("grass", "Campos");
  biome_preset_.append("wetland", "Áreas úmidas");
  biome_preset_.append("crystal", "Cristais — exemplo fictício");
  biome_preset_.set_active_id("forest");
  field(*appearance, "Predefinição visual", biome_preset_);
  for (const auto &[id, name] :
       std::array<std::pair<const char *, const char *>, 6>{
           {{"forest", "Copas arredondadas"},
            {"conifer", "Copas triangulares"},
            {"grass", "Traços de campo"},
            {"bare", "Superfície pontilhada"},
            {"wetland", "Ondulações"},
            {"crystal", "Formações angulares"}}})
    biome_formation_.append(id, name);
  biome_formation_.set_active_id("forest");
  field(*appearance, "Padrão cartográfico", biome_formation_);
  biome_ground_.set_text("#b9b68a");
  biome_vegetation_.set_text("#496e55");
  field(*appearance, "Cor da superfície (#RRGGBB)", biome_ground_);
  field(*appearance, "Cor da cobertura (#RRGGBB)", biome_vegetation_);
  spin(biome_density_, 0, 1, .05, 2, .65);
  spin(biome_scale_, 10, 1000, 10, 0, 120);
  spin(biome_variation_, 0, .4, .02, 2, .12);
  spin(biome_transition_, 0, .5, .02, 2, .18);
  field(*appearance, "Densidade visual", biome_density_);
  field(*appearance, "Espaçamento de referência no equador (km)", biome_scale_);
  field(*appearance, "Variação tonal", biome_variation_);
  field(*appearance, "Transição visual (fração da célula)", biome_transition_);
  biome_transition_.set_tooltip_text(
      "Transição de apresentação; não altera limites, regras ou células "
      "protegidas. Zero conserva bordas firmes.");
  auto *visual_note = Gtk::make_managed<Gtk::Label>(
      "Símbolos ilustrativos, estáveis no mundo e simplificados à distância. "
      "A cor de classificação continua independente. Aplicar versão salva "
      "também a aparência.");
  visual_note->set_wrap(true);
  appearance->append(*visual_note);
  biome_preset_.signal_changed().connect([this] {
    if (loading_)
      return;
    const auto id = biome_preset_.get_active_id();
    biome_visual_.set_active(true);
    biome_formation_.set_active_id(id == "neutral" ? "bare" : id);
    biome_density_.set_value(id == "neutral" ? 0 : .65);
    biome_ground_.set_text(id == "wetland"   ? "#94aba0"
                           : id == "crystal" ? "#d4d3d9"
                           : id == "grass"   ? "#c4c092"
                                             : "#b9b68a");
    biome_vegetation_.set_text(id == "crystal" ? "#7f82ac"
                               : id == "grass" ? "#8a9b64"
                                               : "#496e55");
  });
  box->append(biome_save_);
  eco_draw_.signal_changed().connect([this] {
    if (!loading_) {
      map_mode_ = "eco-" + eco_draw_.get_active_id().raw();
      if (suspended_tool_ != map_mode_)
        editor_points_.clear();
      suspended_tool_.clear();
      editor_status_.set_text("Pincel: clique para pintar. Polígono/recorte: "
                              "marque os vértices e aplique à prévia.");
      queue();
    }
  });
  eco_area_apply_.signal_clicked().connect(
      sigc::mem_fun(*this, &UnifiedCartographyWorkspace::apply_drawn_area));
  eco_vector_apply_.signal_clicked().connect([this] {
    try {
      if (!placement() || !frame_)
        throw std::runtime_error("Selecione uma região vetorial inserida.");
      const auto r = Repository(project_path_).region(placement()->region_id);
      if (r.geographic)
        throw std::runtime_error(
            "Escolha uma região vetorial local no mundo fictício.");
      std::vector<Point> local{
          {0, 0}, {r.width_m, 0}, {r.width_m, r.height_m}, {0, r.height_m}};
      if (selected_ && selected_->kind == Kind::Territory &&
          !selected_->paths.empty() && selected_->paths.front().size() >= 3)
        local = selected_->paths.front();
      std::vector<Point> polygon;
      for (auto p : local) {
        auto c = to_world(p, r, *placement(), frame_->world.radius_m);
        polygon.push_back({c.longitude, c.latitude});
      }
      const auto e = editable_ecology();
      ecology_edit_area(ecology_polygon(e, polygon),
                        std::stoi(eco_paint_.get_active_id()),
                        eco_area_name_.get_text(), eco_protect_.get_active());
    } catch (const std::exception &e) {
      report(e);
    }
  });
  eco_points_clear_.signal_clicked().connect([this] {
    editor_points_.clear();
    queue();
  });
  eco_undo_button_.signal_clicked().connect(
      [this] { ecology_edit_history(false); });
  eco_redo_button_.signal_clicked().connect(
      [this] { ecology_edit_history(true); });
  eco_search_.signal_changed().connect([this] {
    if (!loading_) {
      ecology_choices_key_.clear();
      refresh_ecoregion_choices();
    }
  });
  eco_regions_.signal_changed().connect([this] {
    if (!loading_ && !eco_regions_.get_active_id().empty())
      inspect_ecoregion(static_cast<std::uint32_t>(
          std::stoul(eco_regions_.get_active_id().raw())));
  });
  eco_merge_button_.signal_clicked().connect([this] {
    try {
      auto e = editable_ecology();
      merge_ecoregions(e, eco_merge_.get_active_id().raw(),
                       selected_ecoregion_uid());
      preview_ecology_edit(std::move(e));
    } catch (const std::exception &e) {
      report(e);
    }
  });
  eco_lock_button_.signal_clicked().connect([this] {
    try {
      auto e = editable_ecology();
      protect_ecoregion(e, selected_ecoregion_uid(), true);
      preview_ecology_edit(std::move(e));
    } catch (const std::exception &e) {
      report(e);
    }
  });
  eco_unlock_button_.signal_clicked().connect([this] {
    try {
      auto e = editable_ecology();
      protect_ecoregion(e, selected_ecoregion_uid(), false);
      preview_ecology_edit(std::move(e));
    } catch (const std::exception &e) {
      report(e);
    }
  });
  eco_properties_.signal_clicked().connect([this] {
    try {
      auto e = editable_ecology();
      auto uid = selected_ecoregion_uid();
      auto it = std::find_if(e.regions.begin(), e.regions.end(),
                             [&](const auto &r) { return r.uid == uid; });
      if (it == e.regions.end())
        throw std::runtime_error("Selecione uma ecorregião.");
      it->name = ecology_name_.get_text();
      it->note = ecology_note_.get_text();
      it->entity_id = eco_entity_.get_active_id();
      preview_ecology_edit(std::move(e));
    } catch (const std::exception &e) {
      report(e);
    }
  });
  eco_open_entity_.signal_clicked().connect([this] {
    try {
      if (frame_ && frame_->ecology && ecology_selected_ &&
          ecology_selected_ <= frame_->ecology->regions.size()) {
        const auto &id =
            frame_->ecology->regions[ecology_selected_ - 1].entity_id;
        if (!id.empty())
          open_entity_(id);
      }
    } catch (const std::exception &e) {
      report(e);
    }
  });
  biome_save_.signal_clicked().connect([this] {
    try {
      auto e = editable_ecology();
      BiomeDefinition d;
      d.id = eco_definition_.get_active_id().empty()
                 ? 0
                 : std::stoi(eco_definition_.get_active_id());
      if (!d.id) {
        d.id = 15;
        while (d.id <= 63 &&
               std::any_of(e.definitions.begin(), e.definitions.end(),
                           [&](const auto &v) { return v.id == d.id; }))
          ++d.id;
      }
      d.name = biome_name_.get_text();
      d.description = biome_description_.get_text();
      std::string colour = biome_colour_.get_text();
      if (colour.starts_with('#'))
        colour.erase(0, 1);
      if (colour.size() != 6 ||
          colour.find_first_not_of("0123456789abcdefABCDEF") !=
              std::string::npos)
        throw std::runtime_error(
            "Informe uma cor com seis dígitos hexadecimais.");
      d.colour = static_cast<std::uint32_t>(std::stoul(colour, nullptr, 16));
      d.automatic = biome_automatic_.get_active();
      d.min_temperature = biome_min_t_.get_value();
      d.max_temperature = biome_max_t_.get_value();
      d.min_rain = biome_min_rain_.get_value();
      d.max_rain = biome_max_rain_.get_value();
      d.min_elevation = biome_min_z_.get_value();
      d.max_elevation = biome_max_z_.get_value();
      d.priority = biome_priority_.get_value_as_int();
      auto visual_colour = [](const Glib::ustring &value) {
        auto hex = value.raw();
        if (hex.starts_with('#'))
          hex.erase(0, 1);
        if (hex.size() != 6 ||
            hex.find_first_not_of("0123456789abcdefABCDEF") !=
                std::string::npos)
          throw std::runtime_error(
              "Informe cores visuais com seis dígitos hexadecimais.");
        return static_cast<std::uint32_t>(std::stoul(hex, nullptr, 16));
      };
      d.appearance.enabled = biome_visual_.get_active();
      d.appearance.formation = biome_formation_.get_active_id();
      d.appearance.ground = visual_colour(biome_ground_.get_text());
      d.appearance.vegetation = visual_colour(biome_vegetation_.get_text());
      d.appearance.density = biome_density_.get_value();
      d.appearance.scale_km = biome_scale_.get_value();
      d.appearance.variation = biome_variation_.get_value();
      d.appearance.transition = biome_transition_.get_value();
      define_biome(d);
    } catch (const std::exception &e) {
      report(e);
    }
  });
  eco_definition_.signal_changed().connect([this] {
    if (loading_ || eco_definition_.get_active_id().empty() || !frame_ ||
        !frame_->ecology)
      return;
    const int id = std::stoi(eco_definition_.get_active_id());
    const auto &e = *frame_->ecology;
    BiomeDefinition selected;
    selected.id = id;
    selected.name = id ? biome_name(e, id) : "Novo bioma";
    selected.colour = id ? biome_colour(e, id) : 0x548c72;
    for (const auto &d : e.definitions)
      if (d.id == id)
        selected = d;
    auto format_colour = [](std::uint32_t value) {
      std::ostringstream out;
      out << '#' << std::hex << std::setw(6) << std::setfill('0') << value;
      return out.str();
    };
    biome_name_.set_text(selected.name);
    biome_colour_.set_text(format_colour(selected.colour));
    biome_description_.set_text(selected.description);
    biome_automatic_.set_active(selected.automatic);
    biome_min_t_.set_value(selected.min_temperature);
    biome_max_t_.set_value(selected.max_temperature);
    biome_min_rain_.set_value(selected.min_rain);
    biome_max_rain_.set_value(selected.max_rain);
    biome_min_z_.set_value(selected.min_elevation);
    biome_max_z_.set_value(selected.max_elevation);
    biome_priority_.set_value(selected.priority);
    const auto a = id ? biome_appearance(e, id) : BiomeAppearance{};
    biome_visual_.set_active(selected.appearance.enabled);
    biome_formation_.set_active_id(a.formation);
    biome_ground_.set_text(format_colour(a.ground));
    biome_vegetation_.set_text(format_colour(a.vegetation));
    biome_density_.set_value(a.density);
    biome_scale_.set_value(a.scale_km);
    biome_variation_.set_value(a.variation);
    biome_transition_.set_value(a.transition);
  });
  for (auto *combo :
       {&hydro_draw_, &hydro_mode_, &hydro_saved_, &hydro_versions_, &eco_draw_,
        &eco_paint_, &eco_regions_, &eco_merge_, &eco_definition_, &eco_entity_,
        &ecology_filter_})
    for (auto *cell : combo->get_cells())
      if (auto *text = dynamic_cast<Gtk::CellRendererText *>(cell)) {
        text->property_ellipsize() = Pango::EllipsizeMode::MIDDLE;
        text->property_max_width_chars() = 30;
      }
}
void UnifiedCartographyWorkspace::preview_hydrology(
    HydroOptions options, const std::vector<HydroGuide> &guides) {
  try {
    if (!frame_ || !frame_->source_planet || frame_->world.earth ||
        real_active_ || generation_ || brush_ || ecology_recipe_ || insertion_)
      throw std::runtime_error("Finalize a outra prévia e escolha um mundo "
                               "fictício antes de gerar água.");
    validate(options);
    if (!before_hydro_)
      before_hydro_ = view_;
    hydro_recipe_ = options;
    hydro_guides_ = guides;
    view_.mask |= 1U << static_cast<unsigned>(Layer::Water);
    open_layer(MapTheme::Hydro);
    queue();
  } catch (const std::exception &e) {
    report(e);
  }
}
void UnifiedCartographyWorkspace::accept_hydrology() {
  try {
    if (busy_ || !frame_ || !frame_->hydro_preview || !frame_->hydro ||
        !frame_->error.empty())
      throw std::runtime_error("Aguarde a prévia hidrográfica atual.");
    HydroRepository(project_path_)
        .accept(world_id_, *frame_->hydro, frame_->epoch,
                frame_->hydro_binding_revision);
    hydro_recipe_.reset();
    before_hydro_.reset();
    hydro_guides_.clear();
    persist_view();
    queue();
  } catch (const std::exception &e) {
    report(e);
  }
}
void UnifiedCartographyWorkspace::cancel_hydrology() {
  if (before_hydro_)
    view_ = *before_hydro_;
  hydro_recipe_.reset();
  before_hydro_.reset();
  hydro_guides_.clear();
  editor_points_.clear();
  queue();
}
Ecology UnifiedCartographyWorkspace::editable_ecology() const {
  if (!frame_ || frame_->world.earth || frame_->ecology_stale ||
      hydro_recipe_ || generation_ || brush_)
    throw std::runtime_error("Atualize a camada ecológica e finalize as outras "
                             "prévias antes de editar.");
  auto data = ecology_edit_ ? ecology_edit_ : frame_->ecology;
  if (!data || data->cells.empty())
    data = EcologyRepository(project_path_).active(world_id_).layer;
  if (!data)
    throw std::runtime_error("Gere e aplique os biomas antes de editar áreas.");
  auto e = *data;
  normalize_ecoregions(e);
  return e;
}
std::string UnifiedCartographyWorkspace::selected_ecoregion_uid() const {
  if (!frame_ || !frame_->ecology || !ecology_selected_ ||
      ecology_selected_ > frame_->ecology->regions.size())
    throw std::runtime_error("Selecione uma ecorregião.");
  return frame_->ecology->regions[ecology_selected_ - 1].uid;
}
void UnifiedCartographyWorkspace::preview_ecology_edit(Ecology e) {
  try {
    validate(e);
    if (!frame_ || !frame_->source_planet ||
        e.planet_id != frame_->source_planet->id ||
        e.terrain_revision != frame_->source_planet->terrain_revision)
      throw std::runtime_error("A edição ecológica pertence a outro terreno.");
    if (!before_ecology_)
      before_ecology_ = view_;
    auto prior = ecology_edit_ ? ecology_edit_ : frame_->ecology;
    if (prior) {
      ecology_undo_.push_back(prior);
      if (ecology_undo_.size() > 4)
        ecology_undo_.erase(ecology_undo_.begin());
    }
    ecology_redo_.clear();
    ecology_recipe_ = e.options;
    ecology_basis_.reset();
    ecology_edit_ = std::make_shared<Ecology>(std::move(e));
    view_.biomes = true;
    view_.mask |= 1;
    open_layer(MapTheme::Biomes);
    if (eco_editor_section_)
      eco_editor_section_->set_expanded(true);
    queue();
  } catch (const std::exception &err) {
    report(err);
  }
}
void UnifiedCartographyWorkspace::ecology_edit_area(
    const std::vector<std::uint8_t> &mask, int biome, const std::string &name,
    bool protect) {
  try {
    auto e = editable_ecology();
    std::string uid;
    if (ecology_selected_ && frame_ && frame_->ecology &&
        ecology_selected_ <= frame_->ecology->regions.size() &&
        frame_->ecology->regions[ecology_selected_ - 1].biome == biome)
      uid = selected_ecoregion_uid();
    paint_ecology(e, mask, biome, name, protect, uid);
    preview_ecology_edit(std::move(e));
  } catch (const std::exception &err) {
    report(err);
  }
}
void UnifiedCartographyWorkspace::define_biome(BiomeDefinition d) {
  try {
    validate(d);
    auto e = editable_ecology();
    auto it = std::find_if(e.definitions.begin(), e.definitions.end(),
                           [&](const auto &v) { return v.id == d.id; });
    if (it == e.definitions.end())
      e.definitions.push_back(std::move(d));
    else
      *it = std::move(d);
    preview_ecology_edit(std::move(e));
  } catch (const std::exception &err) {
    report(err);
  }
}
void UnifiedCartographyWorkspace::ecology_edit_history(bool redo) {
  auto &from = redo ? ecology_redo_ : ecology_undo_;
  auto &to = redo ? ecology_undo_ : ecology_redo_;
  if (from.empty() || busy_)
    return;
  if (ecology_edit_)
    to.push_back(ecology_edit_);
  ecology_edit_ = from.back();
  from.pop_back();
  ecology_recipe_ = ecology_edit_->options;
  queue();
}
bool UnifiedCartographyWorkspace::edit_map_point(Coordinate c) {
  if (map_mode_.starts_with("hydro-") || map_mode_ == "eco-polygon" ||
      map_mode_ == "eco-split") {
    editor_points_.push_back({c.longitude, c.latitude});
    editor_status_.set_text(
        std::to_string(editor_points_.size()) +
        " pontos marcados. Aplique o desenho à prévia para revisar.");
    queue();
    return true;
  }
  if (map_mode_ == "eco-brush") {
    try {
      const auto e = editable_ecology();
      ecology_edit_area(ecology_circle(e, c, eco_brush_radius_.get_value()),
                        std::stoi(eco_paint_.get_active_id()),
                        eco_area_name_.get_text(), eco_protect_.get_active());
    } catch (const std::exception &e) {
      report(e);
    }
    return true;
  }
  return false;
}
void UnifiedCartographyWorkspace::apply_drawn_area() {
  try {
    auto e = editable_ecology();
    const auto mask = ecology_polygon(e, editor_points_);
    if (map_mode_ == "eco-split")
      split_ecoregion(e, selected_ecoregion_uid(), mask,
                      eco_area_name_.get_text());
    else
      paint_ecology(e, mask, std::stoi(eco_paint_.get_active_id()),
                    eco_area_name_.get_text(), eco_protect_.get_active());
    editor_points_.clear();
    preview_ecology_edit(std::move(e));
  } catch (const std::exception &e) {
    report(e);
  }
}
void UnifiedCartographyWorkspace::add_drawn_water() {
  try {
    const auto mode = hydro_draw_.get_active_id().raw();
    if (mode != "river" && mode != "lake" && mode != "hole")
      throw std::runtime_error("Escolha uma ferramenta de desenho da água.");
    if (editor_points_.size() <
        static_cast<std::size_t>(mode == "river" ? 2 : 3))
      throw std::runtime_error(
          "Marque pelo menos dois pontos para um rio ou três para um lago.");
    auto guides = hydro_recipe_
                      ? hydro_guides_
                      : (frame_ && frame_->hydro ? frame_->hydro->guides
                                                 : std::vector<HydroGuide>{});
    auto options =
        frame_ && frame_->hydro ? frame_->hydro->options : HydroOptions{};
    options.version = 2;
    if (mode == "hole") {
      const auto id = hydro_saved_.get_active_id().raw();
      auto it = std::find_if(guides.begin(), guides.end(), [&](const auto &g) {
        return g.uid == id && g.lake;
      });
      if (it == guides.end() || !frame_ || !frame_->hydro)
        throw std::runtime_error(
            "Selecione o lago autoral antes de recortar a ilha.");
      Ecology shape;
      shape.width = frame_->hydro->width;
      shape.height = frame_->hydro->height;
      std::vector<std::uint8_t> wet(static_cast<std::size_t>(shape.width) *
                                    shape.height);
      for (const auto &ring : it->paths) {
        const auto part = ecology_polygon(shape, ring);
        for (std::size_t i = 0; i < wet.size(); ++i)
          wet[i] = static_cast<std::uint8_t>(wet[i] != part[i]);
      }
      const auto cut = ecology_polygon(shape, editor_points_);
      bool covered = false;
      for (std::size_t i = 0; i < cut.size(); ++i)
        if (cut[i]) {
          if (!wet[i])
            throw std::runtime_error(
                "A ilha deve ficar dentro do lago, sem sobrepor outra ilha.");
          covered = true;
        }
      if (!covered)
        throw std::runtime_error(
            "A ilha não atinge uma célula da grade atual; amplie o recorte.");
      it->paths.push_back(editor_points_);
      editor_points_.clear();
      preview_hydrology(options, guides);
      return;
    }
    HydroGuide g;
    g.uid = project::new_uuid();
    g.name = hydro_name_.get_text();
    g.paths = {editor_points_};
    g.lake = hydro_draw_.get_active_id() == "lake";
    g.protected_area = hydro_fixed_.get_active();
    g.closed = hydro_guide_closed_.get_active();
    g.seasonal = hydro_guide_seasonal_.get_active();
    g.level_m = hydro_level_.get_value();
    g.mode = hydro_mode_.get_active_id();
    guides.push_back(g);
    editor_points_.clear();
    preview_hydrology(options, guides);
  } catch (const std::exception &e) {
    report(e);
  }
}
void UnifiedCartographyWorkspace::inspect_hydrology(Coordinate c) {
  if (!frame_ || !frame_->hydro || frame_->hydro_stale ||
      frame_->hydro->cells.empty())
    return;
  const auto &h = *frame_->hydro;
  const auto &cell = h.cells[hydro_index(h, c)];
  hydro_selection_.set_text(
      "Área contribuinte: " + number(cell.area_km2) +
      " km² · escoamento médio estimado: " + number(cell.flow_m3s) +
      " m³/s · cenário seco: " +
      number(cell.flow_m3s * (1 - .9 * h.options.seasonality)) +
      " m³/s · ordem " + std::to_string(cell.order) + " · bacia " +
      std::to_string(cell.basin) +
      (cell.lake ? " · lago " + std::to_string(cell.lake) : "") +
      ". Estimativa para autoria na grade global.");
  double basin_area = 0;
  for (const auto &item : h.cells)
    if (item.basin == cell.basin)
      basin_area = std::max(basin_area, static_cast<double>(item.area_km2));
  std::string extra = "\nBacia: área contribuinte máxima modelada " +
                      number(basin_area, 0) + " km².";
  if (cell.lake && cell.lake <= h.lakes.size()) {
    const auto &lake = h.lakes[cell.lake - 1];
    extra += "\nLago: " + number(lake.area_km2, 1) + " km² · cota modelada " +
             number(lake.level_m, 0) + " m · " +
             (lake.closed ? "sem saída superficial modelada"
                          : "rede com saída superficial modelada") +
             ".";
  }
  hydro_selection_.set_text(hydro_selection_.get_text() + extra);
  open_layer(MapTheme::Hydro);
}
void UnifiedCartographyWorkspace::preview_hydro_terrain() {
  try {
    if (!frame_ || !frame_->hydro || frame_->hydro_stale || hydro_recipe_)
      throw std::runtime_error(
          "Aplique a hidrografia antes de ajustar o terreno.");
    auto h = *frame_->hydro;
    const auto chosen = hydro_saved_.get_active_id().raw();
    if (!chosen.empty())
      std::erase_if(h.guides, [&](const auto &g) { return g.uid != chosen; });
    hydro_patch_ =
        hydro_terrain_patch(load_terrain(project_path_, h.planet_id), h);
    hydro_selection_.set_text(
        "Prévia de ajuste: " + std::to_string(hydro_patch_->changed_samples) +
        " amostras; a aplicação altera o terreno e desatualiza as camadas "
        "derivadas. As proteções de terreno são respeitadas.");
    queue();
  } catch (const std::exception &e) {
    report(e);
  }
}
void UnifiedCartographyWorkspace::clear_advanced_previews() {
  hydro_recipe_.reset();
  before_hydro_.reset();
  hydro_guides_.clear();
  ecology_edit_.reset();
  ecology_basis_.reset();
  ecology_undo_.clear();
  ecology_redo_.clear();
  editor_points_.clear();
  hydro_patch_.reset();
  map_mode_ = "inspect";
  suspended_tool_.clear();
  eco_drag_origin_.reset();
  const bool guard = loading_;
  loading_ = true;
  eco_draw_.set_active_id("inspect");
  hydro_draw_.set_active_id("inspect");
  loading_ = guard;
  hydro_controls_world_.clear();
  ecology_selected_uid_.clear();
  ecology_controls_cache_.reset();
}
void UnifiedCartographyWorkspace::refresh_advanced_layers() {
  if (!frame_)
    return;
  if (frame_->ecology && !ecology_selected_uid_.empty()) {
    auto it = std::find_if(
        frame_->ecology->regions.begin(), frame_->ecology->regions.end(),
        [&](const auto &r) { return r.uid == ecology_selected_uid_; });
    ecology_selected_ = it == frame_->ecology->regions.end() ? 0 : it->id;
    if (!ecology_selected_)
      ecology_selected_uid_.clear();
  }
  const bool guard = loading_;
  loading_ = true;
  hydro_basins_.set_active(view_.hydro_basins);
  hydro_dry_.set_active(view_.dry_season);
  if (hydro_controls_world_ != world_id_) {
    hydro_controls_world_ = world_id_;
    hydro_guides_.clear();
    if (frame_->hydro) {
      const auto &o = frame_->hydro->options;
      hydro_area_.set_value(o.stream_area_km2);
      hydro_runoff_.set_value(o.runoff);
      hydro_depth_.set_value(o.lake_depth_m);
      hydro_closed_rain_.set_value(o.closed_rain_mm);
      hydro_seasonality_.set_value(o.seasonality);
      hydro_closed_.set_active(o.closed_basins);
    }
  }
  if (frame_->hydro) {
    const auto &h = *frame_->hydro;
    std::string summary =
        (frame_->hydro_preview ? "Prévia sem gravar"
                               : "Versão " + std::to_string(h.ordinal)) +
        std::string(frame_->hydro_stale
                        ? " · terreno alterado; regenere para exibir"
                        : "") +
        "\n" + std::to_string(h.reaches.size()) + " trechos · " +
        std::to_string(h.lakes.size()) +
        " lagos. Clima de referência compartilhado com os biomas; escoamento e "
        "sazonalidade são aproximações.";
    for (std::size_t i = 0; i < std::min<std::size_t>(h.conflicts.size(), 6);
         ++i)
      summary += "\n• " + h.conflicts[i];
    hydro_summary_.set_text(summary);
  } else
    hydro_summary_.set_text(
        "Sem hidrografia gerada. Escolha os parâmetros e gere uma prévia; rios "
        "vetoriais existentes permanecem na composição.");
  const auto selected = hydro_saved_.get_active_id().raw();
  hydro_saved_.remove_all();
  if (frame_->hydro)
    for (const auto &g : frame_->hydro->guides)
      hydro_saved_.append(g.uid, g.name);
  hydro_saved_.set_active_id(selected);
  auto prior = hydro_versions_.get_active_id().raw();
  hydro_versions_.remove_all();
  if (!project_path_.empty() && !world_id_.empty()) {
    for (const auto &v : HydroRepository(project_path_).versions(world_id_))
      hydro_versions_.append(v.id, "Versão " + std::to_string(v.ordinal) +
                                       " · " + v.created_at);
    if (!prior.empty())
      hydro_versions_.set_active_id(prior);
    if (hydro_versions_.get_active_id().empty() && frame_->hydro)
      hydro_versions_.set_active_id(frame_->hydro->version_id);
  }
  if (frame_->ecology && ecology_controls_cache_.lock() != frame_->ecology) {
    ecology_controls_cache_ = frame_->ecology;
    const auto &e = *frame_->ecology;
    const auto paint = eco_paint_.get_active_id().raw(),
               filter = ecology_filter_.get_active_id().raw(),
               definition = eco_definition_.get_active_id().raw(),
               merge = eco_merge_.get_active_id().raw();
    eco_paint_.remove_all();
    ecology_filter_.remove_all();
    ecology_filter_.append("0", "Todos os biomas gerados");
    eco_definition_.remove_all();
    eco_definition_.append("0", "Criar categoria própria");
    for (int id = 1; id <= 63; ++id) {
      bool exists =
          id <= 14 || std::any_of(e.definitions.begin(), e.definitions.end(),
                                  [&](const auto &d) { return d.id == id; });
      if (!exists)
        continue;
      const auto key = std::to_string(id), name = biome_name(e, id);
      eco_paint_.append(key, name);
      ecology_filter_.append(key, name);
      eco_definition_.append(key, name);
    }
    eco_paint_.set_active_id(paint.empty() ? "1" : paint);
    ecology_filter_.set_active_id(filter.empty() ? "0" : filter);
    eco_definition_.set_active_id(definition.empty() ? "0" : definition);
    (void)merge;
    ecology_choices_key_.clear();
    eco_entity_.remove_all();
    eco_entity_.append("", "Sem vínculo narrativo");
    persistence::SqliteDatabase db(
        persistence::ProjectDatabaseRepository::database_path(project_path_));
    auto q = db.prepare("SELECT id,name FROM entities WHERE project_id=? ORDER "
                        "BY name LIMIT 1000");
    q.bind(1, project_id_);
    while (q.step())
      eco_entity_.append(q.column_text(0), q.column_text(1));
    if (ecology_selected_ && ecology_selected_ <= e.regions.size())
      eco_entity_.set_active_id(e.regions[ecology_selected_ - 1].entity_id);
    else
      eco_entity_.set_active_id("");
  }
  loading_ = guard;
  refresh_ecoregion_choices();
  advanced_actions();
}
void UnifiedCartographyWorkspace::refresh_ecoregion_choices() {
  if (!frame_ || !frame_->ecology)
    return;
  const auto &e = *frame_->ecology;
  const double bin = std::max(.1, 20. / frame_->camera.zoom);
  const auto search = Glib::ustring(eco_search_.get_text()).casefold().raw();
  const auto key =
      e.version_id + std::to_string(e.metadata_revision) + ":" +
      std::to_string(std::llround(frame_->camera.center.longitude / bin)) +
      ":" + std::to_string(std::llround(frame_->camera.center.latitude / bin)) +
      ":" + std::to_string(std::llround(std::log2(frame_->camera.zoom) * 4)) +
      ":" + ecology_selected_uid_ + ":" + search;
  if (key == ecology_choices_key_)
    return;
  ecology_choices_key_ = key;
  const bool guard = loading_;
  loading_ = true;
  std::vector<double> distance(e.regions.size() + 1, 1e20);
  std::set<std::uint32_t> adjoining;
  const double weight = std::max(
      .1, std::cos(frame_->camera.center.latitude * std::numbers::pi / 180));
  std::vector<double> x_distance(static_cast<std::size_t>(e.width));
  for (int x = 0; x < e.width; ++x)
    x_distance[static_cast<std::size_t>(x)] =
        std::abs(project::geo::normalize_longitude(
            -180 + (x + .5) * 360 / e.width -
            frame_->camera.center.longitude)) *
        weight;
  for (std::size_t i = 0; i < e.cells.size(); ++i) {
    const auto &c = e.cells[i];
    if (!c.region)
      continue;
    const int y = static_cast<int>(i / static_cast<std::size_t>(e.width)),
              x = static_cast<int>(i % static_cast<std::size_t>(e.width));
    const double d = std::abs(90 - (y + .5) * 180 / e.height -
                              frame_->camera.center.latitude) +
                     x_distance[static_cast<std::size_t>(x)];
    distance[c.region] = std::min(distance[c.region], d);
    if (c.region == ecology_selected_)
      for (int j : std::array<int, 4>{
               y * e.width + (x + e.width - 1) % e.width,
               y * e.width + (x + 1) % e.width,
               y ? static_cast<int>(i) - e.width : -1,
               y + 1 < e.height ? static_cast<int>(i) + e.width : -1})
        if (j >= 0) {
          const auto &n = e.cells[static_cast<std::size_t>(j)];
          if (n.region && n.region != c.region && n.biome == c.biome)
            adjoining.insert(n.region);
        }
  }
  std::vector<std::pair<double, std::uint32_t>> choices;
  for (const auto &r : e.regions)
    if (r.id == ecology_selected_ || search.empty() ||
        Glib::ustring(r.name).casefold().raw().find(search) !=
            std::string::npos)
      choices.emplace_back(r.id == ecology_selected_ ? -1. : distance[r.id],
                           r.id);
  std::sort(choices.begin(), choices.end());
  const auto count = choices.size();
  if (choices.size() > 128)
    choices.resize(128);
  eco_regions_.remove_all();
  for (auto [d, id] : choices) {
    (void)d;
    eco_regions_.append(std::to_string(id), e.regions[id - 1].name);
  }
  if (ecology_selected_)
    eco_regions_.set_active_id(std::to_string(ecology_selected_));
  const auto merge = eco_merge_.get_active_id().raw();
  eco_merge_.remove_all();
  for (auto id : adjoining)
    eco_merge_.append(e.regions[id - 1].uid, e.regions[id - 1].name);
  eco_merge_.set_active_id(merge);
  eco_regions_.set_tooltip_text(std::to_string(choices.size()) + " de " +
                                std::to_string(count) +
                                " resultados; aproxime a câmera, pesquise pelo "
                                "nome ou selecione a área no mapa.");
  loading_ = guard;
}
void UnifiedCartographyWorkspace::advanced_actions() {
  const bool ready = !real_active_ && !busy_ && frame_ &&
                     frame_->source_planet && !frame_->world.earth &&
                     !generation_ && !brush_ && !insertion_;
  if (hydro_controls_)
    hydro_controls_->set_visible(!real_active_);
  if (eco_editor_)
    eco_editor_->set_sensitive(ready && !hydro_recipe_);
  hydro_preview_.set_sensitive(ready && !ecology_recipe_ && !hydro_patch_);
  hydro_apply_.set_visible(hydro_recipe_.has_value());
  hydro_cancel_.set_visible(hydro_recipe_.has_value());
  hydro_apply_.set_sensitive(ready && frame_->hydro_preview);
  hydro_add_.set_sensitive(ready && !ecology_recipe_);
  hydro_import_.set_sensitive(ready && !ecology_recipe_ && placement());
  hydro_update_.set_sensitive(ready && !ecology_recipe_ &&
                              !hydro_saved_.get_active_id().empty());
  eco_vector_apply_.set_sensitive(ready && !hydro_recipe_ && placement());
  hydro_remove_.set_sensitive(ready && !ecology_recipe_ &&
                              !hydro_saved_.get_active_id().empty());
  hydro_restore_.set_sensitive(ready && !hydro_recipe_ && !ecology_recipe_ &&
                               !hydro_versions_.get_active_id().empty());
  hydro_adjust_.set_sensitive(ready && !hydro_recipe_ && !ecology_recipe_ &&
                              frame_->hydro && !frame_->hydro_stale);
  hydro_adjust_apply_.set_sensitive(ready && hydro_patch_.has_value());
  hydro_adjust_cancel_.set_visible(hydro_patch_.has_value());
  eco_undo_button_.set_sensitive(ready && !ecology_undo_.empty());
  eco_redo_button_.set_sensitive(ready && !ecology_redo_.empty());
  eco_area_apply_.set_sensitive(ready && editor_points_.size() >= 3);
}
} // namespace inde::ui

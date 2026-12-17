#include "regional_workspace.hpp"
#include "inde/ui/accessibility.hpp"
#include "inde/ui/author_diagnostics.hpp"
#include "inde/ui/overlay_dialog.hpp"
#include "inde/ui/ui_preferences.hpp"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

namespace inde::ui {
namespace {
using namespace regional;
std::string number(double value, int digits = 2) {
  std::ostringstream s;
  s.imbue(std::locale::classic());
  s << std::fixed << std::setprecision(digits) << value;
  return s.str();
}
void label(Gtk::Label &l) {
  l.set_wrap(true);
  l.set_xalign(0);
  l.set_max_width_chars(38);
}
double segment(XY p, XY a, XY b) {
  const double dx = b.x - a.x, dy = b.y - a.y, den = dx * dx + dy * dy;
  const double t =
      den ? std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / den, 0., 1.) : 0;
  return std::hypot(p.x - a.x - t * dx, p.y - a.y - t * dy);
}
} // namespace
RegionalCartographyWorkspace::RegionalCartographyWorkspace(
    application::ProjectService &service,
    std::function<void(const std::string &)> open_entity)
    : Gtk::Box(Gtk::Orientation::VERTICAL, 8), service_(service),
      open_entity_(std::move(open_entity)) {
  set_hexpand(true);
  set_vexpand(true);
  maps_combo_.set_hexpand(true);
  themes_.append("physical", "Físico");
  themes_.append("political", "Político");
  themes_.append("hydro", "Hidrografia");
  themes_.set_active_id("physical");
  formats_.append("svg", "SVG");
  formats_.append("png", "PNG");
  formats_.append("pdf", "PDF");
  formats_.set_active_id("svg");
  for (auto *w :
       std::vector<Gtk::Widget *>{&maps_combo_, &themes_, &minus_, &plus_,
                                  &fit_, &measure_mode_, &formats_, &export_})
    toolbar_.append(*w);
  append(toolbar_);
  frame_.set_xalign(0);
  frame_.add_css_class("dim-label");
  frame_.set_wrap(true);
  append(frame_);
  canvas_.set_hexpand(true);
  canvas_.set_vexpand(true);
  canvas_.set_focusable(true);
  canvas_.set_size_request(340, 300);
  set_accessible_label(canvas_, "Mapa regional vetorial");
  set_accessible_description(
      canvas_, "Arraste para explorar; mais e menos aproximam. Selecione um "
               "elemento na lista. Em Editar traçado, arraste seus vértices. "
               "Coordenadas e comandos equivalentes estão no painel.");
  set_accessible_label(maps_combo_, "Região cartográfica");
  set_accessible_label(themes_, "Leitura cartográfica");
  set_accessible_label(formats_, "Formato da exportação");
  set_accessible_label(elements_, "Elemento da região");
  set_accessible_label(parts_, "Parte do traçado");
  set_accessible_label(vertices_, "Vértice do traçado");
  set_accessible_label(minus_, "Afastar mapa regional");
  set_accessible_label(plus_, "Aproximar mapa regional");
  split_.set_start_child(canvas_);
  scroll_.set_child(inspector_);
  scroll_.set_policy(Gtk::PolicyType::NEVER, Gtk::PolicyType::AUTOMATIC);
  scroll_.set_size_request(285, -1);
  split_.set_end_child(scroll_);
  split_.set_resize_start_child(true);
  split_.set_resize_end_child(false);
  split_.set_shrink_end_child(false);
  split_.set_position(850);
  split_.set_vexpand(true);
  append(split_);
  inspector_.set_margin(12);
  auto *heading = Gtk::make_managed<Gtk::Label>("Elementos da região");
  label(*heading);
  heading->add_css_class("title-3");
  inspector_.append(*heading);
  auto *history_row =
      Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
  undo_button_.set_hexpand(true);
  redo_button_.set_hexpand(true);
  history_row->append(undo_button_);
  history_row->append(redo_button_);
  for (auto *w : std::vector<Gtk::Widget *>{
           &elements_, &details_, &open_, &editing_, &parts_, &vertices_,
           &position_, &coordinates_, &insert_, &remove_, history_row,
           &measure_vertex_, &legend_})
    inspector_.append(*w);
  for (auto *l : {&details_, &position_, &legend_, &message_, &empty_})
    label(*l);
  details_.set_selectable(true);
  position_.set_selectable(true);
  legend_.set_margin_top(12);
  legend_.add_css_class("dim-label");
  message_.set_margin(6);
  message_.set_max_width_chars(120);
  append(message_);
  maps_combo_.signal_changed().connect([this] {
    if (!loading_)
      select_map();
  });
  themes_.signal_changed().connect([this] {
    legend_.set_text(legend_text(theme()));
    canvas_.queue_draw();
    if (!loading_)
      remember();
  });
  elements_.signal_changed().connect([this] {
    if (!loading_)
      select_feature(elements_.get_active_id().raw());
  });
  parts_.signal_changed().connect([this] {
    if (!loading_) {
      part_index_ =
          static_cast<std::size_t>(std::max(0, parts_.get_active_row_number()));
      vertex_index_ = 0;
      refresh_vertices();
    }
  });
  vertices_.signal_changed().connect([this] {
    if (!loading_) {
      vertex_index_ = static_cast<std::size_t>(
          std::max(0, vertices_.get_active_row_number()));
      refresh_inspector();
      canvas_.queue_draw();
    }
  });
  editing_.signal_toggled().connect([this] {
    update_actions();
    canvas_.queue_draw();
  });
  plus_.signal_clicked().connect([this] { zoom(1.4); });
  minus_.signal_clicked().connect([this] { zoom(1 / 1.4); });
  fit_.signal_clicked().connect([this] {
    if (map_) {
      camera_ = {static_cast<double>(map_->width_m) / 2,
                 static_cast<double>(map_->height_m) / 2, 1};
      canvas_.queue_draw();
      remember();
    }
  });
  measure_mode_.signal_toggled().connect([this] {
    measure_start_.reset();
    measure_end_.reset();
    message_.set_text(
        measure_mode_.get_active()
            ? "Escolha dois pontos ou use o vértice selecionado no painel. A "
              "medida é local, não duração de viagem."
            : "");
    canvas_.queue_draw();
  });
  measure_vertex_.signal_clicked().connect([this] {
    if (auto *f = selected())
      measure(f->paths.at(part_index_).at(vertex_index_));
  });
  coordinates_.signal_clicked().connect(
      sigc::mem_fun(*this, &RegionalCartographyWorkspace::coordinates));
  insert_.signal_clicked().connect(
      sigc::mem_fun(*this, &RegionalCartographyWorkspace::insert_vertex));
  remove_.signal_clicked().connect(
      sigc::mem_fun(*this, &RegionalCartographyWorkspace::remove_vertex));
  undo_button_.signal_clicked().connect([this] { history(false); });
  redo_button_.signal_clicked().connect([this] { history(true); });
  open_.signal_clicked().connect([this] {
    if (auto *f = selected())
      open_entity_(f->entity_id);
  });
  export_.signal_clicked().connect(
      sigc::mem_fun(*this, &RegionalCartographyWorkspace::choose_export));
  canvas_.set_draw_func(
      sigc::mem_fun(*this, &RegionalCartographyWorkspace::draw));
  auto click = Gtk::GestureClick::create();
  click->set_button(1);
  click->signal_released().connect([this](int, double x, double y) {
    if (!dragged_)
      this->click(x, y);
  });
  canvas_.add_controller(click);
  auto drag = Gtk::GestureDrag::create();
  drag->set_button(1);
  drag->signal_drag_begin().connect(
      sigc::mem_fun(*this, &RegionalCartographyWorkspace::start_drag));
  drag->signal_drag_update().connect(
      sigc::mem_fun(*this, &RegionalCartographyWorkspace::update_drag));
  drag->signal_drag_end().connect([this](double, double) { end_drag(); });
  canvas_.add_controller(drag);
  auto scroll = Gtk::EventControllerScroll::create();
  scroll->set_flags(Gtk::EventControllerScroll::Flags::VERTICAL);
  scroll->signal_scroll().connect(
      [this](double, double dy) {
        zoom(dy > 0 ? 1 / 1.2 : 1.2);
        return true;
      },
      false);
  canvas_.add_controller(scroll);
  auto keys = Gtk::EventControllerKey::create();
  keys->signal_key_pressed().connect(
      [this](guint key, guint, Gdk::ModifierType mods) {
        const auto mask = static_cast<unsigned>(mods);
        if ((mask & GDK_CONTROL_MASK) && key == GDK_KEY_z) {
          history((mask & GDK_SHIFT_MASK) != 0);
          return true;
        }
        if ((mask & GDK_CONTROL_MASK) && (mask & GDK_SHIFT_MASK) &&
            (key == GDK_KEY_E || key == GDK_KEY_e)) {
          choose_export();
          return true;
        }
        if (key == GDK_KEY_Escape) {
          draft_.reset();
          dragged_vertex_.reset();
          measure_start_.reset();
          measure_end_.reset();
          update_actions();
          canvas_.queue_draw();
          return true;
        }
        if (key == GDK_KEY_plus || key == GDK_KEY_equal) {
          zoom(1.4);
          return true;
        }
        if (key == GDK_KEY_minus) {
          zoom(1 / 1.4);
          return true;
        }
        if (!map_)
          return false;
        const double step =
            static_cast<double>(map_->width_m) / 20 / camera_.zoom;
        if (key == GDK_KEY_Left)
          camera_.x -= step;
        else if (key == GDK_KEY_Right)
          camera_.x += step;
        else if (key == GDK_KEY_Up)
          camera_.y += step;
        else if (key == GDK_KEY_Down)
          camera_.y -= step;
        else
          return false;
        camera_.x =
            std::clamp(camera_.x, 0., static_cast<double>(map_->width_m));
        camera_.y =
            std::clamp(camera_.y, 0., static_cast<double>(map_->height_m));
        canvas_.queue_draw();
        remember();
        return true;
      },
      false);
  canvas_.add_controller(keys);
  signal_map().connect(
      sigc::mem_fun(*this, &RegionalCartographyWorkspace::refresh));
  legend_.set_text(legend_text(theme()));
  update_actions();
}
regional::Theme RegionalCartographyWorkspace::theme() const {
  return themes_.get_active_id() == "political" ? Theme::Political
         : themes_.get_active_id() == "hydro"   ? Theme::Hydrography
                                                : Theme::Physical;
}
void RegionalCartographyWorkspace::set_theme(Theme t) {
  themes_.set_active_id(t == Theme::Physical    ? "physical"
                        : t == Theme::Political ? "political"
                                                : "hydro");
}
const regional::Feature *RegionalCartographyWorkspace::selected() const {
  if (map_)
    for (const auto &f : map_->features)
      if (f.id == selected_id_)
        return &f;
  return nullptr;
}
regional::Viewport RegionalCartographyWorkspace::viewport() const {
  return {12, 12, static_cast<double>(std::max(1, canvas_.get_width() - 24)),
          static_cast<double>(std::max(1, canvas_.get_height() - 24))};
}
void RegionalCartographyWorkspace::error(const std::exception &e) {
  message_.set_text("Mapa regional: " + author::diagnostic(e.what()));
}
void RegionalCartographyWorkspace::remember() {
  if (!map_ || project_id_.empty())
    return;
  (void)set_ui_preferences(
      "regional-" + project_id_,
      {{map_->id + ".x", number(camera_.x, 4)},
       {map_->id + ".y", number(camera_.y, 4)},
       {map_->id + ".zoom", number(camera_.zoom, 5)},
       {map_->id + ".theme", themes_.get_active_id().raw()},
       {map_->id + ".selected", selected_id_}});
}
void RegionalCartographyWorkspace::restore() {
  if (!map_)
    return;
  const auto group = "regional-" + project_id_, id = map_->id;
  camera_ = {static_cast<double>(map_->width_m) / 2,
             static_cast<double>(map_->height_m) / 2, 1};
  try {
    const auto prefs =
        ui_preferences(group, {id + ".x", id + ".y", id + ".zoom",
                               id + ".theme", id + ".selected"});
    if (prefs.contains(id + ".x"))
      camera_.x = std::stod(prefs.at(id + ".x"));
    if (prefs.contains(id + ".y"))
      camera_.y = std::stod(prefs.at(id + ".y"));
    if (prefs.contains(id + ".zoom"))
      camera_.zoom = std::stod(prefs.at(id + ".zoom"));
    if (!std::isfinite(camera_.x) || !std::isfinite(camera_.y) ||
        !std::isfinite(camera_.zoom))
      throw std::runtime_error("Preferência inválida");
    camera_.x = std::clamp(camera_.x, 0., static_cast<double>(map_->width_m));
    camera_.y = std::clamp(camera_.y, 0., static_cast<double>(map_->height_m));
    camera_.zoom = std::clamp(camera_.zoom, 1., 16.);
    if (prefs.contains(id + ".theme"))
      themes_.set_active_id(prefs.at(id + ".theme"));
    if (prefs.contains(id + ".selected"))
      selected_id_ = prefs.at(id + ".selected");
  } catch (const std::exception &) {
    camera_ = {static_cast<double>(map_->width_m) / 2,
               static_cast<double>(map_->height_m) / 2, 1};
  }
}
void RegionalCartographyWorkspace::reset() {
  remember();
  loading_ = true;
  maps_combo_.remove_all();
  elements_.remove_all();
  parts_.remove_all();
  vertices_.remove_all();
  loading_ = false;
  map_.reset();
  maps_.clear();
  selected_id_.clear();
  project_path_.clear();
  project_id_.clear();
  draft_.reset();
  dragged_vertex_.reset();
  measure_start_.reset();
  measure_end_.reset();
  undo_.clear();
  redo_.clear();
  frame_.set_text(
      "Abra a demonstração regional para explorar e editar seus elementos.");
  details_.set_text("");
  position_.set_text("");
  message_.set_text("");
  update_actions();
  canvas_.queue_draw();
}
void RegionalCartographyWorkspace::refresh() {
  try {
    if (!service_.current()) {
      reset();
      return;
    }
    const auto path = service_.current()->path().string();
    const bool changed = path != project_path_;
    if (changed) {
      reset();
      project_path_ = path;
      project_id_ = service_.current()->manifest().project_id;
    }
    const auto old = map_ ? map_->id : std::string{};
    maps_ = Repository(path).maps();
    loading_ = true;
    maps_combo_.remove_all();
    for (const auto &m : maps_)
      maps_combo_.append(m.id, m.name);
    if (!old.empty())
      maps_combo_.set_active_id(old);
    if (maps_combo_.get_active_row_number() < 0 && !maps_.empty())
      maps_combo_.set_active(0);
    loading_ = false;
    if (maps_.empty()) {
      map_.reset();
      frame_.set_text("Este Projeto não possui região vetorial. A consulta não "
                      "cria dados ou tabelas.");
      update_actions();
      canvas_.queue_draw();
      return;
    }
    select_map();
  } catch (const std::exception &e) {
    loading_ = false;
    error(e);
  }
}
void RegionalCartographyWorkspace::select_map() {
  if (loading_ || project_path_.empty() || maps_combo_.get_active_id().empty())
    return;
  try {
    const auto id = maps_combo_.get_active_id().raw();
    const bool different = !map_ || map_->id != id;
    if (different)
      remember();
    auto next = Repository(project_path_).load(id);
    if (different || (map_ && map_->revision != next.revision)) {
      undo_.clear();
      redo_.clear();
    }
    map_ = std::move(next);
    draft_.reset();
    dragged_vertex_.reset();
    loading_ = true;
    if (different) {
      selected_id_.clear();
      restore();
      measure_start_.reset();
      measure_end_.reset();
    }
    elements_.remove_all();
    auto items = map_->features;
    std::stable_sort(
        items.begin(), items.end(), [](const auto &a, const auto &b) {
          return a.kind != b.kind
                     ? static_cast<int>(a.kind) < static_cast<int>(b.kind)
                     : a.name < b.name;
        });
    for (const auto &f : items)
      elements_.append(f.id, kind_name(f.kind) + " · " + f.name);
    if (!selected())
      selected_id_ = items.empty() ? "" : items.front().id;
    if (!selected_id_.empty())
      elements_.set_active_id(selected_id_);
    loading_ = false;
    frame_.set_text(
        std::to_string(map_->features.size()) + " elementos compartilhados · " +
        number(static_cast<double>(map_->width_m) / 1000, 0) + " × " +
        number(static_cast<double>(map_->height_m) / 1000, 0) +
        " km · coordenadas locais em metros");
    refresh_inspector();
    canvas_.queue_draw();
    update_actions();
  } catch (const std::exception &e) {
    loading_ = false;
    error(e);
  }
}
void RegionalCartographyWorkspace::select_feature(const std::string &id) {
  if (!map_ || draft_)
    return;
  if (std::none_of(map_->features.begin(), map_->features.end(),
                   [&](const auto &f) { return f.id == id; }))
    return;
  selected_id_ = id;
  part_index_ = vertex_index_ = 0;
  loading_ = true;
  elements_.set_active_id(id);
  loading_ = false;
  refresh_inspector();
  canvas_.queue_draw();
  remember();
}
bool RegionalCartographyWorkspace::reveal(const std::string &id,
                                          const std::string &map) {
  if (!map.empty() && !maps_combo_.set_active_id(map))
    return false;
  if (!map_ || (!map.empty() && map_->id != map) || draft_)
    return false;
  const auto feature = std::find_if(map_->features.begin(), map_->features.end(),
      [&](const auto &candidate) {
        return candidate.id == id || candidate.entity_id == id;
      });
  if (feature == map_->features.end())
    return false;
  select_feature(feature->id);
  return true;
}
void RegionalCartographyWorkspace::refresh_vertices() {
  refresh_inspector();
  canvas_.queue_draw();
}
void RegionalCartographyWorkspace::refresh_inspector() {
  const auto *f = selected();
  parts_.set_visible(f && f->paths.size() > 1);
  vertices_.set_visible(f && !is_point(f->kind));
  insert_.set_visible(f && !is_point(f->kind) && editing_.get_active());
  remove_.set_visible(f && !is_point(f->kind) && editing_.get_active());
  if (!f) {
    update_actions();
    return;
  }
  loading_ = true;
  part_index_ = std::min(part_index_, f->paths.size() - 1);
  vertex_index_ = std::min(vertex_index_, f->paths[part_index_].size() - 1);
  parts_.remove_all();
  for (std::size_t i = 0; i < f->paths.size(); ++i)
    parts_.append(std::to_string(i), "Parte " + std::to_string(i + 1));
  parts_.set_active_id(std::to_string(part_index_));
  vertices_.remove_all();
  for (std::size_t i = 0; i < f->paths[part_index_].size(); ++i)
    vertices_.append(std::to_string(i), "Vértice " + std::to_string(i + 1));
  vertices_.set_active_id(std::to_string(vertex_index_));
  loading_ = false;
  details_.set_text(kind_name(f->kind) + "\n" + f->note +
                    ((f->kind == Kind::River || f->kind == Kind::Road)
                         ? "\nExtensão geométrica das partes: " +
                               number(path_length(*f) / 1000) + " km."
                         : ""));
  const auto p = f->paths[part_index_][vertex_index_];
  position_.set_text("X " + number(static_cast<double>(p.x) / 1000, 3) +
                     " km  ·  Y " + number(static_cast<double>(p.y) / 1000, 3) +
                     " km");
  update_actions();
}
void RegionalCartographyWorkspace::update_actions() {
  const bool map = map_.has_value(), chosen = selected() != nullptr,
             ready = map && !draft_;
  for (auto *w : std::vector<Gtk::Widget *>{&themes_, &plus_, &minus_, &fit_,
                                            &measure_mode_, &formats_})
    w->set_sensitive(ready);
  export_.set_sensitive(ready);
  elements_.set_sensitive(ready);
  editing_.set_sensitive(ready && chosen);
  open_.set_sensitive(ready && chosen);
  coordinates_.set_sensitive(ready && chosen);
  measure_vertex_.set_sensitive(ready && chosen);
  parts_.set_sensitive(ready && chosen);
  vertices_.set_sensitive(ready && chosen);
  undo_button_.set_sensitive(ready && !undo_.empty());
  redo_button_.set_sensitive(ready && !redo_.empty());
  const auto *f = selected();
  insert_.set_sensitive(ready && f && !is_point(f->kind));
  remove_.set_sensitive(ready && f && !is_point(f->kind) &&
                        f->paths.at(part_index_).size() >
                            (is_area(f->kind) ? 3u : 2u));
}
void RegionalCartographyWorkspace::zoom(double factor) {
  if (!map_ || draft_)
    return;
  camera_.zoom = std::clamp(camera_.zoom * factor, 1., 16.);
  canvas_.queue_draw();
  remember();
}
void RegionalCartographyWorkspace::draw(const Cairo::RefPtr<Cairo::Context> &cr,
                                        int w, int h) {
  cr->set_source_rgb(.96, .94, .87);
  cr->paint();
  if (!map_) {
    cr->set_source_rgb(.2, .25, .28);
    cr->set_font_size(17);
    cr->move_to(30, static_cast<double>(h) / 2);
    cr->show_text("Abra a amostra regional para começar.");
    return;
  }
  auto view = *map_;
  if (draft_)
    for (auto &f : view.features)
      if (f.id == draft_->id)
        f = *draft_;
  const Viewport v{12, 12, static_cast<double>(std::max(1, w - 24)),
                   static_cast<double>(std::max(1, h - 24))};
  paint_map(cr, view, theme(), camera_, v, selected_id_, editing_.get_active());
  if (measure_start_) {
    const auto t = transform(*map_, camera_, v);
    const auto a = t.screen(*measure_start_);
    cr->set_source_rgb(.75, .2, .16);
    cr->arc(a.x, a.y, 5, 0, 6.283185307);
    cr->fill();
    if (measure_end_) {
      const auto b = t.screen(*measure_end_);
      cr->set_dash(std::vector<double>{6, 4}, 0);
      cr->set_line_width(2);
      cr->move_to(a.x, a.y);
      cr->line_to(b.x, b.y);
      cr->stroke();
      cr->unset_dash();
    }
  }
}
void RegionalCartographyWorkspace::click(double x, double y) {
  if (!map_)
    return;
  canvas_.grab_focus();
  const auto t = transform(*map_, camera_, viewport());
  const auto point = t.world({x, y});
  if (point.x < 0 || point.y < 0 || point.x > map_->width_m ||
      point.y > map_->height_m)
    return;
  if (measure_mode_.get_active()) {
    measure(point);
    return;
  }
  const Feature *hit = nullptr;
  int priority = -1;
  for (const auto &f : map_->features) {
    bool found = false;
    const int rank = is_point(f.kind) ? 3 : is_area(f.kind) ? 1 : 2;
    for (const auto &path : f.paths) {
      if (is_point(f.kind)) {
        const auto p = t.screen(path.front());
        found = std::hypot(p.x - x, p.y - y) < 12;
      } else if (!is_area(f.kind)) {
        for (std::size_t i = 1; i < path.size(); ++i)
          found = found ||
                  segment({x, y}, t.screen(path[i - 1]), t.screen(path[i])) < 7;
      } else {
        bool inside = false;
        for (std::size_t i = 0, j = path.size() - 1; i < path.size(); j = i++) {
          const auto a = t.screen(path[i]), b = t.screen(path[j]);
          if ((a.y > y) != (b.y > y) &&
              x < (b.x - a.x) * (y - a.y) / (b.y - a.y) + a.x)
            inside = !inside;
        }
        found = found || inside;
      }
    }
    if (found && rank > priority) {
      hit = &f;
      priority = rank;
    }
  }
  if (hit)
    select_feature(hit->id);
}
void RegionalCartographyWorkspace::start_drag(double x, double y) {
  dragged_ = false;
  dragged_vertex_.reset();
  draft_.reset();
  drag_camera_ = camera_;
  if (!map_ || measure_mode_.get_active())
    return;
  if (editing_.get_active())
    if (const auto *f = selected()) {
      const auto t = transform(*map_, camera_, viewport());
      for (std::size_t a = 0; a < f->paths.size(); ++a)
        for (std::size_t b = 0; b < f->paths[a].size(); ++b) {
          const auto p = t.screen(f->paths[a][b]);
          if (std::hypot(x - p.x, y - p.y) < 12) {
            dragged_vertex_ = {{a, b}};
            part_index_ = a;
            vertex_index_ = b;
            draft_ = *f;
            update_actions();
            return;
          }
        }
    }
}
void RegionalCartographyWorkspace::update_drag(double dx, double dy) {
  if (!map_ || measure_mode_.get_active())
    return;
  if (std::abs(dx) + std::abs(dy) > 3)
    dragged_ = true;
  const auto t = transform(*map_, drag_camera_, viewport());
  if (dragged_vertex_ && draft_ && selected()) {
    const auto [a, b] = *dragged_vertex_;
    const auto original = selected()->paths[a][b];
    draft_->paths[a][b] = {
        std::clamp(original.x +
                       static_cast<std::int64_t>(std::llround(dx / t.scale)),
                   std::int64_t{0}, map_->width_m),
        std::clamp(original.y -
                       static_cast<std::int64_t>(std::llround(dy / t.scale)),
                   std::int64_t{0}, map_->height_m)};
  } else {
    camera_.x = std::clamp(drag_camera_.x - dx / t.scale, 0.,
                           static_cast<double>(map_->width_m));
    camera_.y = std::clamp(drag_camera_.y + dy / t.scale, 0.,
                           static_cast<double>(map_->height_m));
  }
  canvas_.queue_draw();
}
void RegionalCartographyWorkspace::end_drag() {
  if (draft_ && selected()) {
    auto next = *draft_;
    const auto expected = *selected();
    draft_.reset();
    dragged_vertex_.reset();
    if (!same_content(expected, next))
      try {
        commit(expected, next);
      } catch (const std::exception &e) {
        error(e);
      }
  }
  draft_.reset();
  dragged_vertex_.reset();
  update_actions();
  canvas_.queue_draw();
  remember();
}
void RegionalCartographyWorkspace::commit(const Feature &before,
                                          const Feature &after, bool record) {
  if (!map_ || before.map_id != map_->id)
    throw std::runtime_error(
        "A região mudou; reabra o elemento antes de editar.");
  auto saved = Repository(project_path_).replace(*map_, before, after);
  if (record) {
    undo_.push_back({before, saved});
    if (undo_.size() > 40)
      undo_.erase(undo_.begin());
    redo_.clear();
  }
  map_ = Repository(project_path_).load(map_->id);
  refresh_inspector();
  canvas_.queue_draw();
  update_actions();
  message_.set_text("Traçado salvo · revisão " +
                    std::to_string(map_->revision) +
                    ". A identidade no Planejamento foi preservada.");
}
void RegionalCartographyWorkspace::move_vertex(std::size_t part,
                                               std::size_t vertex, Point p) {
  const auto *f = selected();
  if (!f || draft_)
    throw std::runtime_error("Selecione um elemento e conclua o arraste.");
  auto after = *f;
  after.paths.at(part).at(vertex) = p;
  commit(*f, after);
}
void RegionalCartographyWorkspace::coordinates() {
  auto *owner = dynamic_cast<Gtk::Window *>(get_root());
  const auto *f = selected();
  if (!owner || !f || !map_ || draft_)
    return;
  const auto expected = *f;
  const auto a = part_index_, b = vertex_index_;
  const auto p = f->paths[a][b];
  const auto path = project_path_;
  auto *dialog = new OverlayDialog("Coordenadas do vértice", *owner, true);
  dialog->set_secondary_text(
      "Valores em quilômetros no referencial local. Aplicar grava somente este "
      "vértice; a identidade do elemento permanece.");
  const auto field = [&](const std::string &name, double value,
                         double maximum) {
    auto *l = Gtk::make_managed<Gtk::Label>(name);
    l->set_xalign(0);
    dialog->get_content_area()->append(*l);
    auto *s = Gtk::make_managed<Gtk::SpinButton>();
    s->set_range(0, maximum);
    s->set_increments(.1, 1);
    s->set_digits(3);
    s->set_value(value);
    set_accessible_label(*s, name);
    dialog->get_content_area()->append(*s);
    return s;
  };
  auto *x = field("X (km)", static_cast<double>(p.x) / 1000,
                  static_cast<double>(map_->width_m) / 1000),
       *y = field("Y (km)", static_cast<double>(p.y) / 1000,
                  static_cast<double>(map_->height_m) / 1000);
  dialog->add_button("Cancelar", Gtk::ResponseType::CANCEL);
  dialog->add_button("Aplicar coordenadas", Gtk::ResponseType::ACCEPT);
  dialog->signal_response().connect(sigc::track_object(
      [this, dialog, expected, path, a, b, x, y](int response) {
        if (response == Gtk::ResponseType::ACCEPT)
          try {
            if (project_path_ != path)
              throw std::runtime_error("O Projeto mudou.");
            auto after = expected;
            after.paths[a][b] = {std::llround(x->get_value() * 1000),
                                 std::llround(y->get_value() * 1000)};
            if (!same_content(expected, after))
              commit(expected, after);
          } catch (const std::exception &e) {
            error(e);
          }
        dialog->hide();
      },
      *this));
  dialog->present();
}
void RegionalCartographyWorkspace::insert_vertex() {
  try {
    const auto *f = selected();
    if (!f || is_point(f->kind) || draft_)
      return;
    auto after = *f;
    auto &path = after.paths.at(part_index_);
    std::size_t a = vertex_index_, b = (a + 1) % path.size();
    if (!is_area(f->kind) && a == path.size() - 1) {
      --a;
      b = a + 1;
    }
    const Point p{(path[a].x + path[b].x) / 2, (path[a].y + path[b].y) / 2};
    path.insert(path.begin() + static_cast<std::ptrdiff_t>(a + 1), p);
    commit(*f, after);
    vertex_index_ = a + 1;
    refresh_inspector();
    canvas_.queue_draw();
  } catch (const std::exception &e) {
    error(e);
  }
}
void RegionalCartographyWorkspace::remove_vertex() {
  try {
    const auto *f = selected();
    if (!f || is_point(f->kind) || draft_)
      return;
    auto after = *f;
    auto &path = after.paths.at(part_index_);
    if (path.size() <= (is_area(f->kind) ? 3u : 2u))
      return;
    path.erase(path.begin() + static_cast<std::ptrdiff_t>(vertex_index_));
    commit(*f, after);
  } catch (const std::exception &e) {
    error(e);
  }
}
void RegionalCartographyWorkspace::history(bool redo) {
  if (draft_)
    return;
  auto &from = redo ? redo_ : undo_, &to = redo ? undo_ : redo_;
  if (from.empty() || !map_)
    return;
  try {
    const auto edit = from.back();
    const auto &expected = redo ? edit.before : edit.after;
    const auto &desired = redo ? edit.after : edit.before;
    const auto it =
        std::find_if(map_->features.begin(), map_->features.end(),
                     [&](const auto &f) { return f.id == expected.id; });
    if (it == map_->features.end() || !same_content(*it, expected))
      throw std::runtime_error(
          "O elemento já mudou; recarregue antes de usar o histórico.");
    const auto current = *it;
    commit(current, desired, false);
    from.pop_back();
    to.push_back(edit);
    select_feature(desired.id);
    message_.set_text(redo ? "Traçado refeito e salvo."
                           : "Traçado desfeito e salvo.");
    update_actions();
  } catch (const std::exception &e) {
    error(e);
  }
}
void RegionalCartographyWorkspace::measure(Point p) {
  if (!measure_start_ || measure_end_) {
    measure_start_ = p;
    measure_end_.reset();
    message_.set_text("Primeiro ponto definido. Selecione outro ponto ou "
                      "vértice para concluir.");
  } else {
    measure_end_ = p;
    const double metres =
        std::hypot(static_cast<double>(p.x - measure_start_->x),
                   static_cast<double>(p.y - measure_start_->y));
    message_.set_text("Distância no referencial: " + number(metres / 1000) +
                      " km. Não é percurso nem tempo de viagem.");
  }
  canvas_.queue_draw();
}
void RegionalCartographyWorkspace::export_to(
    const std::filesystem::path &path) {
  if (!map_ || draft_)
    throw std::runtime_error("Conclua ou cancele o arraste antes de exportar.");
  export_map(*map_, theme(), path);
}
void RegionalCartographyWorkspace::choose_export() {
  auto *owner = dynamic_cast<Gtk::Window *>(get_root());
  if (!owner || !map_ || draft_) {
    message_.set_text("Conclua ou cancele a edição antes de exportar.");
    return;
  }
  const auto snapshot = *map_;
  const auto chosen = theme();
  const auto extension = "." + formats_.get_active_id().raw();
  auto dialog = Gtk::FileChooserNative::create(
      "Exportar região inteira — " + theme_name(chosen), *owner,
      Gtk::FileChooser::Action::SAVE, "Exportar", "Cancelar");
  dialog->set_modal(true);
  dialog->set_current_name("vale-da-confluencia-" +
                           std::to_string(static_cast<int>(chosen)) +
                           extension);
  dialog->signal_response().connect(sigc::track_object(
      [this, dialog, snapshot, chosen, extension](int response) {
        if (response == Gtk::ResponseType::ACCEPT)
          try {
            const auto file = dialog->get_file();
            if (!file)
              throw std::runtime_error("Destino indisponível.");
            std::filesystem::path path = file->get_path();
            if (path.extension() != extension) {
              path += extension;
              if (std::filesystem::exists(path))
                throw std::runtime_error(
                    "O destino com a extensão correta já existe. Selecione "
                    "esse arquivo explicitamente para substituí-lo.");
            }
            export_map(snapshot, chosen, path);
            message_.set_text("Região inteira exportada · " +
                              theme_name(chosen) + " · revisão " +
                              std::to_string(snapshot.revision) +
                              ". O Projeto foi preservado.");
          } catch (const std::exception &e) {
            error(e);
          }
      },
      *this));
  dialog->show();
}
} // namespace inde::ui

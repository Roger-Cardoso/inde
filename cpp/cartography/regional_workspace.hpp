#pragma once
#include "inde/application/project_service.hpp"
#include "regional_render.hpp"
#include "inde/ui/view_state.hpp"
#include <functional>
#include <gtkmm.h>
#include <map>
#include <optional>

namespace inde::ui {
class RegionalCartographyWorkspace final : public Gtk::Box {
public:
  explicit RegionalCartographyWorkspace(
      application::ProjectService &, std::function<void(const std::string &)>);
  void refresh();
  ViewState capture_view() const;
  bool navigation_ready() const { return !draft_; }
  void restore_view(const ViewState &);
  void reset();
  bool reveal(const std::string &id, const std::string &map = {});
  void select_feature(const std::string &);
  void set_theme(regional::Theme);
  void move_vertex(std::size_t part, std::size_t vertex, regional::Point);
  void history(bool redo);
  void export_to(const std::filesystem::path &);
  const regional::Map *snapshot() const { return map_ ? &*map_ : nullptr; }
  regional::Theme theme() const;
  Gtk::DrawingArea &canvas() { return canvas_; }
  regional::Camera camera() const { return camera_; }

private:
  const regional::Feature *selected() const;
  regional::Viewport viewport() const;
  void select_map();
  void refresh_inspector();
  void refresh_vertices();
  void update_actions();
  void remember();
  void restore();
  void zoom(double);
  void draw(const Cairo::RefPtr<Cairo::Context> &, int, int);
  void click(double, double);
  void start_drag(double, double);
  void update_drag(double, double);
  void end_drag();
  void commit(const regional::Feature &, const regional::Feature &,
              bool record = true);
  void coordinates();
  void insert_vertex();
  void remove_vertex();
  void measure(regional::Point);
  void choose_export();
  void error(const std::exception &);
  application::ProjectService &service_;
  std::function<void(const std::string &)> open_entity_;
  std::string project_path_, project_id_, selected_id_;
  std::optional<regional::Map> map_;
  std::vector<regional::Map> maps_;
  regional::Camera camera_, drag_camera_;
  std::optional<regional::Feature> draft_;
  std::optional<regional::Point> measure_start_, measure_end_;
  std::optional<std::pair<std::size_t, std::size_t>> dragged_vertex_;
  std::size_t part_index_{}, vertex_index_{};
  bool loading_{}, dragged_{};
  struct Edit {
    regional::Feature before, after;
  };
  std::vector<Edit> undo_, redo_;
  Gtk::Box toolbar_{Gtk::Orientation::HORIZONTAL, 6};
  Gtk::ComboBoxText maps_combo_, themes_, formats_;
  Gtk::Button minus_{"−"}, plus_{"+"}, fit_{"Ver região"},
      export_{"Exportar região…"};
  Gtk::ToggleButton measure_mode_{"Medir"};
  Gtk::Paned split_{Gtk::Orientation::HORIZONTAL};
  Gtk::DrawingArea canvas_;
  Gtk::ScrolledWindow scroll_;
  Gtk::Box inspector_{Gtk::Orientation::VERTICAL, 10};
  Gtk::ComboBoxText elements_, parts_, vertices_;
  Gtk::Label frame_, details_, position_, legend_, message_, empty_;
  Gtk::CheckButton editing_{"Editar traçado no mapa"};
  Gtk::Button coordinates_{"Definir coordenadas…"}, insert_{"Inserir vértice"},
      remove_{"Remover vértice"};
  Gtk::Button undo_button_{"Desfazer"}, redo_button_{"Refazer"},
      open_{"Abrir no Planejamento"}, measure_vertex_{"Usar vértice na medida"};
};
} // namespace inde::ui

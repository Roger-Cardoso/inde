#pragma once

#include "earth_archive.hpp"
#include <filesystem>
#include <gtkmm.h>

namespace inde::carto { struct RegionPackage; }

namespace inde::ui {
struct EarthReferenceState {
  double latitude{-15}, longitude{-52}, zoom{5};
  unsigned layers{carto::theme_bit(carto::MapTheme::Places)};
};
class EarthReferenceWorkspace final : public Gtk::Box {
public:
  EarthReferenceWorkspace();
  ~EarthReferenceWorkspace() override;
  void open();
  void close();
  void set_layer(carto::MapTheme, bool);
  void go(double latitude, double longitude, double zoom);
  void zoom(double delta);
  bool ready() const { return ready_; }
  bool loading() const { return loading_; }
  unsigned rendered_layers() const { return frame_.layers; }
  int map_count() const { return ready_ ? 1 : 0; }
  const std::string &error() const { return error_; }
  const EarthReferenceState &state() const { return state_; }
  carto::RegionPackage prepare_cut() const;
  sigc::signal<void()> &signal_cut_requested() { return cut_requested_; }
  sigc::signal<void()> &signal_changed() { return changed_; }

private:
  struct Worker;
  void queue();
  void receive();
  void draw(const Cairo::RefPtr<Cairo::Context> &, int width, int height);
  void inspect(double x, double y);
  void load_state();
  void save_state();
  void update_controls();

  std::filesystem::path root_, resources_, preferences_;
  EarthReferenceState state_;
  carto::EarthFrame frame_;
  carto::EarthPoint drag_start_, drag_pixel_;
  Gtk::DrawingArea canvas_;
  Gtk::Box controls_{Gtk::Orientation::HORIZONTAL, 8};
  Gtk::Label status_, attribution_;
  Gtk::Button author_{"Criar região deste recorte…"};
  Gtk::CheckButton adm2_{"Mostrar ADM2"};
  Gtk::ComboBoxText preset_, biome_;
  bool open_{}, ready_{}, loading_{};
  std::uint64_t revision_{};
  std::string error_;
  sigc::connection debounce_;
  sigc::signal<void()> changed_;
  sigc::signal<void()> cut_requested_;
  std::unique_ptr<Worker> worker_;
};
}

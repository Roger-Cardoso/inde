#pragma once
#include "editor_design.hpp"
#include <functional>
#include <gtkmm.h>
#include <map>
#include <memory>
namespace inde::ui {
// A native height-for-width sheet. Logical sibling order remains independent
// of screen coordinates; paragraph widgets keep their authoritative buffers.
class EditorSurface final : public Gtk::Box {
public:
  EditorSurface();
  void set_spacing(int value) {
    if(spacing_==value)return;
    spacing_ = value;
    queue_resize();
  }
  int get_spacing() const { return spacing_; }
  void set_design(editor::Design, std::map<Gtk::Widget *, editor::Properties>);
  void preview(Gtk::Widget &widget, editor::Properties properties) {
    properties_[&widget] = std::make_shared<const editor::Properties>(std::move(properties));
    queue_resize();
  }
  std::function<void(bool, double)> add_guide;

protected:
  Gtk::SizeRequestMode get_request_mode_vfunc() const override;
  void measure_vfunc(Gtk::Orientation, int, int &, int &, int &,
                     int &) const override;
  void size_allocate_vfunc(int, int, int) override;
  void snapshot_vfunc(const Glib::RefPtr<Gtk::Snapshot> &) override;

private:
  struct Rect {
    Gtk::Widget *widget{};
    double x{}, y{}, w{}, h{}, z{};
    std::shared_ptr<const editor::Properties> properties;
  };
  std::vector<Rect> layout(int width) const;
  int spacing_{18};
  editor::Design design_;
  const std::shared_ptr<const editor::Properties> default_properties_=std::make_shared<const editor::Properties>(editor::defaults());
  std::map<Gtk::Widget *, std::shared_ptr<const editor::Properties>> properties_;
  std::vector<Rect> allocated_;
};
} // namespace inde::ui

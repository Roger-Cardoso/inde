#pragma once
#include "editor_design.hpp"
#include <gtkmm.h>
namespace inde::ui {
class EditorImage final : public Gtk::Widget {
  Glib::RefPtr<Gdk::Texture> texture_;
  editor::Properties p_;

public:
  EditorImage(Glib::RefPtr<Gdk::Texture> texture, editor::Properties p,
              const std::string &alt)
      : Glib::ObjectBase("IndeEditorImage"), Gtk::Widget(),
        texture_(std::move(texture)), p_(std::move(p)) {
    set_hexpand(true);
    gtk_accessible_update_property(
        GTK_ACCESSIBLE(gobj()), GTK_ACCESSIBLE_PROPERTY_LABEL, alt.c_str(), -1);
  }

protected:
  Gtk::SizeRequestMode get_request_mode_vfunc() const override {
    return Gtk::SizeRequestMode::HEIGHT_FOR_WIDTH;
  }
  void measure_vfunc(Gtk::Orientation axis, int size, int &minimum,
                     int &natural, int &mb, int &nb) const override {
    mb = nb = -1;
    if (axis == Gtk::Orientation::HORIZONTAL) {
      minimum = 32;
      natural = std::min(500, texture_->get_width());
      return;
    }
    const double width = size > 0 ? size : std::min(500, texture_->get_width());
    const double ratio =
        texture_->get_height() *
        (1 -
         (editor::number(p_, "crop_top") + editor::number(p_, "crop_bottom")) /
             100.) /
        (texture_->get_width() * (1 - (editor::number(p_, "crop_left") +
                                       editor::number(p_, "crop_right")) /
                                          100.));
    const double h = std::min(400., width * ratio);
    minimum = natural = static_cast<int>(
        h + (editor::number(p_, "reflection") > 0
                 ? h * .4 + editor::number(p_, "reflection_gap")
                 : 0));
  }
  void snapshot_vfunc(const Glib::RefPtr<Gtk::Snapshot> &snapshot) override {
    const auto n = [this](const char *key) { return editor::number(p_, key); };
    const double sw = texture_->get_width(), sh = texture_->get_height(),
                 cropw = sw * (1 - (n("crop_left") + n("crop_right")) / 100.),
                 croph = sh * (1 - (n("crop_top") + n("crop_bottom")) / 100.);
    const bool reflection = n("reflection") > 0;
    const double available =
        reflection ? (get_height() - n("reflection_gap")) / 1.4 : get_height();
    const double scale = std::min(get_width() / cropw, available / croph),
                 w = cropw * scale, h = croph * scale,
                 x = (get_width() - w) / 2.;
    const auto draw = [&] {
      graphene_rect_t clip{{static_cast<float>(x), 0},
                           {static_cast<float>(w), static_cast<float>(h)}};
      gtk_snapshot_push_clip(snapshot->gobj(), &clip);
      graphene_rect_t rect{
          {static_cast<float>(x - sw * n("crop_left") / 100. * scale),
           static_cast<float>(-sh * n("crop_top") / 100. * scale)},
          {static_cast<float>(sw * scale), static_cast<float>(sh * scale)}};
      gtk_snapshot_append_texture(snapshot->gobj(), texture_->gobj(), &rect);
      gtk_snapshot_pop(snapshot->gobj());
    };
    draw();
    if (reflection) {
      gtk_snapshot_save(snapshot->gobj());
      graphene_point_t at{0, static_cast<float>(2 * h + n("reflection_gap"))};
      gtk_snapshot_translate(snapshot->gobj(), &at);
      gtk_snapshot_scale(snapshot->gobj(), 1, -1);
      graphene_rect_t clip{
          {0, static_cast<float>(h * .6)},
          {static_cast<float>(get_width()), static_cast<float>(h * .4)}};
      gtk_snapshot_push_clip(snapshot->gobj(), &clip);
      gtk_snapshot_push_opacity(snapshot->gobj(), n("reflection"));
      draw();
      gtk_snapshot_pop(snapshot->gobj());
      gtk_snapshot_pop(snapshot->gobj());
      gtk_snapshot_restore(snapshot->gobj());
    }
  }
};
} // namespace inde::ui

#include "ui/editor_diagnostics.hpp"
#include "editor_surface.hpp"
#include "inde/ui/application_theme.hpp"
#include <algorithm>
#include <cmath>
namespace inde::ui {
EditorSurface::EditorSurface()
    : Glib::ObjectBase("IndeEditorSurface"),
      Gtk::Box(Gtk::Orientation::VERTICAL, 18) {
  set_layout_manager({});
  auto click = Gtk::GestureClick::create();
  click->signal_pressed().connect([this](int, double x, double y) {
    if (!design_.ruler || !add_guide)
      return;
    if (y < 22 && x > 22)
      add_guide(true, x - 22);
    else if (x < 22 && y > 22)
      add_guide(false, y - 22);
  });
  add_controller(click);
}
void EditorSurface::set_design(
    editor::Design design, std::map<Gtk::Widget *, editor::Properties> values) {
  design_ = std::move(design);
  properties_.clear();
  for(auto &[widget,properties]:values)
    properties_.emplace(widget,std::make_shared<const editor::Properties>(std::move(properties)));
  allocated_.clear();
  queue_resize();
  queue_draw();
}
Gtk::SizeRequestMode EditorSurface::get_request_mode_vfunc() const {
  return Gtk::SizeRequestMode::HEIGHT_FOR_WIDTH;
}
std::vector<EditorSurface::Rect> EditorSurface::layout(int width) const {
  EditorPhaseTimer timing("surface_layout");
  const double inset = design_.ruler ? 22 : 0;
  const double available = std::max(40., width - inset);
  double cursor = inset;
  std::vector<Rect> out;
  std::vector<Rect> obstacles;
  for (auto *w = const_cast<EditorSurface *>(this)->get_first_child(); w;
       w = w->get_next_sibling()) {
    if (!w->get_visible())
      continue;
    const auto at=properties_.find(w);
    const auto &p=at!=properties_.end()?at->second:default_properties_;
    const auto n = [&](const char *key) { return editor::number(*p, key); };
    const bool floating = editor::text(*p, "mode") != "flow";
    double x = inset, y = cursor, usable = available;
    if (floating) {
      x = inset + n("x");
      y = ((editor::text(*p, "mode") == "anchor" ||
            editor::text(*p, "reference") == "anchor")
               ? cursor
               : inset) +
          n("y");
    } else {
      y += n("p_before");
      for (const auto &o : obstacles)
        if (y < o.y + o.h && y + 30 > o.y) {
          if (editor::text(*o.properties, "wrap") == "top_bottom") {
            y = std::max(y, o.y + o.h + get_spacing());
            continue;
          }
          if (editor::text(*o.properties, "wrap") != "square")
            continue;
          const auto left = o.x - inset - 12,
                     right = inset + available - o.x - o.w - 12;
          if (std::max(left, right) < 120)
            y = std::max(y, o.y + o.h + get_spacing());
          else if (right >= left) {
            x = o.x + o.w + 12;
            usable = right;
          } else
            usable = left;
        }
    }
    const double requested = n("width") > 0 ? n("width")
                             : floating     ? std::min(260., usable)
                                            : usable;
    const int child_width =
        std::max(1, static_cast<int>(std::min(requested, usable)));
    int a{}, b{}, c{}, d{};
    w->measure(Gtk::Orientation::VERTICAL, child_width, a, b, c, d);
    const double h = n("height") > 0
                         ? std::max(n("height"), static_cast<double>(a))
                         : std::max(1, b);
    Rect rect{w, x, y, static_cast<double>(child_width), h, n("z"), p};
    if (floating)obstacles.push_back(rect);
    else cursor = y + h + get_spacing() + n("p_after");
    out.push_back(std::move(rect));
  }
  return out;
}
void EditorSurface::measure_vfunc(Gtk::Orientation orientation, int size,
                                  int &minimum, int &natural, int &mb,
                                  int &nb) const {
  mb = nb = -1;
  if (orientation == Gtk::Orientation::HORIZONTAL) {
    minimum = 180;
    natural = 720;
    for (auto *child = const_cast<EditorSurface *>(this)->get_first_child();
         child; child = child->get_next_sibling())
      if (child->get_visible()) {
        int a{}, b{}, c{}, d{};
        child->measure(Gtk::Orientation::HORIZONTAL, -1, a, b, c, d);
        minimum = std::max(minimum, a + (design_.ruler ? 22 : 0));
        natural = std::max(natural, b + (design_.ruler ? 22 : 0));
      }
    natural = std::max(minimum, std::min(1600, natural));
    return;
  }
  const auto rects = layout(size < 0 ? 720 : size);
  double bottom = design_.ruler ? 22 : 0;
  for (const auto &r : rects)
    bottom = std::max(bottom, r.y + r.h + get_spacing());
  minimum = natural = static_cast<int>(std::ceil(bottom));
}
void EditorSurface::size_allocate_vfunc(int width, int, int) {
  allocated_ = layout(width);
  for (const auto &r : allocated_) {
    graphene_point_t at{static_cast<float>(r.x), static_cast<float>(r.y)};
    auto *transform = gsk_transform_translate(nullptr, &at);
    const auto rotation = editor::number(*r.properties, "rotation");
    if (rotation != 0) {
      graphene_point_t center{static_cast<float>(r.w / 2),
                              static_cast<float>(r.h / 2)};
      transform = gsk_transform_translate(transform, &center);
      transform = gsk_transform_rotate(transform, static_cast<float>(rotation));
      center.x = -center.x;
      center.y = -center.y;
      transform = gsk_transform_translate(transform, &center);
    }
    const auto sx = editor::flag(*r.properties, "flip_x") ? -1.f : 1.f,
               sy = editor::flag(*r.properties, "flip_y") ? -1.f : 1.f;
    if (sx < 0 || sy < 0) {
      graphene_point_t shift{sx < 0 ? static_cast<float>(r.w) : 0.f,
                             sy < 0 ? static_cast<float>(r.h) : 0.f};
      transform = gsk_transform_translate(transform, &shift);
      transform = gsk_transform_scale(transform, sx, sy);
    }
    gtk_widget_allocate(r.widget->gobj(), static_cast<int>(r.w),
                        static_cast<int>(r.h), -1, transform);
  }
}
void EditorSurface::snapshot_vfunc(
    const Glib::RefPtr<Gtk::Snapshot> &snapshot) {
  EditorPhaseTimer timing("surface_snapshot");
  // Geometry owns immutable style values. Sorting pointers avoids cloning all
  // maps (and their strings) on every frame of a long manuscript.
  std::vector<const Rect *> order;order.reserve(allocated_.size());
  for(const auto &r:allocated_)order.push_back(&r);
  std::stable_sort(order.begin(),order.end(),[](const auto *a,const auto *b){
    const auto z=[](const auto *r){return editor::text(*r->properties,"wrap")=="behind"?-20000.:r->z;};
    return z(a)<z(b);
  });
  for(const auto *r:order)
    if(r->widget->get_parent()==this && r->widget->get_visible())
      gtk_widget_snapshot_child(GTK_WIDGET(gobj()),r->widget->gobj(),snapshot->gobj());
  if (!design_.ruler && !design_.guides)
    return;
  graphene_rect_t bounds{
      {0, 0},
      {static_cast<float>(get_width()), static_cast<float>(get_height())}};
  auto *cr = gtk_snapshot_append_cairo(snapshot->gobj(), &bounds);
  const Gdk::RGBA color(application_theme_is_dark() ? "#c8d0dc" : "#495361");
  cairo_set_source_rgba(cr, color.get_red(), color.get_green(),
                        color.get_blue(), .7);
  cairo_set_line_width(cr, 1);
  const double origin = design_.ruler ? 22 : 0;
  if (design_.ruler) {
    cairo_select_font_face(cr, "sans", CAIRO_FONT_SLANT_NORMAL,
                           CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, 9);
    for (int x = 0; x < get_width(); x += 10) {
      cairo_move_to(cr, origin + x, 20);
      cairo_line_to(cr, origin + x, x % 50 ? 16 : 10);
      if (x % 50 == 0) {
        cairo_move_to(cr, origin + x + 2, 9);
        cairo_show_text(cr, std::to_string(x).c_str());
      }
    }
    for (int y = 0; y < get_height(); y += 10) {
      cairo_move_to(cr, 20, origin + y);
      cairo_line_to(cr, y % 50 ? 16 : 10, origin + y);
    }
    cairo_stroke(cr);
  }
  if (design_.guides) {
    const double dash[]{4, 4};
    cairo_set_dash(cr, dash, 2, 0);
    cairo_set_source_rgba(cr, .2, .5, .85, .55);
    for (double x : design_.vertical_guides) {
      cairo_move_to(cr, origin + x, origin);
      cairo_line_to(cr, origin + x, get_height());
    }
    for (double y : design_.horizontal_guides) {
      cairo_move_to(cr, origin, origin + y);
      cairo_line_to(cr, get_width(), origin + y);
    }
    cairo_stroke(cr);
  }
  cairo_destroy(cr);
}
} // namespace inde::ui

#include "earth_render.hpp"
#include "geometry_clip.hpp"

#include <charconv>
#include <cstdint>
#include <memory>
#include <pango/pangocairo.h>
#include <set>
#include <string_view>
#include <tuple>

namespace inde::carto {
namespace {
constexpr int label_width = 172;
constexpr double label_gap = 4;
constexpr double halo = 32;

bool area(EarthStyle style) {
  return style == EarthStyle::Land || style == EarthStyle::Lake || style == EarthStyle::Biome ||
         style == EarthStyle::HydroLake;
}

bool visible(const EarthFeature &item, int zoom, const EarthDisplay &display) {
  const auto active = [&](MapTheme id) { return (display.layers & theme_bit(id)) != 0; };
  switch (item.style) {
  case EarthStyle::Country: return zoom <= 8;
  case EarthStyle::Place: return active(MapTheme::Places) && item.value <= zoom;
  case EarthStyle::Biome: return active(MapTheme::Biomes) && (display.biome <= 0 || item.value == display.biome);
  case EarthStyle::Ecoregion: return active(MapTheme::Biomes) && zoom >= 6 && display.biome <= 0;
  case EarthStyle::Adm1: return active(MapTheme::Boundaries) && zoom >= 4;
  case EarthStyle::Adm2: return active(MapTheme::Boundaries) && zoom >= 7 && display.adm2;
  case EarthStyle::Relief: return active(MapTheme::Relief);
  case EarthStyle::Depth: return active(MapTheme::Depths);
  case EarthStyle::River:
  case EarthStyle::HydroLake: return active(MapTheme::Hydro);
  default: return true;
  }
}

void color(const Cairo::RefPtr<Cairo::Context> &cr, std::uint32_t rgb, double alpha = 1) {
  cr->set_source_rgba(((rgb >> 16) & 255) / 255., ((rgb >> 8) & 255) / 255., (rgb & 255) / 255., alpha);
}

std::uint32_t rgb(std::string_view hex) {
  if (hex.size() != 7 || hex.front() != '#') return 0x999999;
  std::uint32_t value{};
  const auto end = hex.data() + hex.size();
  const auto status = std::from_chars(hex.data() + 1, end, value, 16);
  return status.ec == std::errc{} && status.ptr == end ? value : 0x999999;
}

double distance(double x, double y, EarthPoint a, EarthPoint b) {
  const double dx = b.x - a.x, dy = b.y - a.y;
  const auto squared = dx * dx + dy * dy;
  const auto t = squared == 0 ? 0 : std::clamp(((x - a.x) * dx + (y - a.y) * dy) / squared, 0., 1.);
  return std::hypot(x - a.x - t * dx, y - a.y - t * dy);
}

std::vector<EarthPoint> clip_ring(std::vector<EarthPoint> ring, const EarthBox &screen) {
  for (const auto &[axis_y, minimum, edge] : {
      std::tuple{false, true, screen.left}, {false, false, screen.right},
      {true, true, screen.top}, {true, false, screen.bottom}}) {
    if (ring.empty()) break;
    const auto coord = [axis_y](EarthPoint p) { return axis_y ? p.y : p.x; };
    const auto inside = [&](EarthPoint p) { return minimum ? coord(p) >= edge : coord(p) <= edge; };
    auto previous = ring.back();
    bool previous_inside = inside(previous);
    std::vector<EarthPoint> next;
    for (const auto point : ring) {
      const bool current_inside = inside(point);
      if (previous_inside != current_inside) {
        const auto t = (edge - coord(previous)) / (coord(point) - coord(previous));
        if (axis_y) next.push_back({std::lerp(previous.x, point.x, t), edge});
        else next.push_back({edge, std::lerp(previous.y, point.y, t)});
      }
      if (current_inside) next.push_back(point);
      previous = point;
      previous_inside = current_inside;
    }
    ring = std::move(next);
  }
  return ring;
}

void trace(const Cairo::RefPtr<Cairo::Context> &cr, const std::vector<EarthPoint> &path,
           const EarthViewport &camera, int wrap, bool filled, bool safe) {
  if (path.size() < 2) return;
  const EarthBox screen{-halo, -halo, camera.width + halo, camera.height + halo};
  const auto projected = [&](EarthPoint point) { return camera.pixel(point, wrap); };
  if (!safe && filled) {
    std::vector<EarthPoint> projected_ring;
    projected_ring.reserve(path.size());
    for (const auto p : path) projected_ring.push_back(projected(p));
    const auto ring = clip_ring(std::move(projected_ring), screen);
    if (ring.size() < 3) return;
    cr->move_to(ring.front().x, ring.front().y);
    for (const auto p : ring) cr->line_to(p.x, p.y);
    cr->close_path();
    return;
  }
  if (!safe) {
    auto previous = projected(path.front());
    EarthPoint endpoint;
    bool continued = false;
    for (auto i = std::next(path.begin()); i != path.end(); ++i) {
      auto a = previous, b = projected(*i);
      previous = b;
      if (!clip_segment_to_box(a, b, screen.left, screen.top, screen.right, screen.bottom)) {
        continued = false;
        continue;
      }
      if (!continued || std::abs(a.x - endpoint.x) + std::abs(a.y - endpoint.y) > 1e-6)
        cr->move_to(a.x, a.y);
      cr->line_to(b.x, b.y);
      endpoint = b;
      continued = true;
    }
    return;
  }
  auto last = projected(path.front());
  cr->move_to(last.x, last.y);
  for (const auto vertex : path) {
    const auto p = projected(vertex);
    if (std::abs(p.x - last.x) + std::abs(p.y - last.y) < 0.32) continue;
    cr->line_to(p.x, p.y);
    last = p;
  }
  const auto end = projected(path.back());
  cr->line_to(end.x, end.y);
  if (filled) cr->close_path();
}

void draw_feature(const Cairo::RefPtr<Cairo::Context> &cr, const EarthViewport &camera,
                  const EarthFeature &item, int wrap) {
  // Clip large paths in double precision before any vertices reach Cairo.
  const auto first = camera.pixel({item.bounds.left, item.bounds.top}, wrap);
  const auto last = camera.pixel({item.bounds.right, item.bounds.bottom}, wrap);
  constexpr double safe_limit = 1000000;
  const bool safe = first.x >= -safe_limit && first.y >= -safe_limit &&
                    last.x <= safe_limit && last.y <= safe_limit;
  cr->begin_new_path();
  for (const auto &path : item.paths)
    trace(cr, path, camera, wrap, area(item.style), safe);
  switch (item.style) {
  case EarthStyle::Land:
  case EarthStyle::Lake:
    color(cr, item.style == EarthStyle::Land ? 0xfdf9f1 : 0xaad3df);
    cr->fill_preserve();
    color(cr, 0xb4a6ae);
    cr->set_line_width(0.8);
    break;
  case EarthStyle::Biome: color(cr, rgb(item.color), 0.44); cr->fill(); return;
  case EarthStyle::HydroLake: color(cr, 0x72b6d6, 0.83); cr->fill(); return;
  case EarthStyle::Ecoregion: color(cr, 0x5a615e, 0.50); cr->set_line_width(0.45); break;
  case EarthStyle::Relief: color(cr, 0x806246, 0.57); cr->set_line_width(item.value % 1000 == 0 ? 1.0 : 0.65); break;
  case EarthStyle::Depth: color(cr, 0x195c83, 0.61); cr->set_line_width(0.75); break;
  case EarthStyle::River: color(cr, 0x2483b3, 0.78); cr->set_line_width(std::min(2.2, 0.4 + item.value * 0.12)); break;
  case EarthStyle::Adm1: color(cr, 0x735695, 0.86); cr->set_line_width(1.25); break;
  case EarthStyle::Adm2: color(cr, 0x6d7381, 0.79); cr->set_line_width(0.55); break;
  default: return;
  }
  cr->stroke();
}

class Labels {
public:
  struct Label { const EarthFeature *feature; EarthBox box; };
  explicit Labels(PangoLayout *layout) : layout_(layout, &g_object_unref),
      regular_(pango_font_description_from_string("Sans 9"), &pango_font_description_free),
      bold_(pango_font_description_from_string("Sans Bold 9"), &pango_font_description_free) {
    pango_layout_set_width(layout_.get(), label_width * PANGO_SCALE);
    pango_layout_set_ellipsize(layout_.get(), PANGO_ELLIPSIZE_END);
    pango_layout_set_single_paragraph_mode(layout_.get(), true);
  }

  std::vector<Label> place(const EarthViewport &camera, const EarthFrame &frame, const EarthDisplay &display) {
    struct Candidate { const EarthFeature *feature; EarthPoint position; };
    std::vector<Candidate> candidates;
    const auto viewport = camera.bounds();
    for (int wrap = static_cast<int>(std::floor(viewport.left)); wrap <= static_cast<int>(std::floor(viewport.right)); ++wrap) {
      const EarthBox local{viewport.left - wrap, viewport.top, viewport.right - wrap, viewport.bottom};
      for (const auto &block : frame.blocks)
        for (const auto &item : *block)
          if ((item.style == EarthStyle::Country || item.style == EarthStyle::Place) &&
              item.bounds.intersects(local) && visible(item, camera.zoom, display))
            candidates.push_back({&item, camera.pixel({item.bounds.left, item.bounds.top}, wrap)});
    }
    std::ranges::stable_sort(candidates, {}, [](const auto &candidate) { return candidate.feature->value; });
    std::vector<Label> placed;
    for (const auto &[feature, p] : candidates) {
      prepare(*feature);
      int length{}, height{};
      pango_layout_get_pixel_size(layout_.get(), &length, &height);
      const EarthBox box{p.x - length / 2.0 - 2, p.y - height / 2.0,
                         p.x + length / 2.0 + 2, p.y + height / 2.0};
      if (box.left < 0 || box.top < 0 || box.right > camera.width || box.bottom > camera.height)
        continue;
      const EarthBox padded{box.left - label_gap, box.top - label_gap, box.right + label_gap, box.bottom + label_gap};
      if (std::ranges::none_of(placed, [&](const Label &other) { return other.box.intersects(padded); }))
        placed.push_back({feature, box});
    }
    return placed;
  }

  void draw(const Cairo::RefPtr<Cairo::Context> &cr, const Label &label) {
    const auto &box = label.box;
    color(cr, 0xffffff, 0.82);
    cr->rectangle(box.left, box.top, box.right - box.left, box.bottom - box.top);
    cr->fill();
    color(cr, 0x263241);
    cr->move_to(box.left + 2, box.top);
    prepare(*label.feature);
    pango_cairo_show_layout(cr->cobj(), layout_.get());
  }

private:
  void prepare(const EarthFeature &feature) {
    pango_layout_set_font_description(layout_.get(), feature.style == EarthStyle::Country ? bold_.get() : regular_.get());
    pango_layout_set_text(layout_.get(), feature.name.c_str(), -1);
  }

  std::unique_ptr<PangoLayout, decltype(&g_object_unref)> layout_;
  std::unique_ptr<PangoFontDescription, decltype(&pango_font_description_free)> regular_, bold_;
};
}

EarthBox EarthViewport::bounds(double extra) const {
  return {center.x - (width / 2 + extra) / scale, center.y - (height / 2 + extra) / scale,
          center.x + (width / 2 + extra) / scale, center.y + (height / 2 + extra) / scale};
}
EarthPoint EarthViewport::pixel(EarthPoint p, int wrap) const {
  return {(p.x + wrap - center.x) * scale + width / 2, (p.y - center.y) * scale + height / 2};
}
EarthPoint EarthViewport::world(double x, double y) const {
  return {center.x + (x - width / 2) / scale, center.y + (y - height / 2) / scale};
}
EarthViewport earth_viewport(double latitude, double longitude, double zoom, int width, int height) {
  return {earth_project(latitude, longitude), 256 * std::exp2(zoom),
          static_cast<double>(width), static_cast<double>(height), static_cast<int>(zoom)};
}

void paint_earth(const Cairo::RefPtr<Cairo::Context> &cr, const EarthViewport &camera,
                 const EarthFrame &frame, const EarthDisplay &display) {
  const auto viewport = camera.bounds(halo);
  cr->save();
  color(cr, 0xaad3df);
  cr->paint();
  cr->set_fill_rule(Cairo::Context::FillRule::EVEN_ODD);
  cr->set_line_join(Cairo::Context::LineJoin::ROUND);
  cr->set_line_cap(Cairo::Context::LineCap::ROUND);

  for (int wrap = static_cast<int>(std::floor(viewport.left)); wrap <= static_cast<int>(std::floor(viewport.right)); ++wrap) {
    const EarthBox local{viewport.left - wrap, viewport.top, viewport.right - wrap, viewport.bottom};
    std::set<std::pair<EarthStyle, std::int64_t>> hydro;
    for (const auto style : {EarthStyle::Land, EarthStyle::Lake, EarthStyle::Biome, EarthStyle::Ecoregion,
                             EarthStyle::Relief, EarthStyle::Depth, EarthStyle::HydroLake, EarthStyle::River,
                             EarthStyle::Adm1, EarthStyle::Adm2})
      for (const auto &block : frame.blocks)
        for (const auto &item : *block)
          if (item.style == style && item.bounds.intersects(local) && visible(item, camera.zoom, display) &&
              (!item.source_id || hydro.emplace(style, item.source_id).second))
            draw_feature(cr, camera, item, wrap);

  }
  Labels labels(pango_cairo_create_layout(cr->cobj()));
  for (const auto &label : labels.place(camera, frame, display)) labels.draw(cr, label);
  cr->restore();
}

const EarthFeature *pick_earth(const EarthViewport &camera, const EarthFrame &frame,
                              const EarthDisplay &display, double x, double y) {
  const auto context = std::unique_ptr<PangoContext, decltype(&g_object_unref)>(
      pango_font_map_create_context(pango_cairo_font_map_get_default()), &g_object_unref);
  Labels labels(pango_layout_new(context.get()));
  for (const auto &label : labels.place(camera, frame, display))
    if (label.box.contains({x, y}))
      return label.feature;
  auto point = camera.world(x, y);
  const auto wrap = static_cast<int>(std::floor(point.x));
  point.x -= wrap;
  const auto pad = 10 / camera.scale;
  const EarthBox nearby{point.x - pad, point.y - pad, point.x + pad, point.y + pad};
  const EarthFeature *best = nullptr, *region = nullptr;
  double nearest = 9;
  for (const auto &block : frame.blocks)
    for (const auto &item : *block) {
      if (item.name.empty() || item.paths.empty() || !item.bounds.intersects(nearby) ||
          !visible(item, camera.zoom, display))
        continue;
      bool inside = false;
      const bool is_area = area(item.style);
      for (const auto &path : item.paths) {
        if (path.size() < 2) continue;
        auto previous = camera.pixel(is_area ? path.back() : path.front(), wrap);
        for (const auto vertex : path) {
          const auto p = camera.pixel(vertex, wrap);
          if (is_area && (p.y > y) != (previous.y > y) &&
              x < p.x + (previous.x - p.x) * (y - p.y) / (previous.y - p.y)) inside = !inside;
          if (!is_area) {
            const auto gap = distance(x, y, previous, p);
            if (gap < nearest) { nearest = gap; best = &item; }
          }
          previous = p;
        }
      }
      if (inside && (!region || item.style == EarthStyle::HydroLake)) region = &item;
    }
  return best ? best : region;
}
}

#include "feature_atlas.hpp"
#include "compositor.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <numbers>
#include <set>
namespace inde::carto {
namespace {
void check(std::stop_token s) {
  if (s.stop_requested())
    throw std::runtime_error("Atlas de feições cancelado.");
}
double yof(double lat, bool merc) {
  return merc ? .5 - std::asinh(std::tan(std::clamp(lat, -85., 85.) *
                                         std::numbers::pi / 180)) /
                         (2 * std::numbers::pi)
              : .5 - lat / 360;
}
int wrap(int x, int n) { return (x % n + n) % n; }
bool closed(Kind kind) {
  return area_kind(kind);
}
std::string key_for(const Feature &f, const Region &r, const Placement &a,
                    const World &w, bool merc) {
  std::string key =
      f.geometry_id.empty() ? content_hash(f.paths) : f.geometry_id;
  key += ':' + std::to_string(static_cast<int>(f.kind)) + ':' +
         std::to_string(merc) + ':' + std::to_string(r.geographic);
  for (double n : {r.width_m, r.height_m, a.anchor.longitude, a.anchor.latitude,
                   a.heading, a.scale, w.radius_m})
    key += ':' + std::to_string(std::bit_cast<std::uint64_t>(n));
  return key;
}
std::size_t memory(const Paths &paths) {
  std::size_t bytes = paths.capacity() * sizeof(std::vector<Point>);
  for (const auto &p : paths)
    bytes += p.capacity() * sizeof(Point);
  return bytes;
}
Paths simplify(const Paths &paths, double tolerance, std::stop_token stop) {
  Paths result;
  std::size_t evaluations = 0;
  for (const auto &path : paths) {
    check(stop);
    if (path.size() < 3) {
      result.push_back(path);
      continue;
    }
    std::vector<bool> keep(path.size());
    keep.front() = keep.back() = true;
    std::vector<std::pair<std::size_t, std::size_t>> stack{
        {0, path.size() - 1}};
    while (!stack.empty()) {
      check(stop);
      auto [first, last] = stack.back();
      stack.pop_back();
      double distance = tolerance;
      std::size_t pivot = first;
      for (std::size_t i = first + 1; i < last; ++i) {
        if (++evaluations > 1000000)
          return paths;
        const double d = distance_to_segment(path[i], path[first], path[last]);
        if (d > distance) {
          distance = d;
          pivot = i;
        }
      }
      if (pivot != first) {
        keep[pivot] = true;
        stack.emplace_back(first, pivot);
        stack.emplace_back(pivot, last);
      }
    }
    std::vector<Point> reduced;
    for (std::size_t i = 0; i < path.size(); ++i)
      if (keep[i])
        reduced.push_back(path[i]);
    result.push_back(std::move(reduced));
  }
  return result;
}
bool clip_line(Point &a, Point &b, double x0, double y0, double x1, double y1) {
  const double dx = b.x - a.x, dy = b.y - a.y;
  double lo = 0, hi = 1;
  const std::array<double, 4> p{-dx, dx, -dy, dy},
      q{a.x - x0, x1 - a.x, a.y - y0, y1 - a.y};
  for (std::size_t i = 0; i < 4; ++i) {
    if (std::abs(p[i]) < 1e-18) {
      if (q[i] < 0)
        return false;
    } else {
      const double t = q[i] / p[i];
      if (p[i] < 0)
        lo = std::max(lo, t);
      else
        hi = std::min(hi, t);
      if (lo > hi)
        return false;
    }
  }
  b = {a.x + hi * dx, a.y + hi * dy};
  a = {a.x + lo * dx, a.y + lo * dy};
  return true;
}
std::vector<Point> clip_ring(std::vector<Point> ring, double x0, double y0,
                             double x1, double y1) {
  for (int side = 0; side < 4 && !ring.empty(); ++side) {
    std::vector<Point> out;
    auto inside = [&](Point p) {
      return side == 0   ? p.x >= x0
             : side == 1 ? p.x <= x1
             : side == 2 ? p.y >= y0
                         : p.y <= y1;
    };
    auto cross = [&](Point a, Point b) {
      const double edge = side == 0 ? x0 : side == 1 ? x1 : side == 2 ? y0 : y1;
      if (side < 2) {
        const double t = (edge - a.x) / (b.x - a.x);
        return Point{edge, a.y + (b.y - a.y) * t};
      }
      const double t = (edge - a.y) / (b.y - a.y);
      return Point{a.x + (b.x - a.x) * t, edge};
    };
    auto previous = ring.back();
    for (auto point : ring) {
      const bool a = inside(previous), b = inside(point);
      if (a != b)
        out.push_back(cross(previous, point));
      if (b)
        out.push_back(point);
      previous = point;
    }
    ring = std::move(out);
  }
  if (ring.size() < 3)
    ring.clear();
  return ring;
}
std::set<std::pair<int, int>> cover(const Projection &p, int &z, double scale) {
  z = std::clamp(static_cast<int>(std::floor(
                     std::log2(std::max(512., p.pixels * scale) / 512))),
                 0, 20);
  std::set<std::pair<int, int>> out;
  do {
    out.clear();
    const int n = 1 << z;
    for (auto bounds : p.bounds()) {
      const int x0 =
                    static_cast<int>(std::floor((bounds.west + 180) / 360 * n)),
                x1 = static_cast<int>(
                    std::floor(((bounds.east + 180) / 360 - 1e-12) * n));
      const int y0 = std::max(0, static_cast<int>(std::floor(
                                     yof(bounds.north, p.mercator) * n))),
                y1 = std::min(n - 1, static_cast<int>(std::floor(
                                         yof(bounds.south, p.mercator) * n)));
      for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x)
          out.emplace(wrap(x, n), y);
    }
    if (out.size() <= 64 || z == 0)
      break;
    --z;
  } while (true);
  return out;
}
void append_path(const Cairo::RefPtr<Cairo::Context> &cr,
                 const std::vector<Point> &path, bool close) {
  if (path.empty())
    return;
  cr->move_to(path[0].x, path[0].y);
  for (std::size_t i = 1; i < path.size(); ++i)
    cr->line_to(path[i].x, path[i].y);
  if (close)
    cr->close_path();
}
} // namespace
void FeatureAtlas::clear() {
  sources_.clear();
  tiles_.clear();
  source_bytes_ = tile_bytes_ = 0;
}
FeatureGeometry FeatureAtlas::prepare(const Feature &f, const Region &r,
                                      const Placement &placement,
                                      const World &w, const Projection &p,
                                      int quality, double scale,
                                      std::stop_token stop) {
  check(stop);
  if (quality < 0 || quality > 2 || !std::isfinite(scale) || scale < 1 ||
      scale > 4)
    throw std::runtime_error("Qualidade inválida no atlas de feições.");
  FeatureGeometry out;
  out.closed = closed(f.kind);
  const auto signature = key_for(f, r, placement, w, p.mercator);
  std::shared_ptr<const FeatureSource> source;
  auto found =
      std::find_if(sources_.begin(), sources_.end(),
                   [&](const auto &entry) { return entry->key == signature; });
  if (found != sources_.end()) {
    source = *found;
    sources_.splice(sources_.begin(), sources_, found);
    ++out.stats.source_hits;
  } else {
    validate(r, f);
    validate(r, placement, w);
    auto candidate = std::make_shared<FeatureSource>();
    candidate->key = signature;
    candidate->x0 = candidate->y0 = 1e20;
    candidate->x1 = candidate->y1 = -1e20;
    double reference = 0;
    bool first = true;
    for (const auto &part : f.paths) {
      check(stop);
      std::vector<Point> path;
      for (auto xy : part) {
        const auto at = to_world(xy, r, placement, w.radius_m);
        Point point{(at.longitude + 180) / 360, yof(at.latitude, p.mercator)};
        if (!path.empty()) {
          while (point.x - path.back().x > .5)
            point.x -= 1;
          while (point.x - path.back().x < -.5)
            point.x += 1;
        }
        path.push_back(point);
      }
      const double shift = first ? 0 : std::round(reference - path[0].x);
      if (first) {
        reference = path[0].x;
        first = false;
      }
      for (auto &point : path) {
        point.x += shift;
        candidate->x0 = std::min(candidate->x0, point.x);
        candidate->x1 = std::max(candidate->x1, point.x);
        candidate->y0 = std::min(candidate->y0, point.y);
        candidate->y1 = std::max(candidate->y1, point.y);
      }
      candidate->paths.push_back(std::move(path));
    }
    candidate->bytes = sizeof(FeatureSource) + candidate->key.capacity() +
                       memory(candidate->paths) + 64;
    if (candidate->bytes > source_budget)
      throw std::runtime_error("Fonte excede orçamento do atlas de feições.");
    check(stop);
    source = candidate;
    sources_.push_front(source);
    source_bytes_ += source->bytes;
    while (source_bytes_ > source_budget) {
      source_bytes_ -= sources_.back()->bytes;
      sources_.pop_back();
    }
    ++out.stats.source_misses;
  }
  const double cu = (p.camera.center.longitude + 180) / 360,
               cy = yof(p.camera.center.latitude, p.mercator),
               left = cu - p.width / (2 * p.pixels),
               right = cu + p.width / (2 * p.pixels),
               top = cy - p.height / (2 * p.pixels),
               bottom = cy + p.height / (2 * p.pixels), pad = 20 / p.pixels;
  for (std::size_t part = 0; part < source->paths.size(); ++part) {
    const auto &path = source->paths[part];
    out.stats.original_vertices += path.size();
    double x0 = 1e20, y0 = 1e20, x1 = -1e20, y1 = -1e20;
    for (auto at : path) {
      x0 = std::min(x0, at.x);
      x1 = std::max(x1, at.x);
      y0 = std::min(y0, at.y);
      y1 = std::max(y1, at.y);
    }
    if (y1 < top - pad || y0 > bottom + pad)
      continue;
    const int first = static_cast<int>(std::ceil(left - pad - x1)),
              last = static_cast<int>(std::floor(right + pad - x0));
    if (last - first > 64)
      throw std::runtime_error("Vista excessivamente larga para feições.");
    for (int copy = first; copy <= last; ++copy) {
      check(stop);
      std::vector<Point> screen;
      std::vector<std::pair<std::size_t, std::size_t>> origins;
      for (std::size_t v = 0; v < path.size(); ++v) {
        screen.push_back({p.width / 2. + (path[v].x + copy - cu) * p.pixels,
                          p.height / 2. + (path[v].y - cy) * p.pixels});
        origins.emplace_back(part, v);
      }
      out.screen_paths.push_back(std::move(screen));
      out.origins.push_back(std::move(origins));
      out.visible = true;
    }
  }
  if (!out.visible || point_kind(f.kind)) {
    out.stats.source_bytes = source_bytes_;
    out.stats.tile_bytes = tile_bytes_;
    return out;
  }
  int z = 0;
  const auto keys = cover(p, z, scale);
  const double n = std::ldexp(1., z), buffer = 8 / (n * 512);
  std::optional<Paths> lines;
  for (auto [x, y] : keys) {
    check(stop);
    AtlasKey key{z, x, y, p.mercator, quality};
    const double x0 = x / n, y0 = y / n, x1 = (x + 1) / n, y1 = (y + 1) / n;
    if (source->y1 < y0 - buffer || source->y0 > y1 + buffer)
      continue;
    const int first = static_cast<int>(std::ceil(x0 - buffer - source->x1)),
              last = static_cast<int>(std::floor(x1 + buffer - source->x0));
    if (first > last)
      continue;
    auto hit =
        std::find_if(tiles_.begin(), tiles_.end(), [&](const auto &entry) {
          return entry->source == source && entry->key == key;
        });
    std::shared_ptr<const FeatureTile> tile;
    if (hit != tiles_.end()) {
      tile = *hit;
      tiles_.splice(tiles_.begin(), tiles_, hit);
      ++out.stats.tile_hits;
    } else {
      auto candidate = std::make_shared<FeatureTile>();
      candidate->key = key;
      candidate->source = source;
      if (!lines)
        lines = out.closed ? source->paths
                           : simplify(source->paths,
                                      (quality == 0   ? .85
                                       : quality == 1 ? .35
                                                      : .15) /
                                          (n * 512),
                                      stop);
      for (int copy = first; copy <= last; ++copy) {
        for (std::size_t part = 0; part < source->paths.size(); ++part) {
          check(stop);
          if (out.closed) {
            auto ring = source->paths[part];
            for (auto &at : ring)
              at.x += copy;
            ring = clip_ring(std::move(ring), x0 - buffer, y0 - buffer,
                             x1 + buffer, y1 + buffer);
            if (!ring.empty())
              candidate->fills.push_back(std::move(ring));
          }
          auto line = (*lines)[part];
          for (auto &at : line)
            at.x += copy;
          if (out.closed && line.front() != line.back())
            line.push_back(line.front());
          double length = 0, offset = 0;
          std::vector<Point> run;
          auto flush = [&] {
            if (run.size() > 1) {
              candidate->strokes.push_back(std::move(run));
              candidate->offsets.push_back(offset);
            }
            run.clear();
          };
          for (std::size_t i = 1; i < line.size(); ++i) {
            auto a = line[i - 1], b = line[i];
            const double segment = std::hypot(b.x - a.x, b.y - a.y);
            if (clip_line(a, b, x0 - buffer, y0 - buffer, x1 + buffer,
                          y1 + buffer)) {
              if (!run.empty() &&
                  std::hypot(run.back().x - a.x, run.back().y - a.y) > 1e-12)
                flush();
              if (run.empty()) {
                run.push_back(a);
                offset = length +
                         std::hypot(a.x - line[i - 1].x, a.y - line[i - 1].y);
              }
              run.push_back(b);
            } else
              flush();
            length += segment;
          }
          flush();
        }
      }
      for (const auto &path : candidate->fills)
        candidate->vertices += path.size();
      for (const auto &path : candidate->strokes)
        candidate->vertices += path.size();
      candidate->bytes = sizeof(FeatureTile) + memory(candidate->fills) +
                         memory(candidate->strokes) +
                         candidate->offsets.capacity() * sizeof(double) +
                         source->bytes + 64;
      if (candidate->bytes > 8 * 1024 * 1024)
        throw std::runtime_error("Bloco de feição excede 8 MiB.");
      check(stop);
      tile = candidate;
      tiles_.push_front(tile);
      tile_bytes_ += tile->bytes;
      while (tile_bytes_ > tile_budget) {
        tile_bytes_ -= tiles_.back()->bytes;
        tiles_.pop_back();
      }
      ++out.stats.tile_misses;
    }
    out.tiles.push_back(tile);
    out.stats.draw_vertices += tile->vertices;
  }
  out.stats.source_bytes = source_bytes_;
  out.stats.tile_bytes = tile_bytes_;
  return out;
}
void paint_feature_tiles(
    const Cairo::RefPtr<Cairo::Context> &cr,
    const std::vector<std::shared_ptr<const FeatureTile>> &tiles, Kind kind,
    const Projection &p, std::stop_token stop) {
  const double cu = (p.camera.center.longitude + 180) / 360,
               cy = yof(p.camera.center.latitude, p.mercator);
  for (const auto &tile : tiles) {
    check(stop);
    const double n = std::ldexp(1., tile->key.z), u = tile->key.x / n,
                 v = tile->key.y / n, size = 1 / n;
    const int first = static_cast<int>(
                  std::ceil(cu - p.width / (2 * p.pixels) - u - size)),
              last = static_cast<int>(
                  std::floor(cu + p.width / (2 * p.pixels) - u));
    for (int copy = first; copy <= last; ++copy) {
      check(stop);
      cr->save();
      cr->set_antialias(Cairo::ANTIALIAS_NONE);
      const double tx = p.width / 2. + (copy - cu) * p.pixels,
                   ty = p.height / 2. - cy * p.pixels;
      cr->rectangle(tx + u * p.pixels, ty + v * p.pixels, size * p.pixels,
                    size * p.pixels);
      cr->clip();
      cairo_set_antialias(cr->cobj(), CAIRO_ANTIALIAS_BEST);
      cr->set_line_cap(Cairo::Context::LineCap::ROUND);
      cr->set_line_join(Cairo::Context::LineJoin::ROUND);
      if (!tile->fills.empty()) {
        cr->begin_new_path();
        cr->save();
        cr->translate(tx, ty);
        cr->scale(p.pixels, p.pixels);
        for (const auto &path : tile->fills)
          append_path(cr, path, true);
        cr->restore();
        cr->set_fill_rule(Cairo::Context::FillRule::EVEN_ODD);
        if (kind == Kind::Land)
          cr->set_source_rgb(.96, .94, .87);
        else if (kind == Kind::Lake)
          cr->set_source_rgba(.30,.62,.76,.8);
        else if (kind == Kind::Biome)
          cr->set_source_rgba(.40,.68,.32,.45);
        else if (kind == Kind::Ridge)
          cr->set_source_rgba(.45, .32, .20, .28);
        else
          cr->set_source_rgba(.66, .44, .2, .14);
        cr->fill();
      }
      if (kind == Kind::Land) {
        cr->set_source_rgba(.4, .4, .35, .6);
        cr->set_line_width(.8);
      } else if (kind == Kind::Ridge) {
        cr->set_source_rgb(.43, .32, .22);
        cr->set_line_width(1.2);
      } else if (kind == Kind::Territory) {
        cr->set_source_rgb(.65, .35, .12);
        cr->set_line_width(1.4);
      } else if (kind == Kind::Lake || kind == Kind::Biome || kind == Kind::Ecoregion ||
                 kind == Kind::Contour || kind == Kind::DepthContour) {
        if (kind == Kind::Biome || kind == Kind::Ecoregion) cr->set_source_rgba(.25,.45,.20,.7);
        else if (kind == Kind::Contour) cr->set_source_rgba(.48,.36,.22,.7);
        else cr->set_source_rgba(.20,.43,.63,.7);
        cr->set_line_width(.9);
      } else if (kind == Kind::River) {
        cr->set_source_rgb(.12, .43, .65);
        cr->set_line_width(2.6);
      } else if (kind == Kind::Road) {
        cr->set_source_rgb(.55, .32, .18);
        cr->set_line_width(2);
      } else {
        cr->set_source_rgba(.40, .24, .57, .9);
        cr->set_line_width(1.4);
      }
      for (std::size_t i = 0; i < tile->strokes.size(); ++i) {
        if (kind == Kind::Territory)
          cr->set_dash(std::vector<double>{6, 4},
                       std::fmod(tile->offsets[i] * p.pixels, 10.));
        else
          cr->unset_dash();
        cr->begin_new_path();
        cr->save();
        cr->translate(tx, ty);
        cr->scale(p.pixels, p.pixels);
        append_path(cr, tile->strokes[i], false);
        cr->restore();
        cr->stroke();
      }
      cr->restore();
    }
  }
}
} // namespace inde::carto

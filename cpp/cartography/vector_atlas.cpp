#include "vector_atlas.hpp"
#include "compositor.hpp"
#include "geometry_clip.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cairomm/surface.h>
#include <cmath>
#include <mutex>
#include <map>
#include <numbers>
#include <set>
namespace inde::carto {
namespace {
constexpr double pi = std::numbers::pi;
void check(std::stop_token stop) {
  if (stop.stop_requested())
    throw std::runtime_error("Preparação vetorial cancelada.");
}
double y_of(double latitude, bool merc) {
  return merc ? .5 - std::asinh(
                         std::tan(std::clamp(latitude, -85., 85.) * pi / 180)) /
                         (2 * pi)
              : (90 - latitude) / 360 + .25;
}
double lat_of(double y, bool merc) {
  return merc ? std::atan(std::sinh(pi * (1 - 2 * y))) * 180 / pi
              : 180 - y * 360;
}
Point world(Coordinate p, bool merc) {
  return {(p.longitude + 180) / 360, y_of(p.latitude, merc)};
}
std::uint64_t mix(std::uint64_t h, std::uint64_t x) {
  return (h ^ x) * 1099511628211ULL;
}
int wrap(int x, int n) { return (x % n + n) % n; }
std::array<double, 3> rgb(std::uint32_t colour) {
  return {((colour >> 16) & 255) / 255., ((colour >> 8) & 255) / 255.,
          (colour & 255) / 255.};
}
std::array<double, 3> ground(const Ecology &e, int id, bool landscape) {
  if (!landscape)
    return rgb(biome_colour(e, id));
  const auto a = biome_appearance(e, id);
  auto g = rgb(a.ground);
  const auto v = rgb(a.vegetation);
  for (std::size_t c = 0; c < 3; ++c)
    g[c] += (v[c] - g[c]) * a.density * .52;
  return g;
}
void colour(const Cairo::RefPtr<Cairo::Context> &cr,
            const std::array<double, 3> &c) {
  cr->set_source_rgb(c[0], c[1], c[2]);
}
struct Range {
  int x0{}, x1{}, y0{}, y1{};
};
Range range(AtlasKey k, int w, int h) {
  const double n = std::ldexp(1., k.z);
  return {std::clamp(static_cast<int>(std::floor(k.x / n * w)) - 1, 0, w - 1),
          std::clamp(static_cast<int>(std::ceil((k.x + 1) / n * w)) + 1, 1, w),
          std::clamp(static_cast<int>(std::floor(
                         (90 - lat_of(k.y / n, k.mercator)) / 180 * h)) -
                         1,
                     0, h - 1),
          std::clamp(static_cast<int>(std::ceil(
                         (90 - lat_of((k.y + 1) / n, k.mercator)) / 180 * h)) +
                         1,
                     1, h)};
}
std::uint32_t symbol_hash(int x, int y) {
  auto h = static_cast<std::uint32_t>(x) * 0x9e3779b9U ^
           static_cast<std::uint32_t>(y) * 0x85ebca6bU;
  h ^= h >> 16;
  h *= 0x7feb352dU;
  return h ^ (h >> 15);
}
} // namespace
void VectorAtlas::clear() {
  water_.reset();
  water_key_.clear();
  sources_.clear();
  bins_.clear();
  broad_.clear();
  fallback_lakes_.clear();
  cache_.clear();
  bytes_ = 0;
  source_bytes_ = 0;
}
void VectorAtlas::index_water(std::shared_ptr<const Hydrology> water, bool merc,
                              std::stop_token stop) {
  if (water_ == water && mercator_ == merc)
    return;
  std::string signature;
  if (water) {
    std::uint64_t geometry = 1469598103934665603ULL;
    for (const auto &reach : water->reaches) {
      check(stop);
      geometry = mix(geometry, reach.id);
      geometry = mix(geometry, reach.order);
      geometry = mix(geometry, std::bit_cast<std::uint64_t>(reach.flow_m3s));
      geometry =
          mix(geometry, std::bit_cast<std::uint64_t>(reach.dry_flow_m3s));
      for (auto cell : reach.cells)
        geometry = mix(geometry, cell);
    }
    signature =
        water->world_id + ":" + water->planet_id + ":" + water->terrain_sha +
        ":" +
        (water->data_sha.empty() ? hydrology_hash(*water) : water->data_sha) +
        ":" + std::to_string(geometry);
  }
  if (water_key_ == signature && mercator_ == merc) {
    water_ = std::move(water);
    return;
  }
  std::vector<Source> sources;
  std::vector<std::vector<std::size_t>> bins(1024);
  std::vector<std::size_t> broad;
  std::size_t source_bytes = 1024 * sizeof(std::vector<std::size_t>);
  if (!water) {
    water_.reset();
    mercator_ = merc;
    water_key_ = signature;
    ++water_generation_;
    sources_.clear();
    bins_ = std::move(bins);
    broad_.clear();
    fallback_lakes_.clear();
    source_bytes_ = source_bytes;
    return;
  }
  for (const auto &reach : water->reaches) {
    check(stop);
    Source source;
    source.id = reach.id;
    source.order = reach.order;
    source.flow = reach.flow_m3s;
    source.dry = reach.dry_flow_m3s;
    std::vector<Point> part;
    std::vector<double> flows;
    Point last_lake{};
    bool has_last_lake = false;
    double last_flow = 0;
    auto flush = [&] {
      if (part.size() > 1) {
        source.paths.push_back(std::move(part));
        source.flows.push_back(std::move(flows));
      }
      part.clear();flows.clear();
    };
    auto midpoint = [merc](Point a, Point b) {
      double delta = b.x - a.x;
      if (delta > .5)
        delta -= 1;
      if (delta < -.5)
        delta += 1;
      double u = a.x + delta * .5;
      u -= std::floor(u);
      return Point{u, y_of((lat_of(a.y, merc) + lat_of(b.y, merc)) * .5, merc)};
    };
    auto append = [&](Point p, double flow) {
      if (!part.empty() && std::abs(p.x - part.back().x) > .5) {
        const auto previous = part.back();
        const double shifted = p.x + (p.x < previous.x ? 1 : -1),
                     edge = p.x < previous.x ? 1 : 0;
        const double y = previous.y + (p.y - previous.y) * (edge - previous.x) /
                                          (shifted - previous.x);
        const double t=(edge-previous.x)/(shifted-previous.x);
        const double seam_flow=flows.back()+(flow-flows.back())*t;
        part.push_back({edge, y});flows.push_back(seam_flow);
        flush();
        part.push_back({1 - edge, y});flows.push_back(seam_flow);
      }
      part.push_back(p);flows.push_back(flow);
    };
    for (auto cell : reach.cells) {
      if (cell >= water->cells.size())
        throw std::runtime_error("Índice hidrográfico fora da grade.");
      auto p = world(hydro_coordinate(*water, cell), merc);
      if (water->cells[cell].lake) {
        if (!part.empty()) {
          append(midpoint(part.back(), p), (flows.back()+water->cells[cell].flow_m3s)*.5);
          flush();
        }
        last_lake = p;has_last_lake = true;last_flow=water->cells[cell].flow_m3s;
        continue;
      }
      if (part.empty() && has_last_lake) {
        part.push_back(midpoint(p, last_lake));flows.push_back((water->cells[cell].flow_m3s+last_flow)*.5);
      }
      has_last_lake = false;
      append(p,water->cells[cell].flow_m3s);
    }
    flush();
    if (source.paths.empty())
      continue;
    source.x0 = source.y0 = 1;
    source.x1 = source.y1 = 0;
    for (const auto &path : source.paths)
      for (auto p : path) {
        source.x0 = std::min(source.x0, p.x);
        source.x1 = std::max(source.x1, p.x);
        source.y0 = std::min(source.y0, p.y);
        source.y1 = std::max(source.y1, p.y);
      }
    for (const auto &path : source.paths)
      source_bytes +=
          path.capacity() * sizeof(Point);
    for(const auto &profile:source.flows)source_bytes+=profile.capacity()*sizeof(double);
    source_bytes+=source.paths.capacity()*sizeof(std::vector<Point>)+source.flows.capacity()*sizeof(std::vector<double>);
    source_bytes += sizeof(Source) * 2;
    if (source_bytes > 32 * 1024 * 1024)
      throw std::runtime_error("Índice vetorial excede 32 MiB.");
    const auto index = sources.size();
    sources.push_back(std::move(source));
    const auto &s = sources.back();
    const int x0 = std::clamp(static_cast<int>(s.x0 * 32), 0, 31),
              x1 = std::clamp(static_cast<int>(s.x1 * 32), 0, 31),
              y0 = std::clamp(static_cast<int>(s.y0 * 32), 0, 31),
              y1 = std::clamp(static_cast<int>(s.y1 * 32), 0, 31);
    if ((x1 - x0 + 1) * (y1 - y0 + 1) > 64)
      broad.push_back(index);
    else
      for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) {
          bins[static_cast<std::size_t>(y) * 32 + x].push_back(index);
          source_bytes += 2 * sizeof(std::size_t);
        }
    if (source_bytes > 32 * 1024 * 1024)
      throw std::runtime_error("Índice vetorial excede 32 MiB.");
  }
  const auto shapes = water_shapes(*water, merc, stop);
  auto add_shape = [&](Source source, std::size_t memory) {
    source_bytes += sizeof(Source) * 2 + memory;
    if (source_bytes > 32 * 1024 * 1024)
      throw std::runtime_error("Índice de água excede 32 MiB.");
    const auto index = sources.size();
    sources.push_back(std::move(source));
    const auto &s = sources.back();
    const int first = static_cast<int>(std::ceil(-s.x1)),
              last = static_cast<int>(std::floor(1 - s.x0));
    for (int copy = first; copy <= last; ++copy) {
      const int x0 = std::clamp(static_cast<int>((s.x0 + copy) * 32), 0, 31),
                x1 = std::clamp(static_cast<int>((s.x1 + copy) * 32), 0, 31),
                y0 = std::clamp(static_cast<int>(s.y0 * 32), 0, 31),
                y1 = std::clamp(static_cast<int>(s.y1 * 32), 0, 31);
      if ((x1 - x0 + 1) * (y1 - y0 + 1) > 64)
        broad.push_back(index);
      else
        for (int y = y0; y <= y1; ++y)
          for (int x = x0; x <= x1; ++x) {
            bins[static_cast<std::size_t>(y) * 32 + x].push_back(index);
            source_bytes += 2 * sizeof(std::size_t);
          }
    }
  };
  for (auto shape : shapes.lakes) {
    check(stop);
    Source s;
    s.lake = shape;
    s.x0 = shape->x0;
    s.y0 = shape->y0;
    s.x1 = shape->x1;
    s.y1 = shape->y1;
    add_shape(std::move(s), shape->bytes);
  }
  for (auto shape : shapes.divides) {
    check(stop);
    Source s;
    s.divide = shape;
    s.x0 = shape->x0;
    s.y0 = shape->y0;
    s.x1 = shape->x1;
    s.y1 = shape->y1;
    add_shape(std::move(s), shape->bytes);
  }
  if (source_bytes > 32 * 1024 * 1024)
    throw std::runtime_error("Índice de água excede 32 MiB.");
  fallback_lakes_ = shapes.fallback_lakes;
  water_ = std::move(water);
  water_key_ = signature;
  mercator_ = merc;
  ++water_generation_;
  sources_ = std::move(sources);
  bins_ = std::move(bins);
  broad_ = std::move(broad);
  source_bytes_ = source_bytes;
}
AtlasFrame VectorAtlas::prepare(const Projection &p,
                                std::shared_ptr<const Ecology> eco,
                                std::shared_ptr<const Hydrology> water,
                                int quality, double device_scale,
                                std::stop_token stop) {
  const auto started = std::chrono::steady_clock::now();
  if (eco &&
      (eco->width < 128 || eco->width > 1024 || eco->height != eco->width / 2))
    throw std::runtime_error("Grade ecológica vetorial inválida.");
  if (water && (water->width < 128 || water->width > 1024 ||
                water->height != water->width / 2 ||
                water->cells.size() !=
                    static_cast<std::size_t>(water->width) * water->height))
    throw std::runtime_error("Grade hidrográfica vetorial inválida.");
  if (quality < 0 || quality > 2 || !std::isfinite(device_scale) ||
      device_scale < 1 || device_scale > 4)
    throw std::runtime_error("Qualidade vetorial inválida.");
  if (eco && !eco->protected_cells.empty() &&
      eco->protected_cells.size() != eco->cells.size())
    throw std::runtime_error("Proteção ecológica incompatível com a grade.");
  if (eco && water &&
      (eco->width != water->width || eco->height != water->height))
    throw std::runtime_error("Grades vetoriais incompatíveis.");
  if (eco &&
      eco->cells.size() != static_cast<std::size_t>(eco->width) * eco->height)
    throw std::runtime_error("Ecologia vetorial sem cobertura.");
  index_water(water, p.mercator, stop);
  int z = std::clamp(static_cast<int>(std::floor(std::log2(
                         std::max(512., p.pixels * device_scale) / 512))),
                     0, 20);
  std::set<std::pair<int, int>> visible;
  auto keys = [&](int level, int pad) {
    std::set<std::pair<int, int>> result;
    const int n = 1 << level;
    for (auto b : p.bounds()) {
      const int x0 = static_cast<int>(std::floor((b.west + 180) / 360 * n)) -
                     pad,
                x1 = static_cast<int>(
                         std::floor(((b.east + 180) / 360 - 1e-12) * n)) +
                     pad;
      const int y0 = std::max(0, static_cast<int>(std::floor(
                                     y_of(b.north, p.mercator) * n)) -
                                     pad),
                y1 = std::min(n - 1, static_cast<int>(std::floor(
                                         y_of(b.south, p.mercator) * n)) +
                                         pad);
      for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x)
          result.emplace(wrap(x, n), y);
    }
    return result;
  };
  do {
    visible = keys(z, 0);
    if (visible.size() <= 64 || z == 0)
      break;
    --z;
  } while (true);
  auto all = keys(z, 1);
  if (all.size() > 128)
    all = visible;
  AtlasFrame frame;
  // Request-scoped shared LOD; no additional persistent cache.
  std::map<std::size_t,std::vector<RiverProfile>> river_lods;
  std::size_t lod_bytes=0;
  constexpr std::size_t lod_budget=8*1024*1024;
  for (auto [tx, ty] : all) {
    check(stop);
    AtlasKey key{z, tx, ty, p.mercator, quality};
    const double n = std::ldexp(1., z), x0 = tx / n, x1 = (tx + 1) / n,
                 y0 = ty / n, y1 = (ty + 1) / n;
    const int w = eco     ? eco->width
                  : water ? water->width
                          : 128,
              h = eco     ? eco->height
                  : water ? water->height
                          : 64;
    const auto r = range(key, w, h);
    std::uint64_t fingerprint = 1469598103934665603ULL;
    fingerprint = mix(fingerprint, water_generation_);
    fingerprint = mix(fingerprint, eco ? 1 : 0);
    fingerprint = mix(fingerprint, static_cast<std::uint64_t>(w));
    fingerprint = mix(fingerprint, static_cast<std::uint64_t>(h));
    if (eco)
      for (int y = r.y0; y < r.y1; ++y) {
        auto hash_cell = [&](int x) {
          const auto i = static_cast<std::size_t>(y) * w + x;
          const auto &c = eco->cells[i];
          fingerprint = mix(fingerprint, c.biome);
          fingerprint = mix(
              fingerprint,
              (c.region != eco->cells[static_cast<std::size_t>(y) * w +
                                      wrap(x + 1, w)]
                               .region
                   ? 1ULL
                   : 0ULL) |
                  (y + 1 < h && c.region != eco->cells[i + w].region ? 2ULL
                                                                     : 0ULL));
          fingerprint =
              mix(fingerprint,
                  eco->protected_cells.empty() ? 0 : eco->protected_cells[i]);
        };
        for (int x = r.x0; x < r.x1; ++x)
          hash_cell(x);
        if (r.x0 == 0)
          hash_cell(w - 1);
        if (r.x1 == w)
          hash_cell(0);
      }
    auto found =
        std::find_if(cache_.begin(), cache_.end(), [&](const auto &tile) {
          return tile->key == key && tile->fingerprint == fingerprint;
        });
    std::shared_ptr<const AtlasTile> result;
    if (found != cache_.end()) {
      result = *found;
      cache_.splice(cache_.begin(), cache_, found);
      if (visible.contains({tx, ty}))
        ++frame.stats.hits;
    } else {
      auto tile = std::make_shared<AtlasTile>();
      tile->key = key;
      tile->fingerprint = fingerprint;
      for (int y = r.y0; y < r.y1; ++y) {
        check(stop);
        const double top = y_of(90 - y * 180. / h, p.mercator),
                     bottom = y_of(90 - (y + 1) * 180. / h, p.mercator);
        for (int x = r.x0; x < r.x1;) {
          const auto i = static_cast<std::size_t>(y) * w + x;
          const auto biome = eco ? eco->cells[i].biome : 0;
          const auto lake = water ? water->cells[i].lake : 0;
          int end = x + 1;
          while (end < r.x1 &&
                 (eco ? eco->cells[static_cast<std::size_t>(y) * w + end].biome
                      : 0) == biome &&
                 (water
                      ? water->cells[static_cast<std::size_t>(y) * w + end].lake
                      : 0) == lake)
            ++end;
          if (biome || lake)
            tile->faces.push_back({x / static_cast<double>(w), top,
                                   end / static_cast<double>(w), bottom,
                                   static_cast<std::uint8_t>(biome), lake});
          x = end;
        }
        if (eco && r.x0 == 0 && r.x1 < w) {
          const auto aidx = static_cast<std::size_t>(y) * w + w - 1,
                     bidx = static_cast<std::size_t>(y) * w;
          const auto &a = eco->cells[aidx], &b = eco->cells[bidx];
          if (a.biome && b.biome &&
              (a.biome != b.biome || a.region != b.region))
            tile->edges.push_back(
                {{0, top},
                 {0, bottom},
                 a.biome,
                 b.biome,
                 !eco->protected_cells.empty() &&
                     (eco->protected_cells[aidx] || eco->protected_cells[bidx]),
                 a.region != b.region,
                 .5 / w});
        }
        auto wrapped_face = [&](int column, double left) {
          const auto i = static_cast<std::size_t>(y) * w + column;
          const auto biome = eco ? eco->cells[i].biome : 0;
          const auto lake = water ? water->cells[i].lake : 0;
          if (biome || lake)
            tile->faces.push_back({left, top, left + 1. / w, bottom,
                                   static_cast<std::uint8_t>(biome), lake});
        };
        if (r.x0 == 0)
          wrapped_face(w - 1, -1. / w);
        if (r.x1 == w)
          wrapped_face(0, 1);
        if (eco)
          for (int x = r.x0; x < r.x1; ++x) {
            const auto i = static_cast<std::size_t>(y) * w + x;
            const auto &a = eco->cells[i];
            auto edge = [&](int nx, int ny, Point start, Point end,
                            double half) {
              const auto j = static_cast<std::size_t>(ny) * w + nx;
              const auto &b = eco->cells[j];
              if (!a.biome || !b.biome ||
                  (a.biome == b.biome && a.region == b.region))
                return;
              tile->edges.push_back(
                  {start, end, a.biome, b.biome,
                   !eco->protected_cells.empty() &&
                       (eco->protected_cells[i] || eco->protected_cells[j]),
                   a.region != b.region, half});
            };
            const double left = x / static_cast<double>(w),
                         right = (x + 1.) / w;
            edge(wrap(x + 1, w), y, {right, top}, {right, bottom}, .5 / w);
            if (x == w - 1 && r.x0 == 0)
              edge(0, y, {0, top}, {0, bottom}, .5 / w);
            if (y + 1 < h)
              edge(x, y + 1, {left, bottom}, {right, bottom},
                   (bottom - top) * .5);
          }
      }
      if (water) {
        std::set<std::size_t> candidates(broad_.begin(), broad_.end());
        const int bx0 = std::clamp(static_cast<int>(x0 * 32), 0, 31),
                  bx1 = std::clamp(static_cast<int>(x1 * 32), 0, 31),
                  by0 = std::clamp(static_cast<int>(y0 * 32), 0, 31),
                  by1 = std::clamp(static_cast<int>(y1 * 32), 0, 31);
        for (int y = by0; y <= by1; ++y)
          for (int x = bx0; x <= bx1; ++x)
            candidates.insert(
                bins_[static_cast<std::size_t>(y) * 32 + x].begin(),
                bins_[static_cast<std::size_t>(y) * 32 + x].end());
        const int order = z == 0 ? 4 : z == 1 ? 3 : z == 2 ? 2 : 1;
        const double pad = 8. / (n * 512), tolerance = (quality == 0   ? .85
                                                        : quality == 1 ? .35
                                                                       : .15) /
                                                       (n * 512);
        for (auto index : candidates) {
          check(stop);
          const auto &s = sources_[index];
          if (s.lake || s.divide) {
            if (s.y1 < y0 - pad || s.y0 > y1 + pad)
              continue;
            const int first = static_cast<int>(std::ceil(x0 - pad - s.x1)),
                      last = static_cast<int>(std::floor(x1 + pad - s.x0));
            for (int shift = first; shift <= last; ++shift) {
              if (s.lake)
                tile->lakes.push_back({s.lake, static_cast<double>(shift)});
              else if (quality > 0 ||
                       s.divide->area_km2 >= water->options.stream_area_km2 * 2)
                tile->divides.push_back({s.divide, static_cast<double>(shift)});
            }
            continue;
          }
          if (s.order < order || s.x1 < x0 - pad || s.x0 > x1 + pad ||
              s.y1 < y0 - pad || s.y0 > y1 + pad)
            continue;
          AtlasRiver river;
          river.id = s.id;
          river.order = s.order;
          river.flow = s.flow;
          river.dry = s.dry;
          auto cached=river_lods.find(index);
          std::vector<RiverProfile> temporary;
          const std::vector<RiverProfile> *profiles{};
          if(cached!=river_lods.end()) {profiles=&cached->second;++frame.stats.river_lod_reuses;}
          else {
            std::size_t memory=sizeof(std::vector<RiverProfile>)+128;
            temporary.reserve(s.paths.size());
            for(std::size_t i=0;i<s.paths.size();++i) {
              temporary.push_back(river_profile(s.paths[i],s.flows[i],tolerance,stop));memory+=temporary.back().bytes();
            }
            ++frame.stats.river_lod_builds;
            if(memory+lod_bytes<=lod_budget) {
              lod_bytes+=memory;profiles=&river_lods.emplace(index,std::move(temporary)).first->second;
            } else profiles=&temporary;
          }
          for (const auto &profile : *profiles) {
            const auto &path=profile.points;
            std::vector<Point> part;
            std::vector<double> part_flows;
            double length = 0, start_offset = 0;
            auto flush = [&] {
              if (part.size() > 1) {
                river.paths.push_back(std::move(part));
                river.flows.push_back(std::move(part_flows));
                river.offsets.push_back(start_offset);
              }
              part.clear();part_flows.clear();
            };
            for (std::size_t i = 1; i < path.size(); ++i) {
              auto a = path[i - 1], b = path[i];
              const double segment = std::hypot(b.x - a.x, b.y - a.y);
              if (clip_segment_to_box(a, b, x0 - pad, y0 - pad, x1 + pad, y1 + pad)) {
                if (!part.empty() && std::hypot(part.back().x - a.x,
                                                part.back().y - a.y) > 1e-12)
                  flush();
                auto flow_at=[&](Point point) {
                  const double t=segment>1e-18 ? std::clamp(std::hypot(point.x-path[i-1].x,point.y-path[i-1].y)/segment,0.,1.) : 0.;
                  return profile.flows[i-1]+(profile.flows[i]-profile.flows[i-1])*t;
                };
                if (part.empty()) {
                  part.push_back(a);part_flows.push_back(flow_at(a));
                  start_offset = length + std::hypot(a.x - path[i - 1].x,
                                                     a.y - path[i - 1].y);
                }
                part.push_back(b);part_flows.push_back(flow_at(b));
              } else
                flush();
              length += segment;
            }
            flush();
          }
          if (!river.paths.empty())
            tile->rivers.push_back(std::move(river));
        }
      }
      if (water)
        for (const auto &face : tile->faces)
          if (face.lake && face.lake < fallback_lakes_.size() &&
              fallback_lakes_[face.lake] &&
              std::find(tile->fallback_lakes.begin(),
                        tile->fallback_lakes.end(),
                        face.lake) == tile->fallback_lakes.end())
            tile->fallback_lakes.push_back(face.lake);
      tile->bytes = sizeof(AtlasTile) + 64 +
                    tile->faces.capacity() * sizeof(AtlasFace) +
                    tile->edges.capacity() * sizeof(AtlasEdge) +
                    tile->rivers.capacity() * sizeof(AtlasRiver);
      tile->bytes += tile->lakes.capacity() * sizeof(AtlasLakeInstance) +
                     tile->divides.capacity() * sizeof(AtlasDivideInstance) +
                     tile->fallback_lakes.capacity() * sizeof(std::uint32_t);
      for (const auto &lake : tile->lakes)
        tile->bytes += lake.shape->bytes;
      for (const auto &divide : tile->divides)
        tile->bytes += divide.shape->bytes;
      for (const auto &river : tile->rivers) {
        tile->bytes += river.flows.capacity()*sizeof(std::vector<double>);
        for(const auto &flows:river.flows)tile->bytes+=flows.capacity()*sizeof(double);
        tile->bytes += river.offsets.capacity() * sizeof(double) +
                       river.paths.capacity() * sizeof(std::vector<Point>);
        for (const auto &path : river.paths) {
          tile->vertices += path.size();
          tile->bytes += path.capacity() * sizeof(Point);
        }
      }
      if (tile->bytes > 8 * 1024 * 1024)
        throw std::runtime_error(
            "Bloco vetorial excede 8 MiB; reduza o detalhe da vista.");
      result = tile;
      cache_.push_front(result);
      bytes_ += tile->bytes;
      while (bytes_ > cache_budget || cache_.size() > 128) {
        bytes_ -= cache_.back()->bytes;
        cache_.pop_back();
      }
      if (visible.contains({tx, ty}))
        ++frame.stats.misses;
      else
        ++frame.stats.prefetched;
    }
    if (visible.contains({tx, ty})) {
      frame.tiles.push_back(result);
      frame.stats.vertices += result->vertices;
      frame.stats.faces += result->faces.size();
      for (const auto &lake : result->lakes)
        frame.stats.lake_rings += lake.shape->rings.size();
      frame.stats.basin_lines += result->divides.size();
      for (const auto &river : result->rivers)
        frame.stats.water_paths += river.paths.size();
    }
  }
  frame.stats.bytes = bytes_;
  frame.stats.source_bytes = source_bytes_;
  frame.stats.river_lod_bytes = lod_bytes;
  frame.stats.prepare_ms = std::chrono::duration<double, std::milli>(
                               std::chrono::steady_clock::now() - started)
                               .count();
  return frame;
}
namespace {
void transform(const Cairo::RefPtr<Cairo::Context> &cr, const Projection &p,
               AtlasKey k) {
  const double n = std::ldexp(1., k.z), u = k.x / n,
               cu = (p.camera.center.longitude + 180) / 360;
  double delta = u + .5 / n - cu;
  if (delta < -.5)
    delta += 1;
  if (delta > .5)
    delta -= 1;
  delta -= .5 / n;
  cr->translate(p.width / 2. + delta * p.pixels - u * p.pixels,
                p.height / 2. -
                    y_of(p.camera.center.latitude, p.mercator) * p.pixels);
  cr->scale(p.pixels, p.pixels);
}
void symbols(const Cairo::RefPtr<Cairo::Context> &cr, const Projection &p,
             const AtlasTile &tile, const Ecology &eco, const Hydrology *water,
             int filter) {
  const double n = std::ldexp(1., tile.key.z), x0 = tile.key.x / n,
               x1 = (tile.key.x + 1) / n, y0 = tile.key.y / n,
               y1 = (tile.key.y + 1) / n;
  std::set<int> biomes;
  for (const auto &face : tile.faces)
    if (face.biome && (!filter || face.biome == filter))
      biomes.insert(face.biome);
  std::size_t drawn = 0;
  for (int id : biomes) {
    const auto a = biome_appearance(eco, id);
    if (a.density <= 0)
      continue;
    const int nx = std::clamp(static_cast<int>(std::round(
                                  2 * pi * eco.radius_m / (1000 * a.scale_km))),
                              4, 1000000),
              ny = std::max(2, nx / 2);
    const double visible = std::clamp((p.pixels / nx - 4) / 10., 0., 1.);
    if (visible < .02)
      continue;
    const int firstx = static_cast<int>(std::floor(x0 * nx)) - 1,
              lastx = static_cast<int>(std::ceil(x1 * nx)) + 1;
    const int firsty =
                  std::max(0, static_cast<int>(std::floor(
                                  (90 - lat_of(y0, p.mercator)) / 180 * ny)) -
                                  1),
              lasty = std::min(ny - 1,
                               static_cast<int>(std::ceil(
                                   (90 - lat_of(y1, p.mercator)) / 180 * ny)) +
                                   1);
    auto col = rgb(a.vegetation);
    for (auto &v : col)
      v = std::clamp(v - .025, 0., 1.);
    cr->set_source_rgba(col[0], col[1], col[2], visible * .8);
    for (int y = firsty; y <= lasty; ++y)
      for (int x = firstx; x <= lastx; ++x) {
        const auto hash = symbol_hash(wrap(x, nx), y);
        if (((hash >> 16) & 65535) / 65535. >= a.density)
          continue;
        const double u =
            (x + .5 + (static_cast<double>(hash & 255) / 255 - .5) * .3) / nx;
        const double latitude =
            90 - (y + .5 +
                  (static_cast<double>((hash >> 8) & 255) / 255 - .5) * .3) /
                     ny * 180;
        if (std::abs(latitude) > 85)
          continue;
        const int ex = std::clamp(
                      static_cast<int>((u - std::floor(u)) * eco.width), 0,
                      eco.width - 1),
                  ey = std::clamp(
                      static_cast<int>((90 - latitude) / 180 * eco.height), 0,
                      eco.height - 1);
        const auto index = static_cast<std::size_t>(ey) * eco.width + ex;
        if (eco.cells[index].biome != id || (water && water->cells[index].lake))
          continue;
        if (++drawn > 100000)
          throw std::runtime_error("Símbolos excedem o orçamento da vista.");
        const double v = y_of(latitude, p.mercator), r = .23 / nx;
        auto varied = col;
        const double tone =
            (static_cast<double>(hash & 1023) / 1023 - .5) * a.variation * .25;
        for (auto &component : varied)
          component = std::clamp(component + tone, 0., 1.);
        cr->set_source_rgba(varied[0], varied[1], varied[2], visible * .8);
        cr->begin_new_path();
        if (a.formation == "forest")
          cr->arc(u, v, r, 0, 2 * pi);
        else if (a.formation == "conifer") {
          cr->move_to(u, v - r * 1.3);
          cr->line_to(u + r, v + r);
          cr->line_to(u - r, v + r);
          cr->close_path();
        } else if (a.formation == "crystal") {
          cr->move_to(u, v - r * 1.35);
          cr->line_to(u + r, v);
          cr->line_to(u, v + r * 1.35);
          cr->line_to(u - r, v);
          cr->close_path();
        } else if (a.formation == "grass") {
          cr->move_to(u - r * .3, v + r);
          cr->line_to(u + r * .3, v - r);
          cr->set_line_width(.025 / nx);
          cr->stroke();
          continue;
        } else if (a.formation == "wetland") {
          cr->move_to(u - r, v);
          cr->curve_to(u - r * .4, v - r * .3, u + r * .4, v + r * .3, u + r,
                       v);
          cr->set_line_width(.025 / nx);
          cr->stroke();
          continue;
        } else
          cr->arc(u, v, r * .15, 0, 2 * pi);
        cr->fill();
      }
  }
}
} // namespace
static void paint_atlas_direct(const Cairo::RefPtr<Cairo::Context> &cr,
                               const AtlasFrame &atlas, const Projection &p,
                               const Ecology *eco, const Hydrology *hydro,
                               bool landscape, double opacity, bool borders,
                               int filter, bool water, bool basins, bool dry,
                               std::stop_token stop, bool clip_tiles = true) {
  (void)opacity;
  for (const auto &tile : atlas.tiles) {
    check(stop);
    const double n = std::ldexp(1., tile->key.z), x0 = tile->key.x / n,
                 y0 = tile->key.y / n, size = 1 / n;
    cr->save();
    if (clip_tiles) {
      cr->set_antialias(Cairo::ANTIALIAS_NONE);
      cr->save();
      transform(cr, p, tile->key);
      cr->rectangle(x0, y0, size, size);
      cr->restore();
      cr->clip();
    }
    cairo_set_antialias(cr->cobj(), tile->key.quality == 0
                                        ? CAIRO_ANTIALIAS_GOOD
                                        : CAIRO_ANTIALIAS_BEST);
    if (eco) {
      cr->save();
      transform(cr, p, tile->key);
      std::set<int> categories;
      for (const auto &face : tile->faces)
        if (face.biome && !face.lake && (!filter || face.biome == filter))
          categories.insert(face.biome);
      for (int biome : categories) {
        check(stop);
        colour(cr, ground(*eco, biome, landscape));
        cr->begin_new_path();
        for (const auto &face : tile->faces)
          if (face.biome == biome && !face.lake)
            cr->rectangle(face.x0, face.y0, face.x1 - face.x0,
                          face.y1 - face.y0);
        cr->fill();
      }
      if (landscape && !filter)
        for (const auto &edge : tile->edges)
          if (edge.first != edge.second && !edge.locked) {
            const double amount =
                std::min(biome_appearance(*eco, edge.first).transition,
                         biome_appearance(*eco, edge.second).transition);
            if (amount <= 0)
              continue;
            const auto a = ground(*eco, edge.first, true),
                       b = ground(*eco, edge.second, true);
            const double half = edge.half_width * amount * 2;
            const bool vertical = edge.a.x == edge.b.x;
            auto gradient =
                Cairo::LinearGradient::create(edge.a.x - (vertical ? half : 0),
                                              edge.a.y - (vertical ? 0 : half),
                                              edge.a.x + (vertical ? half : 0),
                                              edge.a.y + (vertical ? 0 : half));
            gradient->add_color_stop_rgb(0, a[0], a[1], a[2]);
            gradient->add_color_stop_rgb(1, b[0], b[1], b[2]);
            cr->set_source(gradient);
            cr->rectangle(edge.a.x - (vertical ? half : 0),
                          edge.a.y - (vertical ? 0 : half),
                          vertical ? half * 2 : edge.b.x - edge.a.x,
                          vertical ? edge.b.y - edge.a.y : half * 2);
            cr->fill();
          }
      if (landscape)
        symbols(cr, p, *tile, *eco, hydro, filter);
      cr->restore();
      if (borders) {
        cr->set_source_rgba(.2, .27, .22, .45);
        cr->set_line_width(.65);
        for (const auto &edge : tile->edges)
          if (edge.regional &&
              (!filter || edge.first == filter || edge.second == filter)) {
            cr->save();
            transform(cr, p, tile->key);
            cr->move_to(edge.a.x, edge.a.y);
            cr->line_to(edge.b.x, edge.b.y);
            cr->restore();
            cr->stroke();
          }
      }
    }
    if (water) {
      cr->save();
      transform(cr, p, tile->key);
      cr->set_source_rgb(.50, .73, .82);
      for (const auto &face : tile->faces)
        if (face.lake &&
            std::find(tile->fallback_lakes.begin(), tile->fallback_lakes.end(),
                      face.lake) != tile->fallback_lakes.end()) {
          cr->rectangle(face.x0, face.y0, face.x1 - face.x0, face.y1 - face.y0);
          cr->fill();
        }
      cr->restore();
      if (basins)
        for (const auto &divide : tile->divides) {
          cr->begin_new_path();
          cr->save();
          transform(cr, p, tile->key);
          water_curve(cr, divide.shape->points, false, divide.shift,
                      p.mercator);
          cr->restore();
          cr->set_source_rgba(.24, .40, .39, .70);
          cr->set_line_width(.95);
          cr->stroke();
        }
      for (const auto &lake : tile->lakes) {
        auto path = [&] {
          cr->begin_new_path();
          cr->save();
          transform(cr, p, tile->key);
          for (const auto &ring : lake.shape->rings)
            water_curve(cr, ring, true, lake.shift, p.mercator);
          cr->restore();
          cr->set_fill_rule(Cairo::Context::FillRule::EVEN_ODD);
        };
        cr->save();
        path();
        cr->set_source_rgb(.43, .69, .79);
        cr->fill();
        path();
        cr->clip();
        path();
        cr->set_source_rgba(.80, .93, .94, .58);
        cr->set_line_width(3.4);
        cr->stroke();
        cr->restore();
        path();
        cr->set_source_rgba(.18, .42, .52, .8);
        cr->set_line_width(.75);
        cr->stroke();
      }
      cr->set_line_cap(Cairo::Context::LineCap::ROUND);
      cr->set_line_join(Cairo::Context::LineJoin::ROUND);
      for (const auto &river : tile->rivers) {
        const bool seasonal =
            dry && river.flow > 0 && river.dry < river.flow * .3;
        double width = std::clamp(
            .25 + river.order * .08 + std::log1p(river.flow) * .04, .4, 1.7);
        if (dry && river.flow > 0)
          width *= std::sqrt(std::clamp(river.dry / river.flow, .05, 1.));
        cr->set_source_rgba(.12, .43, .65, seasonal ? .45 : .7);
        cr->set_line_width(width);
        if (seasonal)
          cr->set_dash(std::vector<double>{4, 4}, 0);
        else
          cr->unset_dash();
        for (std::size_t index = 0; index < river.paths.size(); ++index) {
          const auto &path = river.paths[index];
          if (path.empty())
            continue;
          if (seasonal)
            cr->set_dash(std::vector<double>{4, 4},
                         std::fmod(river.offsets[index] * p.pixels, 8.));
          cr->begin_new_path();
          cr->save();
          transform(cr, p, tile->key);
          if(!seasonal) {
            cr->set_source_rgba(.16,.45,.60,.86);
            river_ribbon(cr,path,river.flows[index],river.order,p.pixels,hydro->width,
                         dry && river.flow>0 ? river.dry/river.flow : 1.);
            cr->restore();
          } else {
            cr->move_to(path.front().x, path.front().y);
            for (std::size_t i = 1; i < path.size(); ++i)cr->line_to(path[i].x, path[i].y);
            cr->restore();cr->stroke();
          }
        }
      }
    }
    cr->restore();
  }
}
namespace {
constexpr int gutter = 18;
constexpr std::size_t paint_budget = 96 * 1024 * 1024;
struct SurfaceEntry {
  std::shared_ptr<const AtlasTile> tile;
  std::uint64_t style{};
  int resolution{};
  Cairo::RefPtr<Cairo::ImageSurface> surface;
  std::size_t bytes{};
};
struct PaintCache {
  std::mutex mutex;
  std::list<std::shared_ptr<const SurfaceEntry>> entries;
  AtlasPaintStats stats;
};
PaintCache &paint_cache() {
  static PaintCache cache;
  return cache;
}
std::uint64_t style_key(const Projection &p, const Ecology *eco, bool landscape,
                        bool borders, int filter, bool water, bool dry,
                        bool basins = false) {
  auto h = mix(1469598103934665603ULL, std::bit_cast<std::uint64_t>(p.pixels));
  h = mix(h, water ? 1 : 0);
  h = mix(h, landscape ? 1 : 0);
  h = mix(h, borders ? 1 : 0);
  h = mix(h, static_cast<std::uint64_t>(filter));
  h = mix(h, dry ? 1 : 0);
  h = mix(h, basins ? 1 : 0);
  if (eco) {
    h = mix(h, std::bit_cast<std::uint64_t>(eco->radius_m));
    for (int id = 1; id <= 63; ++id)
      if (id <= 14 ||
          std::any_of(eco->definitions.begin(), eco->definitions.end(),
                      [&](const auto &d) { return d.id == id; })) {
        h = mix(h, biome_colour(*eco, id));
        const auto a = biome_appearance(*eco, id);
        for (unsigned char c : a.formation)
          h = mix(h, c);
        h = mix(h, a.ground);
        h = mix(h, a.vegetation);
        for (double value : {a.density, a.scale_km, a.variation, a.transition})
          h = mix(h, std::bit_cast<std::uint64_t>(value));
      }
  }
  return h;
}
Point origin(const Projection &p, AtlasKey key) {
  const double n = std::ldexp(1., key.z), u = key.x / n,
               cu = (p.camera.center.longitude + 180) / 360;
  double delta = u + .5 / n - cu;
  if (delta < -.5)
    delta += 1;
  if (delta > .5)
    delta -= 1;
  delta -= .5 / n;
  return {p.width / 2. + delta * p.pixels,
          p.height / 2. +
              (key.y / n - y_of(p.camera.center.latitude, p.mercator)) *
                  p.pixels};
}
std::shared_ptr<const SurfaceEntry>
tile_surface(std::shared_ptr<const AtlasTile> tile, const Projection &p,
             const Ecology *eco, const Hydrology *hydro, bool landscape,
             bool borders, int filter, bool water, bool dry,
             double device_scale, std::uint64_t style, std::stop_token stop,
             bool basins = false) {
  const double pixels = p.pixels / std::ldexp(1., tile->key.z);
  const int cap = tile->key.quality == 0 ? 512 : 2048;
  const int resolution = static_cast<int>(std::clamp(
      std::ceil(pixels * device_scale), 128., static_cast<double>(cap)));
  auto &cache = paint_cache();
  {
    std::lock_guard lock(cache.mutex);
    auto hit = std::find_if(
        cache.entries.begin(), cache.entries.end(), [&](const auto &entry) {
          return entry->tile == tile && entry->style == style &&
                 entry->resolution == resolution;
        });
    if (hit != cache.entries.end()) {
      auto result = *hit;
      cache.entries.splice(cache.entries.begin(), cache.entries, hit);
      ++cache.stats.hits;
      return result;
    }
  }
  check(stop);
  auto entry = std::make_shared<SurfaceEntry>();
  entry->tile = tile;
  entry->style = style;
  entry->resolution = resolution;
  entry->surface = Cairo::ImageSurface::create(Cairo::Surface::Format::ARGB32,
                                               resolution + gutter * 2,
                                               resolution + gutter * 2);
  auto context = Cairo::Context::create(entry->surface);
  const auto at = origin(p, tile->key);
  const double ratio = resolution / pixels;
  context->translate(gutter - at.x * ratio, gutter - at.y * ratio);
  context->scale(ratio, ratio);
  AtlasFrame single;
  single.tiles.push_back(tile);
  paint_atlas_direct(context, single, p, eco, hydro, landscape, 1, borders,
                     filter, water, basins, dry, stop, false);
  check(stop);
  entry->surface->flush();
  entry->bytes = static_cast<std::size_t>(entry->surface->get_stride()) *
                     entry->surface->get_height() +
                 tile->bytes + sizeof(SurfaceEntry) + 64;
  {
    std::lock_guard lock(cache.mutex);
    ++cache.stats.misses;
    cache.entries.push_front(entry);
    cache.stats.bytes += entry->bytes;
    while (cache.stats.bytes > paint_budget && !cache.entries.empty()) {
      cache.stats.bytes -= cache.entries.back()->bytes;
      cache.entries.pop_back();
    }
  }
  return entry;
}
} // namespace
AtlasPaintStats atlas_paint_stats() {
  auto &cache = paint_cache();
  std::lock_guard lock(cache.mutex);
  return cache.stats;
}
void clear_atlas_paint_cache() {
  auto &cache = paint_cache();
  std::lock_guard lock(cache.mutex);
  cache.entries.clear();
  cache.stats = {};
}
void prewarm_atlas(const AtlasFrame &atlas, const Projection &p,
                   const Ecology *eco, const Hydrology *hydro, bool landscape,
                   bool borders, int filter, bool water, bool dry,
                   double device_scale, std::stop_token stop, bool basins) {
  const auto eco_style =
                 style_key(p, eco, landscape, borders, filter, false, false),
             water_style =
                 style_key(p, nullptr, false, false, 0, true, dry, basins);
  for (const auto &tile : atlas.tiles) {
    check(stop);
    if (eco)
      tile_surface(tile, p, eco, hydro, landscape, borders, filter, false,
                   false, device_scale, eco_style, stop);
    if (water)
      tile_surface(tile, p, nullptr, hydro, false, false, 0, true, dry,
                   device_scale, water_style, stop, basins);
  }
}
void paint_atlas(const Cairo::RefPtr<Cairo::Context> &cr,
                 const AtlasFrame &atlas, const Projection &p,
                 const Ecology *eco, const Hydrology *hydro, bool landscape,
                 double opacity, bool borders, int filter, bool water,
                 bool basins, bool dry, std::stop_token stop) {
  (void)opacity;
  double sx = 1, sy = 1;
  cairo_surface_get_device_scale(cairo_get_target(cr->cobj()), &sx, &sy);
  const auto matrix = cr->get_matrix();
  const double density =
      std::clamp(std::max(sx, sy) * std::max(std::hypot(matrix.xx, matrix.yx),
                                             std::hypot(matrix.xy, matrix.yy)),
                 1., 4.);
  const auto style =
      style_key(p, eco, landscape, borders, filter, water, dry, basins);
  for (const auto &tile : atlas.tiles) {
    check(stop);
    auto entry = tile_surface(tile, p, eco, hydro, landscape, borders, filter,
                              water, dry, density, style, stop, basins);
    const auto at = origin(p, tile->key);
    const double pixels = p.pixels / std::ldexp(1., tile->key.z),
                 ratio = entry->resolution / pixels;
    const int first =
                  static_cast<int>(std::floor((-at.x - pixels) / p.pixels)) + 1,
              last =
                  static_cast<int>(std::ceil((p.width - at.x) / p.pixels)) - 1;
    if (last - first > 64)
      throw std::runtime_error(
          "Vista excessivamente larga para a composição vetorial.");
    for (int copy = first; copy <= last; ++copy) {
      const double left = at.x + copy * p.pixels;
      cr->save();
      cr->set_antialias(Cairo::ANTIALIAS_NONE);
      cr->rectangle(left, at.y, pixels, pixels);
      cr->clip();
      cr->translate(left - gutter / ratio, at.y - gutter / ratio);
      cr->scale(1 / ratio, 1 / ratio);
      auto pattern = Cairo::SurfacePattern::create(entry->surface);
      pattern->set_filter(Cairo::SurfacePattern::Filter::BILINEAR);
      cr->set_source(pattern);
      cr->paint();
      cr->restore();
    }
  }
}
} // namespace inde::carto

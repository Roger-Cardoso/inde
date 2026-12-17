#include "procedural.hpp"
#include "ecology.hpp"
#include "hydrology.hpp"
#include "landscape.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <glib.h>
#include <limits>
#include <numbers>
#include <queue>
#include <stdexcept>

namespace inde::carto {
namespace {
namespace geo = project::geo;
constexpr double pi = std::numbers::pi, rad = pi / 180;
void cancelled(std::stop_token stop) {
  if (stop.stop_requested())
    throw std::runtime_error("Geração cancelada.");
}
std::uint64_t mix(std::uint64_t v) {
  v += 0x9e3779b97f4a7c15ULL;
  v = (v ^ (v >> 30)) * 0xbf58476d1ce4e5b9ULL;
  v = (v ^ (v >> 27)) * 0x94d049bb133111ebULL;
  return v ^ (v >> 31);
}
double random(std::uint64_t &state) {
  state = mix(state);
  return static_cast<double>(state >> 11) / 9007199254740992.0;
}
struct Vec {
  double x{}, y{}, z{};
  Vec operator+(Vec v) const { return {x + v.x, y + v.y, z + v.z}; }
  Vec operator*(double a) const { return {x * a, y * a, z * a}; }
};
double dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec unit(Vec a) { return a * (1 / std::sqrt(dot(a, a))); }
Vec cross(Vec a, Vec b) {
  return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
Vec point(geo::Coordinate c) {
  const double a = c.latitude * rad, b = c.longitude * rad;
  return {std::cos(a) * std::cos(b), std::cos(a) * std::sin(b), std::sin(a)};
}
Vec random_point(std::uint64_t &state) {
  const double z = random(state) * 2 - 1, a = random(state) * 2 * pi,
               s = std::sqrt(1 - z * z);
  return {s * std::cos(a), s * std::sin(a), z};
}
double noise(Vec v, std::uint64_t seed) {
  const int x = static_cast<int>(std::floor(v.x)),
            y = static_cast<int>(std::floor(v.y)),
            z = static_cast<int>(std::floor(v.z));
  auto smooth = [](double t) { return t * t * t * (t * (t * 6 - 15) + 10); };
  const double a = smooth(v.x - x), b = smooth(v.y - y), c = smooth(v.z - z);
  double out = 0;
  for (int k = 0; k < 2; ++k)
    for (int j = 0; j < 2; ++j)
      for (int i = 0; i < 2; ++i) {
        const auto h =
            mix(seed ^ mix(static_cast<std::uint64_t>(x + i)) ^
                mix(static_cast<std::uint64_t>(y + j) + 0x517cc1b727220a95ULL) ^
                mix(static_cast<std::uint64_t>(z + k) + 0x6eed0e9da4d94a4fULL));
        const double n =
            static_cast<double>(h >> 11) / 9007199254740992.0 * 2 - 1;
        out += n * (i ? a : 1 - a) * (j ? b : 1 - b) * (k ? c : 1 - c);
      }
  return out;
}
double fbm(Vec v, std::uint64_t seed, int octaves) {
  double out = 0, weight = 1, total = 0;
  for (int i = 0; i < octaves; ++i) {
    out += weight *
           noise(v + Vec{13.7, 8.3, 2.9}, seed + static_cast<std::uint64_t>(i));
    total += weight;
    weight *= .47;
    v = v * 2.05;
  }
  return out / total;
}
double smooth(double a, double b, double v) {
  v = std::clamp((v - a) / (b - a), 0.0, 1.0);
  return v * v * (3 - 2 * v);
}
struct Cap {
  Vec centre, u, v;
  double width{}, stretch{}, weight{};
};
class Field {
public:
  explicit Field(const geo::Planet &p)
      : seed_(static_cast<std::uint64_t>(p.seed)),
        fragmentation_(p.fragmentation) {
    std::uint64_t state = seed_;
    const int groups = p.fragmentation == 1   ? 1
                       : p.fragmentation <= 4 ? 2 + p.fragmentation / 2
                                              : 5 + p.fragmentation;
    std::vector<Vec> roots;
    for (int n = 0; n < groups; ++n) {
      Vec root = random_point(state);
      double best = -1;
      for (int c = 0; c < 48; ++c) {
        auto candidate = random_point(state);
        if (p.fragmentation <= 4 && std::abs(candidate.z) > .72)
          continue;
        double separation = 4;
        for (auto r : roots)
          separation = std::min(separation, 1 - dot(r, candidate));
        if (separation > best) {
          best = separation;
          root = candidate;
        }
      }
      roots.push_back(root);
      auto u = unit(cross(root,
                          std::abs(root.z) > .9 ? Vec{1, 0, 0} : Vec{0, 0, 1})),
           v = cross(root, u);
      const double angle = random(state) * 2 * pi;
      u = unit(u * std::cos(angle) + v * std::sin(angle));
      v = cross(root, u);
      const double width = (p.fragmentation == 1   ? .73
                            : p.fragmentation <= 4 ? .38
                                                   : .20) *
                           (0.82 + .35 * random(state));
      caps_.push_back({root, u, v, width, 1.8 + .6 * random(state),
                       .9 + .2 * random(state)});
      if (p.fragmentation <= 4)
        for (int arm = 0; arm < 3; ++arm) {
          const double theta = (random(state) * 2 - 1) * 1.5,
                       dist = width * (.4 + .6 * random(state));
          const auto direction = u * std::cos(theta) + v * std::sin(theta);
          auto centre =
              unit(root * std::cos(dist) + direction * std::sin(dist));
          caps_.push_back({centre, u, v, width * .68, 1.1 + .4 * random(state),
                           .65 + .2 * random(state)});
        }
    }
  }
  double continent(Vec q) const {
    const double warp = fragmentation_ > 4 ? .08 : .26;
    q = unit(q + Vec{noise(q * 1.9 + Vec{4, 7, 9}, seed_ + 71),
                     noise(q * 1.9 + Vec{8, 2, 3}, seed_ + 137),
                     noise(q * 1.9 + Vec{1, 9, 5}, seed_ + 211)} *
                     warp);
    double value = 0;
    for (const auto &cap : caps_) {
      const auto d = q + cap.centre * (-1);
      const double a = dot(d, cap.u) / cap.stretch, b = dot(d, cap.v),
                   normal = dot(d, cap.centre);
      const double distance = a * a + b * b + normal * normal * .7;
      value = std::max(
          value, cap.weight * std::exp(-distance / (cap.width * cap.width)));
    }
    if (fragmentation_ > 4)
      return value + .30 * fbm(q * 10, seed_ + 389, 3) +
             .025 * fbm(q * 24, seed_ + 997, 2);
    const double polar = .35 * smooth(.65, .98, std::abs(q.z));
    return (fragmentation_ == 1 ? .75 : .55) * value +
           (fragmentation_ == 1 ? .22 : .40) * fbm(q * 2.6, seed_ + 389, 3) +
           .14 * fbm(q * 6.7, seed_ + 541, 3) +
           .035 * fbm(q * 24, seed_ + 997, 2) - polar;
  }
  double mountain(Vec q) const {
    const double ridged = std::pow(
        std::clamp(1 - std::abs(fbm(q * 5, seed_ + 2017, 3)) * 3, 0.0, 1.0), 3);
    const double belt = smooth(-.2, .4, fbm(q * 2.4, seed_ + 3001, 2));
    return ridged * belt;
  }

  double structured_relief(Vec q, double interior) const {
    // Independent broad uplift and narrow folded belts; no tectonic claim.
    const auto warped =
        q + Vec{noise(q * 3.1, seed_ + 701), noise(q * 3.1, seed_ + 709),
                noise(q * 3.1, seed_ + 719)} *
                .14;
    const double uplift = smooth(-.25, .35, fbm(q * 2.7, seed_ + 4099, 3));
    const double belt_axis = std::abs(fbm(warped * 4.3, seed_ + 5021, 3));
    const double belt = std::exp(-std::pow(belt_axis / .075, 2));
    const double foothill = std::exp(-std::pow(belt_axis / .22, 2));
    const double ridge = std::pow(
        std::clamp(1 - std::abs(fbm(warped * 15, seed_ + 6043, 4)) * 2.5, 0.,
                   1.),
        2);
    const double incision =
        .65 + .35 * smooth(-.25, .35, fbm(warped * 28, seed_ + 7103, 3));
    const double inland = smooth(.015, .3, interior);
    const double plateau =
        smooth(.48, .82, uplift) * (.82 + .18 * noise(q * 14, seed_ + 8111));
    return .022 * interior +
           inland * (.09 * uplift + .14 * plateau + .18 * foothill * uplift +
                     .56 * belt * uplift * (.45 + .55 * ridge) * incision);
  }

private:
  std::uint64_t seed_;
  int fragmentation_;
  std::vector<Cap> caps_;
};
std::vector<std::int16_t> finest(const geo::GeneratedPlanet &g) {
  const int w = 64 * (2 << g.planet.detail);
  std::vector<std::int16_t> out(static_cast<std::size_t>(w) * (w / 2));
  for (const auto &c : g.chunks)
    if (c.key.level == g.planet.detail)
      for (int y = 0; y < 64; ++y)
        std::copy_n(c.elevation.begin() + y * 64, 64,
                    out.begin() + static_cast<std::ptrdiff_t>(
                                      (c.key.y * 64 + y) * w + c.key.x * 64));
  return out;
}
} // namespace
double continental_field(const geo::Planet &p, geo::Coordinate c) {
  geo::validate(p);
  geo::validate(c);
  return Field(p).continent(point(c));
}
geo::GeneratedPlanet generate_quality(geo::Planet p, std::stop_token stop) {
  geo::validate(p);
  if (p.generator != quality_generator_version &&
      p.generator != authoring_generator_version)
    throw std::runtime_error("Receita não corresponde aos geradores 2 ou 3.");
  cancelled(stop);
  const int w = 64 * (2 << p.detail), h = w / 2;
  Field field(p);
  std::vector<double> values(static_cast<std::size_t>(w) * h);
  std::vector<Vec> coords(values.size());
  for (int y = 0; y < h; ++y) {
    cancelled(stop);
    for (int x = 0; x < w; ++x) {
      const auto i = static_cast<std::size_t>(y) * w + x;
      coords[i] = point({-180 + (x + .5) * 360 / w, 90 - (y + .5) * 180 / h});
      values[i] = field.continent(coords[i]);
    }
  }
  auto filtered = values;
  for (int y = 1; y < h - 1; ++y) {
    cancelled(stop);
    for (int x = 0; x < w; ++x) {
      const auto i = static_cast<std::size_t>(y) * w + x;
      filtered[i] =
          .75 * values[i] +
          .0625 * (values[static_cast<std::size_t>(y) * w + (x + w - 1) % w] +
                   values[static_cast<std::size_t>(y) * w + (x + 1) % w] +
                   values[i - w] + values[i + w]);
    }
  }
  values = std::move(filtered);
  struct Weighted {
    double value, weight;
  };
  std::vector<Weighted> order;
  order.reserve(values.size());
  double total = 0;
  for (int y = 0; y < h; ++y) {
    const double weight = std::cos((90 - (y + .5) * 180 / h) * rad);
    for (int x = 0; x < w; ++x)
      order.push_back({values[static_cast<std::size_t>(y) * w + x], weight});
    total += weight * w;
  }
  cancelled(stop);
  std::sort(order.begin(), order.end(),
            [](auto a, auto b) { return a.value < b.value; });
  cancelled(stop);
  double sea = 0, weight = 0;
  for (auto value : order) {
    weight += value.weight;
    if (weight >= total * p.water_percent / 100) {
      sea = value.value;
      break;
    }
  }
  const double lo = order.front().value, hi = order.back().value;
  std::vector<std::int16_t> grid(values.size());
  for (int y = 0; y < h; ++y) {
    cancelled(stop);
    for (int x = 0; x < w; ++x) {
      const auto i = static_cast<std::size_t>(y) * w + x;
      const double delta = values[i] - sea;
      double elevation = 0;
      if (delta >= 0) {
        const double n = std::clamp(delta / std::max(1e-9, hi - sea), 0.0, 1.0);
        const double mountain = field.mountain(coords[i]) * smooth(.025, .5, n);
        elevation = p.height_m *
                    (.035 * n + .22 * n * n + .745 * mountain * std::sqrt(n));
        if (p.generator == authoring_generator_version)
          elevation = p.height_m * field.structured_relief(coords[i], n);
        elevation = std::max(1.0, elevation);
      } else {
        const double n =
            std::clamp(-delta / std::max(1e-9, sea - lo), 0.0, 1.0);
        elevation = -p.depth_m *
                    (.03 * (1 - std::exp(-n * 12)) + .97 * smooth(.04, .85, n));
        elevation = std::min(-1.0, elevation);
      }
      grid[i] = static_cast<std::int16_t>(
          std::lround(std::clamp(elevation, -static_cast<double>(p.depth_m),
                                 static_cast<double>(p.height_m))));
    }
  }
  geo::GeneratedPlanet result{std::move(p), {}};
  int width = w, height = h;
  for (int level = result.planet.detail; level >= 0; --level) {
    cancelled(stop);
    for (int ty = 0; ty < height / 64; ++ty)
      for (int tx = 0; tx < width / 64; ++tx) {
        geo::TerrainChunk chunk{{level, tx, ty}, {}};
        for (int y = 0; y < 64; ++y)
          std::copy_n(grid.begin() + static_cast<std::ptrdiff_t>(
                                         (ty * 64 + y) * width + tx * 64),
                      64, chunk.elevation.begin() + y * 64);
        result.chunks.push_back(std::move(chunk));
      }
    if (!level)
      break;
    std::vector<std::int16_t> coarse(static_cast<std::size_t>(width / 2) *
                                     (height / 2));
    for (int y = 0; y < height / 2; ++y)
      for (int x = 0; x < width / 2; ++x) {
        const auto at = static_cast<std::size_t>(2 * y) * width + 2 * x;
        coarse[static_cast<std::size_t>(y) * (width / 2) + x] =
            static_cast<std::int16_t>((static_cast<int>(grid[at]) +
                                       grid[at + 1] + grid[at + width] +
                                       grid[at + width + 1]) /
                                      4);
      }
    grid = std::move(coarse);
    width /= 2;
    height /= 2;
  }
  cancelled(stop);
  geo::validate_terrain_pyramid(result.planet, result.chunks);
  return result;
}
GenerationStats generation_stats(const geo::GeneratedPlanet &g) {
  geo::validate_terrain_pyramid(g.planet, g.chunks);
  const int w = 64 * (2 << g.planet.detail), h = w / 2;
  const auto grid = finest(g);
  GenerationStats out;
  out.finest_samples = grid.size();
  out.minimum = *std::min_element(grid.begin(), grid.end());
  out.maximum = *std::max_element(grid.begin(), grid.end());
  double all = 0, water = 0, land = 0, plain = 0, largest = 0;
  std::vector<bool> visited(grid.size());
  for (int y = 0; y < h; ++y) {
    const double a = std::cos((90 - (y + .5) * 180 / h) * rad);
    for (int x = 0; x < w; ++x) {
      const auto i = static_cast<std::size_t>(y) * w + x;
      all += a;
      if (grid[i] < 0)
        water += a;
      else {
        land += a;
        if (grid[i] <= 500)
          plain += a;
      }
    }
  }
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      const int initial = y * w + x;
      if (grid[static_cast<std::size_t>(initial)] < 0 ||
          visited[static_cast<std::size_t>(initial)])
        continue;
      ++out.land_components;
      std::queue<int> pending;
      pending.push(initial);
      visited[static_cast<std::size_t>(initial)] = true;
      std::size_t count = 0;
      double area = 0;
      while (!pending.empty()) {
        const int i = pending.front();
        pending.pop();
        const int py = i / w, px = i % w;
        area += std::cos((90 - (py + .5) * 180 / h) * rad);
        ++count;
        const std::array<int, 4> neighbours{
            py * w + (px + w - 1) % w, py * w + (px + 1) % w, py ? i - w : -1,
            py + 1 < h ? i + w : -1};
        for (int n : neighbours)
          if (n >= 0 && !visited[static_cast<std::size_t>(n)] &&
              grid[static_cast<std::size_t>(n)] >= 0) {
            visited[static_cast<std::size_t>(n)] = true;
            pending.push(n);
          }
      }
      if (count < 16)
        ++out.small_islands;
      largest = std::max(largest, area);
    }
  out.water_percent = water / all * 100;
  out.lowland_percent = land ? plain / land * 100 : 0;
  out.largest_land_percent = land ? largest / land * 100 : 0;
  return out;
}
std::string terrain_hash(const geo::GeneratedPlanet &g) {
  auto *checksum = g_checksum_new(G_CHECKSUM_SHA256);
  std::vector<const geo::TerrainChunk *> ordered;
  for (const auto &c : g.chunks)
    ordered.push_back(&c);
  std::sort(ordered.begin(), ordered.end(),
            [](auto a, auto b) { return a->key < b->key; });
  for (const auto *c : ordered) {
    std::array<guchar, 12> header{};
    for (int i = 0; i < 3; ++i) {
      const unsigned v = static_cast<unsigned>(i == 0   ? c->key.level
                                               : i == 1 ? c->key.x
                                                        : c->key.y);
      for (int j = 0; j < 4; ++j)
        header[static_cast<std::size_t>(i * 4 + j)] =
            static_cast<guchar>((v >> (j * 8)) & 255);
    }
    g_checksum_update(checksum, header.data(), header.size());
    std::array<guchar, 8192> bytes{};
    for (std::size_t i = 0; i < c->elevation.size(); ++i) {
      const auto v = static_cast<std::uint16_t>(c->elevation[i]);
      bytes[2 * i] = static_cast<guchar>(v & 255);
      bytes[2 * i + 1] = static_cast<guchar>(v >> 8);
    }
    g_checksum_update(checksum, bytes.data(), bytes.size());
  }
  std::string out = g_checksum_get_string(checksum);
  g_checksum_free(checksum);
  return out;
}

TerrainRaster
raster_terrain(const geo::Planet &planet,
               const std::map<geo::ChunkKey, geo::TerrainChunk> &chunks,
               geo::Coordinate camera, double pixels, int width, int height,
               bool relief, bool mercator, std::stop_token stop, bool depths,
               const Ecology *ecology, double opacity, bool regions,
               int biome_filter, const Hydrology *hydro, bool basins,
               bool base_visible, bool landscape, double sample_scale,
               int display_quality, bool land_mask, bool water_surfaces) {
  geo::validate(planet);
  geo::validate(camera);
  if (width < 1 || height < 1 || width > 8192 || height > 8192 ||
      !std::isfinite(pixels) || pixels < .1 || pixels > 1e10)
    throw std::runtime_error("Vista fora do orçamento de renderização.");
  if (chunks.empty())
    throw std::runtime_error("Terreno sem cobertura.");
  const int level = chunks.begin()->first.level, w = 64 * (2 << level),
            h = w / 2;
  if (hydro && (hydro->width != w || hydro->height != h ||
                hydro->cells.size() != static_cast<std::size_t>(w) * h))
    throw std::runtime_error("Hidrografia não corresponde à grade do terreno.");
  if (ecology && (ecology->width != w || ecology->height != h ||
                  ecology->cells.size() != static_cast<std::size_t>(w) * h ||
                  !std::isfinite(opacity) || opacity < 0 || opacity > 1 ||
                  biome_filter < 0 || biome_filter > 63))
    throw std::runtime_error("Apresentação ecológica inválida.");
  std::vector<std::int16_t> grid(static_cast<std::size_t>(w) * h);
  std::vector<bool> present(grid.size());
  for (const auto &[key, chunk] : chunks) {
    geo::validate(key);
    if (key != chunk.key)
      throw std::runtime_error("Identidade de chunk divergente.");
    if (key.level != level)
      throw std::runtime_error("Detalhes de terreno misturados.");
    for (int y = 0; y < 64; ++y)
      for (int x = 0; x < 64; ++x) {
        const auto at =
            static_cast<std::size_t>(key.y * 64 + y) * w + key.x * 64 + x;
        grid[at] = chunk.elevation[static_cast<std::size_t>(y) * 64 + x];
        present[at] = true;
      }
  }
  // Interpolate node normals as well as heights. Cell derivatives are
  // discontinuous and would show a checkerboard at regional zooms.
  std::vector<std::array<double, 2>> normals;
  if (relief) {
    normals.resize(grid.size());
    const double north =
        std::numbers::pi * static_cast<double>(planet.radius_m) / h;
    for (int y = 0; y < h; ++y) {
      cancelled(stop);
      const double east =
          north * std::max(.09, std::cos((90 - (y + .5) * 180 / h) * rad));
      for (int x = 0; x < w; ++x) {
        const auto i = static_cast<std::size_t>(y) * w + x;
        if (!present[i])
          continue;
        const auto left = static_cast<std::size_t>(y) * w + (x + w - 1) % w,
                   right = static_cast<std::size_t>(y) * w + (x + 1) % w;
        const auto up = y ? i - w : i, down = y + 1 < h ? i + w : i;
        const auto a = present[left] ? left : i, b = present[right] ? right : i,
                   c = present[up] ? up : i, d = present[down] ? down : i;
        normals[i] = {(grid[b] - grid[a]) / east / (a != i && b != i ? 2 : 1),
                      (grid[d] - grid[c]) / north / (c != i && d != i ? 2 : 1)};
      }
    }
  }
  if (!std::isfinite(sample_scale) || sample_scale < 1 || sample_scale > 4 ||
      display_quality < 0 || display_quality > 2)
    throw std::runtime_error("Resolução de apresentação inválida.");
  const double scale =
      std::min({sample_scale, (display_quality ? 4096. : 2048.) / width,
                (display_quality ? 3072. : 1536.) / height});
  TerrainRaster out;
  out.width = std::max(1, static_cast<int>(std::ceil(width * scale)));
  out.height = std::max(1, static_cast<int>(std::ceil(height * scale)));
  out.pixels.resize(static_cast<std::size_t>(out.width) * out.height);
  if (land_mask) {
    out.mask_stride = (out.width + 3) & ~3;
    out.land_alpha.resize(static_cast<std::size_t>(out.mask_stride) *
                          out.height);
  }
  struct Sample {
    int i{}, j{};
    double f{}, step{};
    bool outside{};
  };
  std::vector<Sample> xs(static_cast<std::size_t>(out.width)),
      ys(static_cast<std::size_t>(out.height));
  for (int x = 0; x < out.width; ++x) {
    const double offset = ((x + .5) * width / out.width - width / 2.0) / pixels;
    const double lon =
        geo::normalize_longitude(camera.longitude + offset * 360);
    const double gx = (lon + 180) / 360 * w - .5;
    const int ix = static_cast<int>(std::floor(gx));
    xs[static_cast<std::size_t>(x)] = {(ix + w) % w, (ix + 1 + w) % w, gx - ix,
                                       static_cast<double>(w) / pixels * width /
                                           out.width,
                                       std::abs(offset) > .5};
  }
  const double cy = .5 - std::asinh(std::tan(camera.latitude * rad)) / (2 * pi);
  for (int y = 0; y < out.height; ++y) {
    const double my =
        cy + ((y + .5) * height / out.height - height / 2.0) / pixels;
    const double raw_lat =
        mercator ? std::atan(std::sinh(pi * (1 - 2 * my))) / rad
                 : camera.latitude -
                       ((y + .5) * height / out.height - height / 2.0) * 360 /
                           pixels;
    const double latitude = std::clamp(raw_lat, -85.0, 85.0);
    const double gy = (90 - latitude) / 180 * h - .5;
    const int iy = static_cast<int>(std::floor(gy));
    const double step = static_cast<double>(h) / 180 * 360 *
                        (mercator ? std::cos(latitude * rad) : 1) / pixels *
                        height / out.height;
    ys[static_cast<std::size_t>(y)] = {std::clamp(iy, 0, h - 1),
                                       std::clamp(iy + 1, 0, h - 1), gy - iy,
                                       step, std::abs(raw_lat) > 85};
  }
  auto colour = [](double r, double g, double b) {
    auto c = [](double v) {
      return static_cast<std::uint32_t>(
          std::lround(std::clamp(v, 0.0, 1.0) * 255));
    };
    return 0xff000000U | (c(r) << 16) | (c(g) << 8) | c(b);
  };
  std::array<BiomeAppearance, 64> appearances{};
  if (ecology && landscape)
    for (int id = 1; id <= 63; ++id)
      if (id <= 14 ||
          std::any_of(ecology->definitions.begin(), ecology->definitions.end(),
                      [&](const auto &d) { return d.id == id; }))
        appearances[static_cast<std::size_t>(id)] =
            biome_appearance(*ecology, id);
  constexpr std::array<double, 3> sea{.68, .83, .87}, land{.96, .94, .87},
      ink{.47, .48, .42};
  const auto sea_pixel = colour(sea[0], sea[1], sea[2]),
             land_pixel = colour(land[0], land[1], land[2]);
  for (int y = 0; y < out.height; ++y) {
    cancelled(stop);
    const auto a = ys[static_cast<std::size_t>(y)];
    for (int x = 0; x < out.width; ++x) {
      const auto b = xs[static_cast<std::size_t>(x)];
      const auto at = static_cast<std::size_t>(y) * out.width + x;
      if (b.outside || a.outside) {
        out.pixels[at] = base_visible ? sea_pixel : 0;
        continue;
      }
      const std::array<std::size_t, 4> ids{
          static_cast<std::size_t>(a.i) * w + b.i,
          static_cast<std::size_t>(a.i) * w + b.j,
          static_cast<std::size_t>(a.j) * w + b.i,
          static_cast<std::size_t>(a.j) * w + b.j};
      for (auto i : ids)
        if (!present[i])
          throw std::runtime_error(
              "Cobertura de interpolação de terreno incompleta.");
      const double h00 = grid[ids[0]], h10 = grid[ids[1]], h01 = grid[ids[2]],
                   h11 = grid[ids[3]];
      {
        if (!relief && !ecology && !hydro && h00 >= 0 && h10 >= 0 && h01 >= 0 &&
            h11 >= 0) {
          out.pixels[at] = base_visible ? land_pixel : 0;
          if (land_mask)
            out.land_alpha[static_cast<std::size_t>(y) * out.mask_stride + x] =
                255;
          continue;
        }
        if (!depths && h00 < 0 && h10 < 0 && h01 < 0 && h11 < 0) {
          out.pixels[at] = base_visible ? sea_pixel : 0;
          continue;
        }
      }
      const double top = h00 + (h10 - h00) * b.f,
                   bottom = h01 + (h11 - h01) * b.f,
                   e = top + (bottom - top) * a.f;
      const double dx = ((h10 - h00) * (1 - a.f) + (h11 - h01) * a.f) * b.step,
                   dy = (bottom - top) * a.step;
      const double edge = std::max(1.0, std::hypot(dx, dy) * .65),
                   coverage = std::clamp(.5 + e / (2 * edge), 0.0, 1.0),
                   outline = .62 * (1 - std::clamp(std::abs(e) / (edge * 1.4),
                                                   0.0, 1.0));
      if (land_mask)
        out.land_alpha[static_cast<std::size_t>(y) * out.mask_stride + x] =
            static_cast<unsigned char>(std::lround(coverage * 255));
      auto lc = land, sc = sea;
      if (relief) {
        const double t = std::sqrt(std::clamp(e / planet.height_m, 0.0, 1.0));
        const std::array<double, 3> high{.66, .70, .58};
        for (std::size_t c = 0; c < 3; ++c)
          lc[c] = land[c] + (high[c] - land[c]) * t * .75;
        auto normal = [&](std::size_t axis) {
          const double top_normal =
              normals[ids[0]][axis] +
              (normals[ids[1]][axis] - normals[ids[0]][axis]) * b.f;
          const double bottom_normal =
              normals[ids[2]][axis] +
              (normals[ids[3]][axis] - normals[ids[2]][axis]) * b.f;
          return (top_normal + (bottom_normal - top_normal) * a.f) * 12;
        };
        const double sx = normal(0), sy = normal(1);
        const double norm = std::sqrt(1 + sx * sx + sy * sy);
        const double light = (.72 + (.46 * sx - .46 * sy) / norm);
        const double shade =
            std::clamp(light - .72, -.20, .14) * smooth(0, 200, e);
        for (auto &c : lc)
          c = std::clamp(c + shade, 0.0, 1.0);
        const double snow = smooth(.7, .95, t);
        for (auto &c : lc)
          c += (.98 - c) * snow;
      }
      if (depths) {
        const double depth = std::clamp(-e / planet.depth_m, 0.0, 1.0);
        sc[0] -= .08 * depth;
        sc[1] -= .09 * depth;
        sc[2] -= .06 * depth;
      }
      std::array<double, 3> ecological_rgb{};
      if (ecology && e >= 0) {
        const auto eco_index =
            static_cast<std::size_t>(a.f < .5 ? a.i : a.j) * w +
            (b.f < .5 ? b.i : b.j);
        const auto &cell = ecology->cells[eco_index];
        if (cell.biome && (!biome_filter || cell.biome == biome_filter)) {
          const auto colour = biome_colour(*ecology, cell.biome);
          for (std::size_t c = 0; c < 3; ++c)
            ecological_rgb[c] =
                ((colour >> static_cast<unsigned>((2 - c) * 8)) & 255) / 255.;
          if (landscape) {
            const double u = (b.i + b.f + .5) / w, v = (a.i + a.f + .5) / h;
            const auto &profile = appearances[cell.biome];
            ecological_rgb = landscape_colour(
                profile, u, v, pixels, static_cast<double>(planet.radius_m),
                width / static_cast<double>(out.width));
            // A presentation transition does not alter categorical cells,
            // ecoregion IDs, protected masks or the geographic pick result.
            // Respect hard authored boundaries and category filters.
            const bool locked = !ecology->protected_cells.empty() &&
                                ecology->protected_cells[eco_index];
            if (profile.transition > 0 && !locked && !biome_filter) {
              const double t = profile.transition;
              const double fx = smooth(.5 - t, .5 + t, b.f),
                           fy = smooth(.5 - t, .5 + t, a.f);
              const std::array<double, 4> weights{
                  (1 - fx) * (1 - fy), fx * (1 - fy), (1 - fx) * fy, fx * fy};
              std::array<double, 3> mixed{};
              double weight = 0;
              for (std::size_t n = 0; n < 4; ++n) {
                if (weights[n] <= 0)
                  continue;
                const auto &other = ecology->cells[ids[n]];
                if (!other.biome || (hydro && hydro->cells[ids[n]].lake) ||
                    (!ecology->protected_cells.empty() &&
                     ecology->protected_cells[ids[n]]))
                  continue;
                const auto rgb =
                    other.biome == cell.biome
                        ? ecological_rgb
                        : landscape_colour(
                              appearances[other.biome], u, v, pixels,
                              static_cast<double>(planet.radius_m),
                              width / static_cast<double>(out.width));
                for (std::size_t c = 0; c < 3; ++c)
                  mixed[c] += rgb[c] * weights[n];
                weight += weights[n];
              }
              if (weight > 0)
                for (std::size_t c = 0; c < 3; ++c)
                  ecological_rgb[c] = mixed[c] / weight;
            }
          }
          for (std::size_t c = 0; c < 3; ++c) {
            // Retain the selected relief's local shading rather than tinting
            // every biome with the classification palette.
            const double shade =
                landscape && relief ? (lc[c] - land[c]) * .32 : 0;
            const double component =
                std::clamp(ecological_rgb[c] + shade, 0., 1.);
            lc[c] += (component - lc[c]) * opacity;
          }
          if (regions) {
            const auto &left = ecology->cells[static_cast<std::size_t>(
                                                  a.f < .5 ? a.i : a.j) *
                                                  w +
                                              b.i],
                       &right = ecology->cells[static_cast<std::size_t>(
                                                   a.f < .5 ? a.i : a.j) *
                                                   w +
                                               b.j];
            const auto &up = ecology->cells[static_cast<std::size_t>(a.i) * w +
                                            (b.f < .5 ? b.i : b.j)],
                       &down =
                           ecology->cells[static_cast<std::size_t>(a.j) * w +
                                          (b.f < .5 ? b.i : b.j)];
            const bool border =
                (left.region && right.region && left.region != right.region &&
                 std::abs(b.f - .5) < std::min(.2, b.step * .65)) ||
                (up.region && down.region && up.region != down.region &&
                 std::abs(a.f - .5) < std::min(.2, a.step * .65));
            if (border)
              for (auto &v : lc)
                v *= .64;
          }
        }
      }
      if (hydro && e >= 0) {
        const auto i = static_cast<std::size_t>(a.f < .5 ? a.i : a.j) * w +
                       (b.f < .5 ? b.i : b.j);
        const auto &water = hydro->cells[i];
        if (water.lake && water_surfaces)
          lc = {.50, .73, .82};
        else if (basins) {
          const std::array<std::size_t, 4> ids{
              static_cast<std::size_t>(a.i) * w + b.i,
              static_cast<std::size_t>(a.i) * w + b.j,
              static_cast<std::size_t>(a.j) * w + b.i,
              static_cast<std::size_t>(a.j) * w + b.j};
          const std::array<double, 4> weights{(1 - a.f) * (1 - b.f),
                                              (1 - a.f) * b.f, a.f * (1 - b.f),
                                              a.f * b.f};
          std::array<double, 3> tint{};
          double total = 0;
          for (std::size_t k = 0; k < 4; ++k) {
            const auto &cell = hydro->cells[ids[k]];
            if (!cell.basin || cell.surface_m <= 0)
              continue;
            const auto hash = cell.basin * 2654435761U;
            total += weights[k];
            for (std::size_t c = 0; c < 3; ++c)
              tint[c] +=
                  weights[k] *
                  (.42 + ((hash >> static_cast<unsigned>(c * 8)) & 255) / 850.);
          }
          if (total > 0)
            for (std::size_t c = 0; c < 3; ++c)
              lc[c] = .84 * lc[c] + .16 * tint[c] / total;
        }
      }
      std::array<double, 3> rgb{};
      for (std::size_t c = 0; c < 3; ++c) {
        rgb[c] = sc[c] + (lc[c] - sc[c]) * coverage;
        rgb[c] += (ink[c] - rgb[c]) * outline;
      }
      out.pixels[at] = colour(rgb[0], rgb[1], rgb[2]);
      if (!base_visible) {
        const auto i = static_cast<std::size_t>(a.f < .5 ? a.i : a.j) * w +
                       (b.f < .5 ? b.i : b.j);
        const bool lake =
            water_surfaces && hydro && e >= 0 && hydro->cells[i].lake;
        const auto biome = ecology && e >= 0 ? ecology->cells[i].biome : 0;
        if (lake)
          out.pixels[at] = colour(.50, .73, .82);
        else if (biome && (!biome_filter || biome == biome_filter)) {
          const auto c = landscape
                             ? colour(ecological_rgb[0], ecological_rgb[1],
                                      ecological_rgb[2])
                             : biome_colour(*ecology, biome);
          const auto alpha =
              static_cast<std::uint32_t>(std::lround(opacity * 255));
          out.pixels[at] = (alpha << 24) |
                           ((((c >> 16) & 255) * alpha / 255) << 16) |
                           ((((c >> 8) & 255) * alpha / 255) << 8) |
                           ((c & 255) * alpha / 255);
        } else
          out.pixels[at] = 0;
      }
    }
  }
  return out;
}
} // namespace inde::carto

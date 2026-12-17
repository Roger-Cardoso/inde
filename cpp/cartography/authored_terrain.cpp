#include "authored_terrain.hpp"
#include "hydrology.hpp"
#include "inde/persistence/json.hpp"
#include "inde/persistence/sqlite_cartography_repository.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <glib.h>
#include <numbers>
#include <stdexcept>
namespace inde::carto {
namespace {
namespace geo = project::geo;
constexpr double rad = std::numbers::pi / 180;
void check(std::stop_token stop) {
  if (stop.stop_requested())
    throw std::runtime_error("Geração cancelada.");
}
double smooth(double t) {
  t = std::clamp(t, 0., 1.);
  return t * t * (3 - 2 * t);
}
std::vector<std::int16_t> grid(const geo::GeneratedPlanet &g) {
  const int w = 64 * (2 << g.planet.detail);
  std::vector<std::int16_t> out(static_cast<std::size_t>(w) * (w / 2));
  for (const auto &c : g.chunks)
    if (c.key.level == g.planet.detail)
      for (int y = 0; y < 64; ++y)
        std::copy_n(c.elevation.begin() + y * 64, 64,
                    out.begin() + (c.key.y * 64 + y) * w + c.key.x * 64);
  return out;
}
void pyramid(geo::GeneratedPlanet &g, std::vector<std::int16_t> fine,
             std::stop_token stop) {
  g.chunks.clear();
  int w = 64 * (2 << g.planet.detail), h = w / 2;
  for (int level = g.planet.detail; level >= 0; --level) {
    check(stop);
    for (int ty = 0; ty < h / 64; ++ty)
      for (int tx = 0; tx < w / 64; ++tx) {
        geo::TerrainChunk c{{level, tx, ty}, {}};
        for (int y = 0; y < 64; ++y)
          std::copy_n(fine.begin() + (ty * 64 + y) * w + tx * 64, 64,
                      c.elevation.begin() + y * 64);
        g.chunks.push_back(c);
      }
    if (!level)
      break;
    std::vector<std::int16_t> coarse(static_cast<std::size_t>(w / 2) * (h / 2));
    for (int y = 0; y < h / 2; ++y)
      for (int x = 0; x < w / 2; ++x) {
        const auto i = static_cast<std::size_t>(2 * y) * w + 2 * x;
        coarse[static_cast<std::size_t>(y) * (w / 2) + x] =
            static_cast<std::int16_t>((static_cast<int>(fine[i]) + fine[i + 1] +
                                       fine[i + w] + fine[i + w + 1]) /
                                      4);
      }
    fine = std::move(coarse);
    w /= 2;
    h /= 2;
  }
  for (const auto &c : g.chunks)
    for (auto elevation : c.elevation)
      if (elevation < -g.planet.depth_m || elevation > g.planet.height_m)
        throw std::runtime_error(
            "A preservação excede os limites de altitude/profundidade "
            "escolhidos; aumente as escalas.");
  geo::validate_terrain_pyramid(g.planet, g.chunks);
}
double segment(Point p, Point a, Point b) {
  const double dx = b.x - a.x, dy = b.y - a.y, den = dx * dx + dy * dy;
  const double t =
      den ? std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / den, 0., 1.)
          : 0.;
  return std::hypot(p.x - a.x - t * dx, p.y - a.y - t * dy);
}
double distance(Point p, const Paths &paths) {
  double d = 1e30;
  for (const auto &part : paths) {
    if (part.size() == 1)
      d = std::min(d, std::hypot(p.x - part[0].x, p.y - part[0].y));
    for (std::size_t j = 1; j < part.size(); ++j)
      d = std::min(d, segment(p, part[j - 1], part[j]));
  }
  return d;
}
} // namespace
geo::GeneratedPlanet load_terrain(const std::filesystem::path &path,
                                  const std::string &id, std::stop_token stop) {
  persistence::SqliteCartographyRepository repo;
  const auto planets = repo.planets(path);
  const auto it = std::find_if(planets.begin(), planets.end(),
                               [&](const auto &p) { return p.id == id; });
  if (it == planets.end())
    throw std::runtime_error("Terreno de origem indisponível.");
  geo::GeneratedPlanet out{*it, {}};
  for (int level = 0; level <= it->detail; ++level) {
    const auto keys = geo::visible_chunks({}, level);
    for (std::size_t at = 0; at < keys.size(); at += 32) {
      check(stop);
      const auto end = std::min(at + 32, keys.size());
      const auto read =
          repo.chunks(path, id,
                      {keys.begin() + static_cast<std::ptrdiff_t>(at),
                       keys.begin() + static_cast<std::ptrdiff_t>(end)});
      out.chunks.insert(out.chunks.end(), read.begin(), read.end());
    }
  }
  geo::validate_terrain_pyramid(out.planet, out.chunks);
  return out;
}
AuthoredResult generate_authored(geo::Planet p, const AuthoringOptions &opt,
                                 const AuthoringInputs &input,
                                 std::stop_token stop) {
  if (p.generator != 3 || opt.exact_copy ||
      !std::isfinite(opt.feather_degrees) || opt.feather_degrees < .1 ||
      opt.feather_degrees > 15)
    throw std::runtime_error("Receita de autoria inválida.");
  if ((opt.preserve_region || opt.guide_vectors) &&
      (!input.region || input.region->geographic || !input.placement.enabled ||
       opt.placement_id != input.placement.id))
    throw std::runtime_error(
        "Escolha uma inserção vetorial local ativa para orientar a geração.");
  const bool preserve = opt.preserve_locks || opt.preserve_region;
  if (preserve && (!input.source || input.source->planet.detail != p.detail ||
                   input.source->planet.radius_m != p.radius_m))
    throw std::runtime_error(
        "Preservação exige o terreno de origem na mesma grade e raio.");
  if (input.source)
    geo::validate_terrain_pyramid(input.source->planet, input.source->chunks);
  if (input.locks.size() > 100)
    throw std::runtime_error("Preservação excede 100 áreas protegidas.");
  for (const auto &lock : input.locks) {
    geo::validate(lock);
    if (!input.source || lock.planet_id != input.source->planet.id)
      throw std::runtime_error("Proteção de outra origem.");
  }
  if ((opt.landform != "mixed" && opt.landform != "cordillera" &&
       opt.landform != "plateau" && opt.landform != "basin") ||
      !std::isfinite(opt.formation_strength) || opt.formation_strength < 0 ||
      opt.formation_strength > 1 || !std::isfinite(opt.formation_heading) ||
      opt.formation_heading < -180 || opt.formation_heading > 180 ||
      !std::isfinite(opt.slope_softening) || opt.slope_softening < 0 ||
      opt.slope_softening > 1 || !std::isfinite(opt.ridge_detail) ||
      opt.ridge_detail < 0 || opt.ridge_detail > 1 ||
      !std::isfinite(opt.talus_strength) || opt.talus_strength < 0 ||
      opt.talus_strength > 1 || !std::isfinite(opt.fluvial_strength) ||
      opt.fluvial_strength < 0 || opt.fluvial_strength > 1 ||
      !std::isfinite(opt.fine_relief) || opt.fine_relief < 0 ||
      opt.fine_relief > 1)
    throw std::runtime_error("Parâmetros da formação de relevo inválidos.");
  AuthoredResult out{geo::generate(p, stop), {}};
  if (opt.landform != "mixed" || opt.slope_softening > 0 ||
      opt.ridge_detail > 0 || opt.talus_strength > 0 || opt.fine_relief > 0) {
    auto fine = grid(out.terrain);
    const int width = 64 * (2 << p.detail), height = width / 2;
    const double heading = opt.formation_heading * rad,
                 phase = static_cast<double>(p.seed % 10007) / 10007 * 2 *
                         std::numbers::pi;
    for (int y = 0; y < height; ++y) {
      check(stop);
      const double latitude = (90 - (y + .5) * 180 / height) * rad;
      for (int x = 0; x < width; ++x) {
        const auto at = static_cast<std::size_t>(y) * width + x;
        if (fine[at] <= 0)
          continue;
        const double n = static_cast<double>(fine[at]) / p.height_m;
        double form = n;
        if (opt.landform == "cordillera") {
          const double longitude = (-180 + (x + .5) * 360 / width) * rad;
          const double axis =
              std::cos(latitude) * (std::cos(longitude) * std::cos(heading) +
                                    std::sin(longitude) * std::sin(heading)) +
              .32 * std::sin(latitude);
          const double ridge =
              std::exp(-std::pow(std::sin(axis * 4.8 + phase) / .24, 2));
          form = .15 * n + .82 * std::pow(n, .6) * (.2 + .8 * ridge);
        } else if (opt.landform == "plateau") {
          form = .36 * smooth((n - .015) / .12) + .28 * smooth((n - .35) / .5) +
                 .015 * n;
        } else if (opt.landform == "basin")
          form = .12 * n + .65 * std::pow(n, 2.2);
        double elevation =
            p.height_m * (n + (form - n) * opt.formation_strength);
        if (opt.ridge_detail > 0) {
          const double longitude = (-180 + (x + .5) * 360 / width) * rad;
          const double u = std::cos(latitude) * std::cos(longitude),
                       v = std::cos(latitude) * std::sin(longitude),
                       z = std::sin(latitude);
          const double branch =
              1 - std::abs(std::sin(u * 21 + phase + std::sin(v * 13 + z * 9)) *
                           std::cos(v * 17 - z * 11 + phase));
          elevation += p.height_m * .24 * n * opt.ridge_detail * (branch - .45);
        }
        if (opt.fine_relief > 0) {
          const double longitude = (-180 + (x + .5) * 360 / width) * rad,
                       u = std::cos(latitude) * std::cos(longitude),
                       v = std::cos(latitude) * std::sin(longitude),
                       z = std::sin(latitude);
          const double frequency = std::min(96., width / 10.);
          const double broad =
              std::sin(u * frequency + phase + std::sin(z * frequency * .37)) *
              std::cos(v * frequency * .91 - z * frequency * .4 + phase);
          const double fine_wave =
              std::sin(u * frequency * 1.9 - v * frequency * .3 - phase) *
              std::cos(z * frequency * 1.7 + v * frequency + phase);
          elevation += p.height_m * .055 * opt.fine_relief * std::sqrt(n) *
                       (.7 * broad + .3 * fine_wave);
        }
        fine[at] = static_cast<std::int16_t>(std::lround(
            std::clamp(elevation, 1., static_cast<double>(p.height_m))));
      }
    }
    for (int pass = 0; pass < 3 && opt.slope_softening > 0; ++pass) {
      check(stop);
      const auto before = fine;
      for (int y = 1; y < height - 1; ++y)
        for (int x = 0; x < width; ++x) {
          const auto i = static_cast<std::size_t>(y) * width + x;
          if (before[i] <= 0)
            continue;
          double sum = before[i], count = 1;
          for (auto j : std::array<std::size_t, 4>{
                   i - width, i + width,
                   static_cast<std::size_t>(y) * width +
                       (x + width - 1) % width,
                   static_cast<std::size_t>(y) * width + (x + 1) % width})
            if (before[j] > 0) {
              sum += before[j];
              ++count;
            }
          fine[i] = static_cast<std::int16_t>(
              std::lround(before[i] + (sum / count - before[i]) *
                                          opt.slope_softening * .5));
        }
    }
    for (int pass = 0; pass < 6 && opt.talus_strength > 0; ++pass) {
      check(stop);
      std::vector<int> delta(fine.size());
      for (int y = 1; y < height - 1; ++y)
        for (int x = 0; x < width; ++x) {
          const auto i = static_cast<std::size_t>(y) * width + x;
          if (fine[i] <= 0)
            continue;
          auto lowest = i;
          for (auto j : std::array<std::size_t, 4>{
                   i - width, i + width,
                   static_cast<std::size_t>(y) * width +
                       (x + width - 1) % width,
                   static_cast<std::size_t>(y) * width + (x + 1) % width})
            if (fine[j] > 0 && fine[j] < fine[lowest])
              lowest = j;
          const double excess =
              fine[i] - fine[lowest] - std::max(120., p.height_m * .015);
          if (excess > 0) {
            const int amount = static_cast<int>(std::floor(std::min(
                excess * .15 * opt.talus_strength, (fine[i] - 1) * .1)));
            delta[i] -= amount;
            delta[lowest] += amount;
          }
        }
      for (std::size_t i = 0; i < fine.size(); ++i)
        fine[i] = static_cast<std::int16_t>(fine[i] + delta[i]);
    }
    pyramid(out.terrain, std::move(fine), stop);
  }
  refine_fluvial_relief(out.terrain, opt.fluvial_strength, stop);
  const int w = 64 * (2 << p.detail), h = w / 2;
  const double cell = std::numbers::pi * static_cast<double>(p.radius_m) / h,
               half_cell = cell * .71;
  const double feather =
      opt.feather_degrees * rad * static_cast<double>(p.radius_m);
  const double support = std::max(2 * cell, 50000.);
  out.report.source_locks_sha256 = locks_hash(input.locks);
  out.report.cell_km = cell / 1000;
  out.report.influence_km = support / 1000;
  if (!preserve && !opt.guide_vectors)
    return out;
  auto fine = grid(out.terrain);
  const auto before = fine;
  const auto source =
      preserve ? grid(*input.source) : std::vector<std::int16_t>{};
  std::vector<Feature> guides;
  if (opt.guide_vectors) {
    std::size_t vertices = 0;
    for (const auto &f : input.region->features) {
      if (f.kind != Kind::City && f.kind != Kind::Bridge &&
          f.kind != Kind::River && f.kind != Kind::Ridge)
        continue;
      validate(*input.region, f);
      guides.push_back(f);
      for (const auto &part : f.paths)
        vertices += part.size();
    }
    if (vertices > 2048)
      throw std::runtime_error(
          "A região excede 2048 vértices orientadores neste corte.");
    out.report.guide_features = guides.size();
  }
  for (int y = 0; y < h; ++y) {
    check(stop);
    for (int x = 0; x < w; ++x) {
      const auto i = static_cast<std::size_t>(y) * w + x;
      const Coordinate c{-180 + (x + .5) * 360 / w, 90 - (y + .5) * 180 / h};
      double keep = 0;
      if (opt.preserve_locks)
        for (const auto &lock : input.locks) {
          const double d =
              geo::distance_m(c, lock.center, p.radius_m) -
              lock.radius_degrees * rad * static_cast<double>(p.radius_m) -
              half_cell;
          keep = std::max(keep, 1 - smooth(d / feather));
        }
      std::optional<Point> local;
      if (input.region && (opt.preserve_region || opt.guide_vectors)) {
        const auto &r = *input.region;
        const auto &placement = input.placement;
        const double extent =
            std::hypot(r.width_m, r.height_m) * placement.scale / 2 + support +
            feather + half_cell;
        if (geo::distance_m(c, placement.anchor, p.radius_m) < extent) {
          try {
            local = to_local(c, r, placement, static_cast<double>(p.radius_m));
          } catch (const std::exception &) {
            throw std::runtime_error(
                "Região de influência fora do domínio local.");
          }
          if (opt.preserve_region) {
            const double dx = std::max({-local->x, local->x - r.width_m, 0.}),
                         dy = std::max({-local->y, local->y - r.height_m, 0.});
            keep = std::max(
                keep,
                1 - smooth((std::hypot(dx, dy) * placement.scale - half_cell) /
                           feather));
          }
        }
      }
      double e = fine[i];
      if (local && opt.guide_vectors) {
        double valley_weight = 0, ridge_weight = 0;
        for (const auto &f : guides) {
          const double d = distance(*local, f.paths) * input.placement.scale;
          // A full-cell core ensures that a sub-cell city/river receives
          // actual lowland support instead of a diluted underwater suggestion.
          const double influence = 1 - smooth((d - cell) / (support - cell));
          if (f.kind == Kind::Ridge)
            ridge_weight = std::max(ridge_weight, influence);
          else
            valley_weight = std::max(valley_weight, influence);
        }
        const double influence = std::max(valley_weight, ridge_weight);
        if (influence > 0) {
          const double ridge_elevation =
              e + (p.height_m * .42 - e) * ridge_weight;
          const double valley_elevation = std::min(180., p.height_m * .04);
          const double directed =
              ridge_elevation +
              (valley_elevation - ridge_elevation) * valley_weight;
          if (keep >= 1 && std::abs(directed - source[i]) > 100)
            ++out.report.conflict_samples;
          e = directed;
          ++out.report.guided_samples;
        }
      }
      if (keep > 0)
        e = e + (source[i] - e) * keep;
      if (keep >= 1) {
        fine[i] = source[i];
        ++out.report.preserved_samples;
      } else
        fine[i] = static_cast<std::int16_t>(
            std::lround(std::clamp(e, -30000., 30000.)));
      if (fine[i] != before[i])
        ++out.report.changed_samples;
    }
  }
  pyramid(out.terrain, std::move(fine), stop);
  return out;
}
std::string locks_hash(const std::vector<geo::TerrainLock> &locks) {
  using V = persistence::json::Value;
  auto ordered = locks;
  std::sort(ordered.begin(), ordered.end(),
            [](const auto &a, const auto &b) { return a.id < b.id; });
  V::Array list;
  for (const auto &lock : ordered)
    list.emplace_back(V::Object{{"id", lock.id},
                                {"planet", lock.planet_id},
                                {"name", lock.name},
                                {"lon", lock.center.longitude},
                                {"lat", lock.center.latitude},
                                {"radius", lock.radius_degrees},
                                {"created", lock.created_at}});
  const auto text = persistence::json::serialize(list, false);
  auto *sha = g_compute_checksum_for_string(G_CHECKSUM_SHA256, text.c_str(),
                                            static_cast<gssize>(text.size()));
  std::string out = sha;
  g_free(sha);
  return out;
}
std::string authoring_recipe(const AuthoringOptions &opt,
                             const AuthoringReport &report) {
  using V = persistence::json::Value;
  return persistence::json::serialize(
      V::Object{
          {"operation", opt.exact_copy ? "exact_fork" : "generation"},
          {"formation_operator_version",
           opt.fine_relief > 0 ? 4
           : opt.fluvial_strength > 0
               ? 3
               : ((opt.ridge_detail > 0 || opt.talus_strength > 0) ? 2 : 1)},
          {"landform", opt.landform},
          {"formation_strength", opt.formation_strength},
          {"formation_heading", opt.formation_heading},
          {"slope_softening", opt.slope_softening},
          {"ridge_detail", opt.ridge_detail},
          {"fine_relief", opt.fine_relief},
          {"fluvial_strength", opt.fluvial_strength},
          {"talus_strength", opt.talus_strength},
          {"preserve_locks", opt.preserve_locks},
          {"preserve_region", opt.preserve_region},
          {"guide_vectors", opt.guide_vectors},
          {"placement", opt.placement_id},
          {"feather_degrees", opt.feather_degrees},
          {"preserved_samples",
           static_cast<std::int64_t>(report.preserved_samples)},
          {"guided_samples", static_cast<std::int64_t>(report.guided_samples)},
          {"preservation_priority_conflicts",
           static_cast<std::int64_t>(report.conflict_samples)},
          {"source_locks_sha256", report.source_locks_sha256},
          {"cell_km", report.cell_km},
          {"influence_km", report.influence_km}},
      false);
}
} // namespace inde::carto

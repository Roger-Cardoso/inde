#include "ecology.hpp"
#include "hydrology.hpp"
#include "inde/persistence/json.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <glib.h>
#include <numbers>
#include <queue>
#include <stdexcept>
namespace inde::carto {
namespace {
constexpr double rad = std::numbers::pi / 180;
void check(std::stop_token stop) {
  if (stop.stop_requested())
    throw std::runtime_error("Geração ecológica cancelada.");
}
double noise(double lon, double lat, std::int64_t seed) {
  const double a = lon * rad, b = lat * rad,
               s = static_cast<double>(seed % 10007) / 1234.;
  return .6 * std::sin(3 * std::cos(b) * std::cos(a) + s) *
             std::cos(4 * std::cos(b) * std::sin(a) - s) +
         .4 * std::sin(5 * std::sin(b) + s);
}
int classify(double t, double rain, double latitude, double elevation,
             double seasonality) {
  if (t < -8)
    return 11;
  if (elevation > 1800 && t < 14)
    return 10;
  if (t < 4)
    return rain > 350 ? 6 : 11;
  if (rain < 250)
    return 13;
  if (latitude > 24 && latitude < 46 && seasonality > .45 && rain < 1000 &&
      t > 10)
    return 12;
  if (t < 18)
    return rain > 900 ? 4 : (rain > 400 ? 8 : 13);
  if (rain > 1600 && seasonality < .72)
    return 1;
  if (rain > 850)
    return 2;
  return rain > 350 ? 7 : 13;
}
double numeric(const persistence::json::Value &v) {
  if (auto *i = std::get_if<std::int64_t>(&v.storage()))
    return static_cast<double>(*i);
  return std::get<double>(v.storage());
}
} // namespace
void validate(const EcologyOptions &o) {
  if (o.version != 1 || !std::isfinite(o.equator_c) || o.equator_c < -20 ||
      o.equator_c > 45 || !std::isfinite(o.moisture) || o.moisture < .1 ||
      o.moisture > 3 || !std::isfinite(o.seasonality) || o.seasonality < 0 ||
      o.seasonality > 1 || !std::isfinite(o.wind_degrees) ||
      o.wind_degrees < -180 || o.wind_degrees > 180 ||
      !std::isfinite(o.orography) || o.orography < 0 || o.orography > 2)
    throw std::runtime_error("Parâmetros ecológicos fora do intervalo.");
}
void validate(const Ecology &e) {
  validate(e.options);
  if (e.width < 128 || e.width > 1024 || e.height != e.width / 2 ||
      (e.width & (e.width - 1)) ||
      e.cells.size() != static_cast<std::size_t>(e.width) * e.height ||
      e.regions.size() > 8192 || e.planet_id.empty() ||
      e.terrain_sha.size() != 64 || e.terrain_revision < 0)
    throw std::runtime_error("Camada ecológica inválida.");
  std::array<bool, 64> defined{};
  for (int id = 0; id <= 14; ++id)
    defined[static_cast<std::size_t>(id)] = true;
  std::array<bool, 64> seen{};
  for (const auto &d : e.definitions) {
    validate(d);
    if (seen[static_cast<std::size_t>(d.id)])
      throw std::runtime_error("Categoria de bioma duplicada.");
    seen[static_cast<std::size_t>(d.id)] = true;
    defined[static_cast<std::size_t>(d.id)] = true;
  }
  if (!e.protected_cells.empty() && e.protected_cells.size() != e.cells.size())
    throw std::runtime_error("Máscara ecológica inválida.");
  std::vector<std::size_t> counts(e.regions.size() + 1);
  std::uint32_t expected_region = 0;
  for (const auto &r : e.regions)
    if (r.id != ++expected_region || !r.cells ||
        !std::isfinite(r.temperature_c) || r.temperature_c < -150 ||
        r.temperature_c > 80 || !std::isfinite(r.rain_mm) || r.rain_mm < 0 ||
        r.rain_mm > 12000 || !r.id || r.id > e.regions.size() || r.biome < 1 ||
        r.biome > 63 || r.name.empty() || r.name.size() > 512 ||
        r.note.size() > 8192 || !std::isfinite(r.area_km2) || r.area_km2 <= 0)
      throw std::runtime_error("Metadados de ecorregião inválidos.");
  for (const auto &c : e.cells) {
    if (c.biome > 63 || !defined[c.biome] || c.region > e.regions.size() ||
        ((c.biome == 0) != (c.region == 0)) || c.temperature10 < -1500 ||
        c.temperature10 > 800 || c.rain_mm > 12000)
      throw std::runtime_error("Célula ecológica inválida.");
    if (c.region) {
      if (e.regions[c.region - 1].id != c.region ||
          e.regions[c.region - 1].biome != c.biome)
        throw std::runtime_error("Identidade ecológica divergente.");
      ++counts[c.region];
    }
  }
  for (const auto &r : e.regions)
    if (counts[r.id] != r.cells)
      throw std::runtime_error("Contagem ecológica divergente.");
}
ClimateField generate_climate(const project::geo::GeneratedPlanet &g,
                              const EcologyOptions &options,
                              std::stop_token stop) {
  validate(options);
  project::geo::validate_terrain_pyramid(g.planet, g.chunks);
  check(stop);
  ClimateField out;
  out.width = 64 * (2 << g.planet.detail);
  out.height = out.width / 2;
  const int w = out.width, h = out.height;
  const auto size = static_cast<std::size_t>(w) * h;
  out.elevation.resize(size);
  auto &dem = out.elevation;
  for (const auto &c : g.chunks)
    if (c.key.level == g.planet.detail)
      for (int y = 0; y < 64; ++y)
        std::copy_n(c.elevation.begin() + 64 * y, 64,
                    dem.begin() + (c.key.y * 64 + y) * w + c.key.x * 64);
  std::vector<int> distance(size, w + h);
  std::queue<std::size_t> pending;
  for (std::size_t i = 0; i < size; ++i)
    if (dem[i] <= 0) {
      distance[i] = 0;
      pending.push(i);
    }
  while (!pending.empty()) {
    const auto i = pending.front();
    pending.pop();
    const int y = static_cast<int>(i / static_cast<std::size_t>(w)),
              x = static_cast<int>(i % static_cast<std::size_t>(w));
    if (!(i % 4096))
      check(stop);
    for (auto n :
         std::array<int, 4>{y * w + (x + w - 1) % w, y * w + (x + 1) % w,
                            y ? static_cast<int>(i) - w : -1,
                            y + 1 < h ? static_cast<int>(i) + w : -1})
      if (n >= 0 && distance[static_cast<std::size_t>(n)] > distance[i] + 1) {
        distance[static_cast<std::size_t>(n)] = distance[i] + 1;
        pending.push(static_cast<std::size_t>(n));
      }
  }
  out.temperature.resize(size);
  out.rain.resize(size);
  const double heading = options.wind_degrees * rad;
  for (int y = 0; y < h; ++y) {
    check(stop);
    const double lat = 90 - (y + .5) * 180 / h, latitude = std::abs(lat);
    for (int x = 0; x < w; ++x) {
      const auto i = static_cast<std::size_t>(y) * w + x;
      if (dem[i] <= 0)
        continue;
      const double lon = -180 + (x + .5) * 360 / w, elevation = dem[i],
                   variation = noise(lon, lat, g.planet.seed);
      const double continental = 1 - std::exp(-distance[i] / 18.0);
      const double t = options.equator_c - 58 * std::pow(latitude / 90., 1.25) -
                       elevation * .0055 -
                       options.seasonality * continental * 4 + variation * 2;
      double barrier = 0, previous = elevation;
      for (int step = 1; step <= 24; ++step) {
        const int px =
                      (x -
                       static_cast<int>(std::lround(step * std::sin(heading))) +
                       2 * w) %
                      w,
                  py = std::clamp(y + static_cast<int>(std::lround(
                                          step * std::cos(heading))),
                                  0, h - 1);
        const double up = dem[static_cast<std::size_t>(py) * w + px];
        barrier = std::max(barrier, (up - elevation) * std::exp(-step / 20.));
        if (step == 1)
          previous = up;
      }
      const double tropical = std::exp(-std::pow(latitude / 18., 2)),
                   temperate = std::exp(-std::pow((latitude - 52) / 18., 2));
      const double belt = .32 + 1.05 * tropical + .65 * temperate;
      const double shadow = std::exp(-std::max(0., barrier) / 1800 *
                                     options.orography),
                   windward =
                       1 + std::clamp((elevation - previous) / 1200., 0., 1.) *
                               options.orography * .7;
      const double rain = std::clamp(
          options.moisture *
              (140 + 1800 * belt * (.25 + .75 * std::exp(-distance[i] / 20.)) *
                         (.9 + .2 * variation)) *
              shadow * windward,
          0., 12000.);
      out.temperature[i] = t;
      out.rain[i] = rain;
    }
  }
  return out;
}
Ecology generate_ecology(const project::geo::GeneratedPlanet &g,
                         const EcologyOptions &options, std::stop_token stop) {
  const auto climate = generate_climate(g, options, stop);
  Ecology out;
  out.width = climate.width;
  out.height = climate.height;
  out.planet_id = g.planet.id;
  out.terrain_revision = g.planet.terrain_revision;
  out.terrain_sha = terrain_hash(g);
  out.options = options;
  out.radius_m = static_cast<double>(g.planet.radius_m);
  const int w = out.width, h = out.height;
  const auto size = climate.elevation.size();
  out.cells.resize(size);
  std::vector<int> keys(size);
  std::queue<std::size_t> pending;
  for (int y = 0; y < h; ++y) {
    check(stop);
    const double latitude = std::abs(90 - (y + .5) * 180 / h);
    for (int x = 0; x < w; ++x) {
      const auto i = static_cast<std::size_t>(y) * w + x;
      if (climate.elevation[i] <= 0)
        continue;
      const auto t = climate.temperature[i], rain = climate.rain[i];
      auto &c = out.cells[i];
      c.temperature10 = static_cast<std::int16_t>(
          std::lround(std::clamp(t, -150., 80.) * 10));
      c.rain_mm = static_cast<std::uint16_t>(std::lround(rain));
      c.biome = static_cast<std::uint8_t>(classify(
          t, rain, latitude, climate.elevation[i], options.seasonality));
      keys[i] = static_cast<int>(c.biome) * 1000 +
                static_cast<int>((t + 150) / 6) * 20 +
                static_cast<int>(rain / 800);
    }
  }
  for (std::size_t initial = 0; initial < size; ++initial) {
    if (!out.cells[initial].biome || out.cells[initial].region)
      continue;
    check(stop);
    EcoRegion region;
    region.id = static_cast<std::uint32_t>(out.regions.size() + 1);
    region.biome = out.cells[initial].biome;
    region.name =
        std::string(
            biome_catalog[static_cast<std::size_t>(region.biome)].name) +
        " · região " + std::to_string(region.id);
    if (region.id > 8192)
      throw std::runtime_error(
          "Mais de 8192 ecorregiões; reduza a fragmentação ecológica.");
    pending.push(initial);
    out.cells[initial].region = region.id;
    double temperature = 0, rain = 0;
    while (!pending.empty()) {
      const auto i = pending.front();
      pending.pop();
      const int y = static_cast<int>(i / static_cast<std::size_t>(w)),
                x = static_cast<int>(i % static_cast<std::size_t>(w));
      const auto &c = out.cells[i];
      const double area = static_cast<double>(g.planet.radius_m) *
                          static_cast<double>(g.planet.radius_m) * 2 *
                          std::numbers::pi / w *
                          (std::sin((90 - y * 180. / h) * rad) -
                           std::sin((90 - (y + 1) * 180. / h) * rad)) /
                          1e6;
      ++region.cells;
      region.area_km2 += area;
      temperature += c.temperature10 * .1 * area;
      rain += c.rain_mm * area;
      for (auto n :
           std::array<int, 4>{y * w + (x + w - 1) % w, y * w + (x + 1) % w,
                              y ? static_cast<int>(i) - w : -1,
                              y + 1 < h ? static_cast<int>(i) + w : -1})
        if (n >= 0) {
          auto &next = out.cells[static_cast<std::size_t>(n)];
          if (next.biome && !next.region &&
              keys[static_cast<std::size_t>(n)] == keys[initial]) {
            next.region = region.id;
            pending.push(static_cast<std::size_t>(n));
          }
        }
    }
    region.temperature_c = temperature / region.area_km2;
    region.rain_mm = rain / region.area_km2;
    out.regions.push_back(std::move(region));
  }
  validate(out);
  return out;
}
std::string ecology_options_json(const EcologyOptions &o) {
  validate(o);
  using V = persistence::json::Value;
  return persistence::json::serialize(
      V::Object{{"version", o.version},
                {"equator_c", o.equator_c},
                {"moisture", o.moisture},
                {"seasonality", o.seasonality},
                {"wind_degrees", o.wind_degrees},
                {"orography", o.orography}},
      false);
}
EcologyOptions ecology_options_from_json(const std::string &s) {
  auto v = persistence::json::parse(s);
  EcologyOptions o{numeric(v.at("equator_c")),
                   numeric(v.at("moisture")),
                   numeric(v.at("seasonality")),
                   numeric(v.at("wind_degrees")),
                   numeric(v.at("orography")),
                   static_cast<int>(v.at("version").as_integer())};
  validate(o);
  return o;
}
std::vector<std::uint8_t> encode_ecology_cells(const Ecology &e) {
  validate(e);
  std::vector<std::uint8_t> out;
  out.reserve(e.cells.size() * 9);
  for (const auto &c : e.cells) {
    const auto t = static_cast<std::uint16_t>(c.temperature10);
    out.push_back(static_cast<std::uint8_t>(t & 255));
    out.push_back(static_cast<std::uint8_t>(t >> 8));
    out.push_back(static_cast<std::uint8_t>(c.rain_mm & 255));
    out.push_back(static_cast<std::uint8_t>(c.rain_mm >> 8));
    out.push_back(c.biome);
    for (int n = 0; n < 4; ++n)
      out.push_back(static_cast<std::uint8_t>((c.region >> (8 * n)) & 255));
  }
  return out;
}
void decode_ecology_cells(Ecology &e, const std::vector<std::uint8_t> &bytes) {
  if (e.width < 128 || e.width > 1024 || e.height != e.width / 2 ||
      bytes.size() != static_cast<std::size_t>(e.width) * e.height * 9)
    throw std::runtime_error("Bloco ecológico inválido.");
  e.cells.clear();
  e.cells.reserve(bytes.size() / 9);
  for (std::size_t i = 0; i < bytes.size(); i += 9) {
    std::uint32_t region = 0;
    for (int n = 0; n < 4; ++n)
      region |=
          static_cast<std::uint32_t>(bytes[i + 5 + static_cast<std::size_t>(n)])
          << (8 * n);
    e.cells.push_back(
        {static_cast<std::int16_t>(
             static_cast<std::uint16_t>(bytes[i]) |
             (static_cast<std::uint16_t>(bytes[i + 1]) << 8)),
         static_cast<std::uint16_t>(
             bytes[i + 2] | (static_cast<std::uint16_t>(bytes[i + 3]) << 8)),
         bytes[i + 4], region});
  }
}
std::string ecology_hash(const Ecology &e) {
  auto bytes = encode_ecology_cells(e);
  auto *sha = g_compute_checksum_for_data(G_CHECKSUM_SHA256, bytes.data(),
                                          bytes.size());
  std::string out = sha;
  g_free(sha);
  return out;
}
const EcoCell *ecology_at(const Ecology &e, project::geo::Coordinate c) {
  project::geo::validate(c);
  if (e.cells.empty())
    return nullptr;
  const auto x = std::clamp(
                 static_cast<int>(
                     (project::geo::normalize_longitude(c.longitude) + 180) /
                     360 * e.width),
                 0, e.width - 1),
             y = std::clamp(
                 static_cast<int>((90 - c.latitude) / 180 * e.height), 0,
                 e.height - 1);
  return &e.cells[static_cast<std::size_t>(y) * e.width + x];
}
} // namespace inde::carto

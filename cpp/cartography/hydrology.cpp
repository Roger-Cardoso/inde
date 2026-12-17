#include "hydrology.hpp"
#include "inde/persistence/json.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <glib.h>
#include <limits>
#include <map>
#include <numbers>
#include <numeric>
#include <queue>
#include <set>
#include <tuple>
namespace inde::carto {
namespace {
using V = persistence::json::Value;
constexpr double rad = std::numbers::pi / 180;
void check(std::stop_token s) {
  if (s.stop_requested())
    throw std::runtime_error("Geração hidrográfica cancelada.");
}
std::vector<int> neighbors(int i, int w, int h) {
  std::vector<int> out;
  const int x = i % w, y = i / w;
  for (int dy = -1; dy <= 1; ++dy)
    for (int dx = -1; dx <= 1; ++dx)
      if ((dx || dy) && y + dy >= 0 && y + dy < h)
        out.push_back((y + dy) * w + (x + dx + w) % w);
  return out;
}
double area(int y, int w, int h, double radius) {
  return radius * radius * 2 * std::numbers::pi / w *
         (std::sin((90 - y * 180. / h) * rad) -
          std::sin((90 - (y + 1) * 180. / h) * rad)) /
         1e6;
}
std::vector<int> topology(const std::vector<HydroCell> &cells) {
  std::vector<int> incoming(cells.size());
  for (const auto &c : cells)
    if (c.receiver >= 0) {
      if (static_cast<std::size_t>(c.receiver) >= cells.size())
        throw std::runtime_error("Destino hidrográfico fora da grade.");
      ++incoming[static_cast<std::size_t>(c.receiver)];
    }
  std::queue<int> queue;
  for (std::size_t i = 0; i < incoming.size(); ++i)
    if (!incoming[i])
      queue.push(static_cast<int>(i));
  std::vector<int> order;
  order.reserve(cells.size());
  while (!queue.empty()) {
    int i = queue.front();
    queue.pop();
    order.push_back(i);
    int j = cells[static_cast<std::size_t>(i)].receiver;
    if (j >= 0 && !--incoming[static_cast<std::size_t>(j)])
      queue.push(j);
  }
  if (order.size() != cells.size())
    throw std::runtime_error("A rede de drenagem contém um ciclo.");
  return order;
}
std::vector<int> line_cells(const Hydrology &h, const Paths &paths) {
  std::vector<int> out;
  for (const auto &p : paths)
    for (std::size_t n = 0; n < p.size(); ++n) {
      const auto a = p[n], b = p[n ? n - 1 : n];
      double dx = project::geo::normalize_longitude(a.x - b.x);
      const double dy = a.y - b.y;
      const int steps = std::clamp(
          static_cast<int>(std::ceil(std::max(std::abs(dx) * h.width / 360,
                                              std::abs(dy) * h.height / 180) *
                                     2)),
          1, 4096);
      for (int k = 0; k <= steps; ++k) {
        const double t = static_cast<double>(k) / steps;
        const int cell = static_cast<int>(
            hydro_index(h, {project::geo::normalize_longitude(b.x + dx * t),
                            std::clamp(b.y + dy * t, -90., 90.)}));
        if (out.empty() || out.back() != cell)
          out.push_back(cell);
      }
    }
  return out;
}
double num(const V &v) {
  if (auto *i = std::get_if<std::int64_t>(&v.storage()))
    return static_cast<double>(*i);
  return std::get<double>(v.storage());
}
std::int64_t integer(std::uint32_t v) { return static_cast<std::int64_t>(v); }
} // namespace
void validate(const HydroOptions &o) {
  validate(o.climate);
  if ((o.version != 1 && o.version != 2) || !std::isfinite(o.stream_area_km2) ||
      o.stream_area_km2 < 100 || o.stream_area_km2 > 1e7 ||
      !std::isfinite(o.runoff) || o.runoff < .01 || o.runoff > 1 ||
      !std::isfinite(o.lake_depth_m) || o.lake_depth_m < 1 ||
      o.lake_depth_m > 3000 || !std::isfinite(o.closed_rain_mm) ||
      o.closed_rain_mm < 0 || o.closed_rain_mm > 3000 ||
      !std::isfinite(o.seasonality) || o.seasonality < 0 || o.seasonality > 1)
    throw std::runtime_error("Parâmetros de hidrografia inválidos.");
}
void validate(const Hydrology &h) {
  validate(h.options);
  if (h.width < 128 || h.width > 1024 || h.height != h.width / 2 ||
      (h.width & (h.width - 1)) ||
      h.cells.size() != static_cast<std::size_t>(h.width) * h.height ||
      h.terrain_sha.size() != 64 || h.planet_id.empty() ||
      h.terrain_revision < 0 || h.guides.size() > 128 ||
      h.lakes.size() > 8192 || h.reaches.size() > 65536)
    throw std::runtime_error("Camada hidrográfica inválida.");
  std::set<std::string> ids;
  for (const auto &g : h.guides) {
    if (g.uid.empty() || !ids.insert(g.uid).second || g.name.empty() ||
        g.name.size() > 512 || g.note.size() > 8192 ||
        (g.mode != "guide" && g.mode != "fixed" && g.mode != "information") ||
        !std::isfinite(g.level_m) || g.level_m < 0 || g.level_m > 30000)
      throw std::runtime_error("Orientação hidrográfica inválida.");
    std::size_t count = 0;
    for (const auto &p : g.paths) {
      count += p.size();
      for (const auto &pt : p)
        project::geo::validate(Coordinate{pt.x, pt.y});
    }
    if (count < static_cast<std::size_t>(g.lake ? 3 : 2) || count > 4096)
      throw std::runtime_error("Traçado hidrográfico exige 2 pontos para rio "
                               "ou 3 para lago, até 4096.");
  }
  for (std::size_t i = 0; i < h.cells.size(); ++i) {
    const auto &c = h.cells[i];
    if (c.receiver < -1 || c.receiver == static_cast<std::int32_t>(i) ||
        !std::isfinite(c.area_km2) || c.area_km2 < 0 ||
        !std::isfinite(c.flow_m3s) || c.flow_m3s < 0 ||
        c.lake > h.lakes.size() || c.basin > h.cells.size() || c.order > 32)
      throw std::runtime_error("Célula de drenagem inválida.");
  }
  topology(h.cells);
  for (std::size_t i = 0; i < h.lakes.size(); ++i)
    if (h.lakes[i].id != i + 1 || !std::isfinite(h.lakes[i].area_km2) ||
        h.lakes[i].area_km2 <= 0 || !std::isfinite(h.lakes[i].level_m))
      throw std::runtime_error("Lago inválido.");
  for (const auto &r : h.reaches) {
    if (!r.id || r.cells.size() < 2 || r.cells.size() > h.cells.size() ||
        !std::isfinite(r.flow_m3s) || r.flow_m3s < 0 ||
        !std::isfinite(r.dry_flow_m3s) || r.dry_flow_m3s < 0 ||
        !std::isfinite(r.length_km) || r.length_km < 0)
      throw std::runtime_error("Trecho hidrográfico inválido.");
    for (auto i : r.cells)
      if (i >= h.cells.size())
        throw std::runtime_error("Trecho fora da grade.");
  }
}
std::size_t hydro_index(const Hydrology &h, Coordinate c) {
  project::geo::validate(c);
  const int x = std::clamp(
                static_cast<int>(
                    (project::geo::normalize_longitude(c.longitude) + 180) /
                    360 * h.width),
                0, h.width - 1),
            y = std::clamp(static_cast<int>((90 - c.latitude) / 180 * h.height),
                           0, h.height - 1);
  return static_cast<std::size_t>(y) * h.width + x;
}
Coordinate hydro_coordinate(const Hydrology &h, std::size_t i) {
  return {
      -180 + (static_cast<double>(i % static_cast<std::size_t>(h.width)) + .5) *
                 360 / h.width,
      90 - (static_cast<double>(i / static_cast<std::size_t>(h.width)) + .5) *
               180 / h.height};
}
Hydrology generate_hydrology(const project::geo::GeneratedPlanet &terrain,
                             const HydroOptions &o,
                             const std::vector<HydroGuide> &guides,
                             std::stop_token stop) {
  validate(o);
  check(stop);
  const auto climate = generate_climate(terrain, o.climate, stop);
  Hydrology h;
  h.width = climate.width;
  h.height = climate.height;
  h.planet_id = terrain.planet.id;
  h.terrain_revision = terrain.planet.terrain_revision;
  h.terrain_sha = terrain_hash(terrain);
  h.options = o;
  h.guides = guides;
  const auto size = climate.elevation.size();
  h.cells.resize(size);
  validate(h);
  auto dem = climate.elevation;
  const auto original = dem;
  // Authorial guides condition a working surface only. Terrain changes remain a
  // separate C02 preview.
  for (const auto &g : guides) {
    check(stop);
    if (g.mode == "information" || g.lake)
      continue;
    auto line = line_cells(h, g.paths);
    double previous = 30000;
    std::size_t cuts = 0;
    for (auto at : line) {
      auto &z = dem[static_cast<std::size_t>(at)];
      if (z <= 0)
        continue;
      const double target =
          std::max(1., std::min(static_cast<double>(z), previous - 1));
      if (target < z)
        ++cuts;
      z = static_cast<std::int16_t>(target);
      previous = target;
    }
    if (cuts)
      h.conflicts.push_back(
          g.name + ": o traçado condiciona " + std::to_string(cuts) +
          " amostras; confira a prévia de ajuste do terreno.");
  }
  using Node = std::tuple<int, double, int>;
  std::priority_queue<Node, std::vector<Node>, std::greater<>> queue;
  std::vector<bool> settled(size);
  std::vector<int> levels(size, 32767);
  std::vector<double> cost(size, std::numeric_limits<double>::infinity());
  bool sea = false;
  for (std::size_t i = 0; i < size; ++i) {
    h.cells[i].surface_m = dem[i];
    if (dem[i] <= 0) {
      sea = true;
      levels[i] = dem[i];
      cost[i] = 0;
      bool coast = false;
      for (int j : neighbors(static_cast<int>(i), h.width, h.height))
        if (dem[static_cast<std::size_t>(j)] > 0)
          coast = true;
      if (coast)
        queue.emplace(dem[i], 0., static_cast<int>(i));
      else
        settled[i] = true;
    }
  }
  if (!sea) {
    const auto i = static_cast<int>(std::min_element(dem.begin(), dem.end()) -
                                    dem.begin());
    levels[static_cast<std::size_t>(i)] = dem[static_cast<std::size_t>(i)];
    cost[static_cast<std::size_t>(i)] = 0;
    queue.emplace(levels[static_cast<std::size_t>(i)], 0., i);
  }
  while (!queue.empty()) {
    auto [level, distance, i] = queue.top();
    queue.pop();
    const auto at = static_cast<std::size_t>(i);
    if (settled[at] || levels[at] != level || distance != cost[at])
      continue;
    settled[at] = true;
    if (!(i % 4096))
      check(stop);
    for (int j : neighbors(i, h.width, h.height)) {
      const auto k = static_cast<std::size_t>(j);
      if (settled[k] || dem[k] <= 0)
        continue;
      const int next = std::max(level, static_cast<int>(dem[k]));
      const auto hash = static_cast<std::uint32_t>(j) * 2654435761U +
                        static_cast<std::uint32_t>(terrain.planet.seed);
      const double step = project::geo::distance_m(hydro_coordinate(h, at),
                                                   hydro_coordinate(h, k),
                                                   terrain.planet.radius_m) /
                          1000.;
      const double next_cost =
          next == level ? distance + step * (.95 + (hash & 255) / 2550.) : 0.;
      if (next < levels[k] || (next == levels[k] && next_cost < cost[k])) {
        levels[k] = next;
        cost[k] = next_cost;
        h.cells[k].surface_m = static_cast<std::int16_t>(next);
        h.cells[k].receiver = i;
        queue.emplace(next, next_cost, j);
      }
    }
  }
  // Outside filled flats, select the steepest descending neighbor in metric
  // distance.
  for (std::size_t i = 0; i < size; ++i)
    if (dem[i] > 0 && h.cells[i].surface_m == dem[i]) {
      double slope = 0;
      int receiver = h.cells[i].receiver;
      for (int j : neighbors(static_cast<int>(i), h.width, h.height)) {
        const auto k = static_cast<std::size_t>(j);
        const int drop = h.cells[i].surface_m - h.cells[k].surface_m;
        if (drop <= 0)
          continue;
        const double length = project::geo::distance_m(hydro_coordinate(h, i),
                                                       hydro_coordinate(h, k),
                                                       terrain.planet.radius_m);
        const double candidate = drop / std::max(1., length);
        if (candidate > slope) {
          slope = candidate;
          receiver = j;
        }
      }
      h.cells[i].receiver = receiver;
    }
  std::vector<bool> scanned(size);
  for (std::size_t first = 0; first < size; ++first) {
    if (scanned[first] || dem[first] <= 0 ||
        h.cells[first].surface_m - dem[first] < o.lake_depth_m)
      continue;
    check(stop);
    std::vector<int> cells;
    std::queue<int> pending;
    pending.push(static_cast<int>(first));
    scanned[first] = true;
    while (!pending.empty()) {
      const int i = pending.front();
      pending.pop();
      cells.push_back(i);
      for (int j : neighbors(i, h.width, h.height)) {
        const auto k = static_cast<std::size_t>(j);
        if (!scanned[k] && dem[k] > 0 &&
            h.cells[k].surface_m - dem[k] >= o.lake_depth_m &&
            std::abs(h.cells[k].surface_m - h.cells[first].surface_m) <= 1) {
          scanned[k] = true;
          pending.push(j);
        }
      }
    }
    if (cells.size() < 3)
      continue;
    if (h.lakes.size() >= 8192)
      throw std::runtime_error(
          "Mais de 8192 lagos: aumente a profundidade mínima.");
    HydroLake lake;
    lake.id = static_cast<std::uint32_t>(h.lakes.size() + 1);
    lake.level_m = h.cells[first].surface_m;
    double rain = 0;
    int sink = cells.front();
    for (int i : cells) {
      auto &c = h.cells[static_cast<std::size_t>(i)];
      c.lake = lake.id;
      const auto a = area(i / h.width, h.width, h.height,
                          static_cast<double>(terrain.planet.radius_m));
      lake.area_km2 += a;
      rain += climate.rain[static_cast<std::size_t>(i)] * a;
      if (dem[static_cast<std::size_t>(i)] <
          dem[static_cast<std::size_t>(sink)])
        sink = i;
    }
    lake.closed = o.closed_basins && rain / lake.area_km2 < o.closed_rain_mm;
    if (lake.closed) {
      std::set<int> remaining(cells.begin(), cells.end());
      remaining.erase(sink);
      pending.push(sink);
      h.cells[static_cast<std::size_t>(sink)].receiver = -1;
      while (!pending.empty()) {
        const int i = pending.front();
        pending.pop();
        for (int j : neighbors(i, h.width, h.height))
          if (remaining.erase(j)) {
            h.cells[static_cast<std::size_t>(j)].receiver = i;
            pending.push(j);
          }
      }
    }
    h.lakes.push_back(lake);
  }
  // Explicit authored lakes can preserve a basin and a water level at this grid
  // scale.
  for (const auto &g : guides)
    if (g.lake && g.mode != "information") {
      Ecology shape;
      shape.width = h.width;
      shape.height = h.height;
      auto mask = ecology_polygon(shape, g.paths.front());
      if (o.version >= 2)
        for (std::size_t ring = 1; ring < g.paths.size(); ++ring) {
          const auto part = ecology_polygon(shape, g.paths[ring]);
          for (std::size_t i = 0; i < mask.size(); ++i)
            mask[i] = static_cast<std::uint8_t>(mask[i] != part[i]);
        }
      HydroLake lake;
      lake.id = static_cast<std::uint32_t>(h.lakes.size() + 1);
      lake.level_m = g.level_m;
      lake.closed = g.closed;
      std::vector<int> affected;
      for (std::size_t i = 0; i < size; ++i)
        if (mask[i] && original[i] > 0) {
          affected.push_back(static_cast<int>(i));
          lake.area_km2 +=
              area(static_cast<int>(i) / h.width, h.width, h.height,
                   static_cast<double>(terrain.planet.radius_m));
          if (g.level_m > 0 && original[i] > g.level_m)
            h.conflicts.push_back(
                g.name + ": cota do lago abaixo do relevo na amostra " +
                std::to_string(i) +
                "; preserve como exceção ou ajuste o terreno.");
        }
      if (affected.empty()) {
        h.conflicts.push_back(g.name +
                              ": lago menor que a grade ou fora de terra; "
                              "vetor preservado, sem inventar detalhe local.");
        continue;
      }
      if (g.level_m == 0)
        lake.level_m =
            h.cells[static_cast<std::size_t>(affected.front())].surface_m;
      for (int i : affected)
        h.cells[static_cast<std::size_t>(i)].lake = lake.id;
      if (g.closed) {
        const auto old = h.cells;
        std::set<int> remaining(affected.begin(), affected.end());
        const int sink = *remaining.begin();
        remaining.erase(sink);
        std::queue<int> pending;
        pending.push(sink);
        h.cells[static_cast<std::size_t>(sink)].receiver = -1;
        while (!pending.empty()) {
          int i = pending.front();
          pending.pop();
          for (int j : neighbors(i, h.width, h.height))
            if (remaining.erase(j)) {
              h.cells[static_cast<std::size_t>(j)].receiver = i;
              pending.push(j);
            }
        }
        for (int i : remaining)
          h.cells[static_cast<std::size_t>(i)].receiver = -1;
        try {
          topology(h.cells);
        } catch (...) {
          for (std::size_t i = 0; i < size; ++i)
            h.cells[i].receiver = old[i].receiver;
          h.conflicts.push_back(
              g.name +
              ": fechamento provocaria ciclo; topologia anterior conservada.");
        }
      }
      h.lakes.push_back(lake);
    }
  std::vector<double> lake_areas(h.lakes.size() + 1);
  for (std::size_t i = 0; i < size; ++i)
    if (h.cells[i].lake)
      lake_areas[h.cells[i].lake] +=
          area(static_cast<int>(i) / h.width, h.width, h.height,
               static_cast<double>(terrain.planet.radius_m));
  std::vector<std::uint32_t> lake_ids(h.lakes.size() + 1);
  std::vector<HydroLake> retained;
  for (auto lake : h.lakes)
    if (lake_areas[lake.id] > 0) {
      const auto old = lake.id;
      lake.id = static_cast<std::uint32_t>(retained.size() + 1);
      lake.area_km2 = lake_areas[old];
      lake_ids[old] = lake.id;
      retained.push_back(lake);
    }
  for (auto &c : h.cells)
    if (c.lake)
      c.lake = lake_ids[c.lake];
  h.lakes = std::move(retained);
  // Fixed courses preserve their sampled sequence when it can join the DAG.
  for (const auto &g : guides)
    if (!g.lake && g.mode == "fixed") {
      const auto line = line_cells(h, g.paths);
      std::map<int, int> before;
      for (std::size_t n = 1; n < line.size(); ++n) {
        const int i = line[n - 1];
        if (original[static_cast<std::size_t>(i)] <= 0)
          continue;
        before.try_emplace(i, h.cells[static_cast<std::size_t>(i)].receiver);
        h.cells[static_cast<std::size_t>(i)].receiver = line[n];
      }
      try {
        topology(h.cells);
      } catch (...) {
        for (auto [i, j] : before)
          h.cells[static_cast<std::size_t>(i)].receiver = j;
        h.conflicts.push_back(g.name + ": curso fixo fecharia um ciclo; vetor "
                                       "preservado como exceção autoral.");
      }
    }
  const auto order = topology(h.cells);
  std::vector<int> incoming(size), maximum(size), ties(size);
  for (std::size_t i = 0; i < size; ++i) {
    auto &c = h.cells[i];
    const auto a = original[i] > 0
                       ? area(static_cast<int>(i) / h.width, h.width, h.height,
                              static_cast<double>(terrain.planet.radius_m))
                       : 0.;
    c.area_km2 = static_cast<float>(a);
    c.flow_m3s =
        static_cast<float>(a * climate.rain[i] * o.runoff * 1000 / 31557600.);
    if (c.receiver >= 0)
      ++incoming[static_cast<std::size_t>(c.receiver)];
  }
  for (int i : order) {
    auto &c = h.cells[static_cast<std::size_t>(i)];
    c.order = static_cast<std::uint8_t>(
        std::clamp(maximum[static_cast<std::size_t>(i)] +
                       (ties[static_cast<std::size_t>(i)] >= 2 ? 1 : 0),
                   1, 32));
    if (c.receiver >= 0) {
      const auto j = static_cast<std::size_t>(c.receiver);
      auto &down = h.cells[j];
      down.area_km2 += c.area_km2;
      down.flow_m3s += c.flow_m3s;
      if (c.order > maximum[j]) {
        maximum[j] = c.order;
        ties[j] = 1;
      } else if (c.order == maximum[j])
        ++ties[j];
    }
  }
  for (auto it = order.rbegin(); it != order.rend(); ++it) {
    const auto i = static_cast<std::size_t>(*it);
    auto &c = h.cells[i];
    c.basin = c.receiver < 0
                  ? static_cast<std::uint32_t>(i + 1)
                  : h.cells[static_cast<std::size_t>(c.receiver)].basin;
  }
  std::vector<bool> stream(size);
  std::vector<int> tributaries(size);
  for (std::size_t i = 0; i < size; ++i)
    stream[i] = original[i] > 0 && h.cells[i].area_km2 >= o.stream_area_km2;
  for (std::size_t i = 0; i < size; ++i)
    if (stream[i] && h.cells[i].receiver >= 0)
      ++tributaries[static_cast<std::size_t>(h.cells[i].receiver)];
  for (std::size_t start = 0; start < size; ++start)
    if (stream[start] && tributaries[start] != 1) {
      HydroReach reach;
      reach.id = static_cast<std::uint32_t>(h.reaches.size() + 1);
      reach.cells.push_back(static_cast<std::uint32_t>(start));
      int current = static_cast<int>(start);
      for (std::size_t n = 0; n < size; ++n) {
        const auto next = h.cells[static_cast<std::size_t>(current)].receiver;
        if (next < 0)
          break;
        reach.length_km +=
            project::geo::distance_m(
                hydro_coordinate(h, static_cast<std::size_t>(current)),
                hydro_coordinate(h, static_cast<std::size_t>(next)),
                terrain.planet.radius_m) /
            1000;
        reach.cells.push_back(static_cast<std::uint32_t>(next));
        current = next;
        if (!stream[static_cast<std::size_t>(current)] ||
            tributaries[static_cast<std::size_t>(current)] != 1)
          break;
      }
      if (reach.cells.size() < 2)
        continue;
      const auto &end = h.cells[reach.cells[reach.cells.size() - 2]];
      reach.basin = end.basin;
      reach.order = end.order;
      reach.flow_m3s = end.flow_m3s;
      reach.dry_flow_m3s = reach.flow_m3s * (1 - .9 * o.seasonality);
      reach.area_km2 = end.area_km2;
      h.reaches.push_back(std::move(reach));
    }
  if (h.conflicts.size() > 256) {
    h.conflicts.resize(256);
    h.conflicts.back() = "Demais conflitos resumidos; ajuste a cota ou o "
                         "traçado antes de aplicar.";
  }
  validate(h);
  return h;
}
std::vector<std::uint8_t> encode_hydrology(const Hydrology &h) {
  validate(h);
  std::vector<std::uint8_t> out;
  out.reserve(h.cells.size() * 23);
  auto put = [&](std::uint32_t v, int bytes) {
    for (int n = 0; n < bytes; ++n)
      out.push_back(static_cast<std::uint8_t>(v >> (8 * n)));
  };
  for (const auto &c : h.cells) {
    put(std::bit_cast<std::uint32_t>(c.receiver), 4);
    put(std::bit_cast<std::uint32_t>(c.area_km2), 4);
    put(std::bit_cast<std::uint32_t>(c.flow_m3s), 4);
    put(static_cast<std::uint16_t>(c.surface_m), 2);
    put(c.lake, 4);
    put(c.basin, 4);
    put(c.order, 1);
  }
  return out;
}
void decode_hydrology(Hydrology &h, const std::vector<std::uint8_t> &raw) {
  if (h.width < 128 || h.width > 1024 || h.height != h.width / 2 ||
      raw.size() != static_cast<std::size_t>(h.width) * h.height * 23)
    throw std::runtime_error("Bloco hidrográfico inválido.");
  std::size_t at = 0;
  auto get = [&](int bytes) {
    std::uint32_t v = 0;
    for (int n = 0; n < bytes; ++n)
      v |= static_cast<std::uint32_t>(raw[at++]) << (8 * n);
    return v;
  };
  h.cells.resize(raw.size() / 23);
  for (auto &c : h.cells) {
    c.receiver = std::bit_cast<std::int32_t>(get(4));
    c.area_km2 = std::bit_cast<float>(get(4));
    c.flow_m3s = std::bit_cast<float>(get(4));
    c.surface_m = static_cast<std::int16_t>(get(2));
    c.lake = get(4);
    c.basin = get(4);
    c.order = static_cast<std::uint8_t>(get(1));
  }
}
std::string hydrology_hash(const Hydrology &h) {
  const auto raw = encode_hydrology(h);
  auto *s =
      g_compute_checksum_for_data(G_CHECKSUM_SHA256, raw.data(), raw.size());
  std::string out = s;
  g_free(s);
  return out;
}
std::string hydro_metadata(const Hydrology &h) {
  V::Array guides, lakes, reaches, conflicts;
  for (const auto &g : h.guides)
    guides.emplace_back(V::Object{{"uid", g.uid},
                                  {"name", g.name},
                                  {"note", g.note},
                                  {"paths", encode_paths(g.paths)},
                                  {"lake", g.lake},
                                  {"protected", g.protected_area},
                                  {"closed", g.closed},
                                  {"seasonal", g.seasonal},
                                  {"mode", g.mode},
                                  {"level", g.level_m}});
  for (const auto &l : h.lakes)
    lakes.emplace_back(V::Object{{"id", integer(l.id)},
                                 {"area", l.area_km2},
                                 {"level", l.level_m},
                                 {"closed", l.closed}});
  for (const auto &r : h.reaches) {
    V::Array cells;
    for (auto i : r.cells)
      cells.emplace_back(integer(i));
    reaches.emplace_back(V::Object{{"id", integer(r.id)},
                                   {"basin", integer(r.basin)},
                                   {"cells", cells},
                                   {"order", static_cast<int>(r.order)},
                                   {"flow", r.flow_m3s},
                                   {"dry_flow", r.dry_flow_m3s},
                                   {"area", r.area_km2},
                                   {"length", r.length_km}});
  }
  for (const auto &c : h.conflicts)
    conflicts.emplace_back(c);
  const auto &o = h.options;
  auto result = persistence::json::serialize(
      V::Object{{"guides", guides},
                {"lakes", lakes},
                {"reaches", reaches},
                {"conflicts", conflicts},
                {"stream_area", o.stream_area_km2},
                {"runoff", o.runoff},
                {"lake_depth", o.lake_depth_m},
                {"closed_rain", o.closed_rain_mm},
                {"closed_basins", o.closed_basins},
                {"seasonality", o.seasonality},
                {"version", o.version},
                {"climate", ecology_options_json(o.climate)}},
      false);
  if (result.size() > 32 * 1024 * 1024)
    throw std::runtime_error("Metadados hidrográficos excedem 32 MiB.");
  return result;
}
void read_hydro_metadata(Hydrology &h, const std::string &s) {
  if (s.size() > 32 * 1024 * 1024)
    throw std::runtime_error("Metadados hidrográficos excessivos.");
  const auto v = persistence::json::parse(s);
  auto &o = h.options;
  o.stream_area_km2 = num(v.at("stream_area"));
  o.runoff = num(v.at("runoff"));
  o.lake_depth_m = num(v.at("lake_depth"));
  o.closed_rain_mm = num(v.at("closed_rain"));
  o.closed_basins = v.at("closed_basins").as_boolean();
  o.seasonality = num(v.at("seasonality"));
  o.version = static_cast<int>(v.at("version").as_integer());
  o.climate = ecology_options_from_json(v.at("climate").as_string());
  for (const auto &x : v.at("guides").as_array()) {
    HydroGuide g;
    g.uid = x.at("uid").as_string();
    g.name = x.at("name").as_string();
    g.note = x.at("note").as_string();
    g.paths = decode_paths(x.at("paths").as_string());
    g.lake = x.at("lake").as_boolean();
    g.protected_area = x.at("protected").as_boolean();
    g.closed = x.at("closed").as_boolean();
    g.seasonal = x.at("seasonal").as_boolean();
    g.mode = x.at("mode").as_string();
    g.level_m = num(x.at("level"));
    h.guides.push_back(std::move(g));
  }
  for (const auto &x : v.at("lakes").as_array())
    h.lakes.push_back({static_cast<std::uint32_t>(x.at("id").as_integer()),
                       num(x.at("area")), num(x.at("level")),
                       x.at("closed").as_boolean()});
  for (const auto &x : v.at("reaches").as_array()) {
    HydroReach r;
    r.id = static_cast<std::uint32_t>(x.at("id").as_integer());
    r.basin = static_cast<std::uint32_t>(x.at("basin").as_integer());
    r.order = static_cast<std::uint8_t>(x.at("order").as_integer());
    r.flow_m3s = num(x.at("flow"));
    r.dry_flow_m3s = num(x.at("dry_flow"));
    r.area_km2 = num(x.at("area"));
    r.length_km = num(x.at("length"));
    for (const auto &i : x.at("cells").as_array())
      r.cells.push_back(static_cast<std::uint32_t>(i.as_integer()));
    h.reaches.push_back(std::move(r));
  }
  for (const auto &x : v.at("conflicts").as_array())
    h.conflicts.push_back(x.as_string());
}
project::geo::TerrainPatch
hydro_terrain_patch(const project::geo::GeneratedPlanet &terrain,
                    const Hydrology &h) {
  if (terrain.planet.id != h.planet_id ||
      terrain.planet.terrain_revision != h.terrain_revision ||
      terrain_hash(terrain) != h.terrain_sha)
    throw std::runtime_error("Relevo não corresponde à hidrografia.");
  auto generated = terrain;
  const int w = h.width;
  std::vector<std::int16_t> fine(h.cells.size());
  for (const auto &c : terrain.chunks)
    if (c.key.level == terrain.planet.detail)
      for (int y = 0; y < 64; ++y)
        std::copy_n(c.elevation.begin() + 64 * y, 64,
                    fine.begin() + (c.key.y * 64 + y) * w + c.key.x * 64);
  const auto original_fine = fine;
  for (const auto &g : h.guides)
    if (g.mode != "information") {
      if (!g.lake) {
        double previous = 30000;
        for (int i : line_cells(h, g.paths)) {
          auto &z = fine[static_cast<std::size_t>(i)];
          if (z <= 0)
            continue;
          z = static_cast<std::int16_t>(
              std::max(1., std::min(static_cast<double>(z), previous - 1)));
          previous = z;
        }
      } else if (g.level_m > 0) {
        Ecology shape;
        shape.width = h.width;
        shape.height = h.height;
        auto mask = ecology_polygon(shape, g.paths.front());
        if (h.options.version >= 2)
          for (std::size_t ring = 1; ring < g.paths.size(); ++ring) {
            const auto part = ecology_polygon(shape, g.paths[ring]);
            for (std::size_t i = 0; i < mask.size(); ++i)
              mask[i] = static_cast<std::uint8_t>(mask[i] != part[i]);
          }
        for (std::size_t i = 0; i < fine.size(); ++i)
          if (mask[i] && fine[i] > 0)
            fine[i] = static_cast<std::int16_t>(std::max(
                1., std::min(static_cast<double>(fine[i]), g.level_m - 1)));
      }
    }
  std::vector<Coordinate> changed;
  double sx = 0, sy = 0, sz = 0;
  for (std::size_t i = 0; i < fine.size(); ++i)
    if (fine[i] != original_fine[i]) {
      auto c = hydro_coordinate(h, i);
      changed.push_back(c);
      sx += std::cos(c.latitude * rad) * std::cos(c.longitude * rad);
      sy += std::cos(c.latitude * rad) * std::sin(c.longitude * rad);
      sz += std::sin(c.latitude * rad);
    }
  if (changed.empty())
    throw std::runtime_error(
        "Esta orientação já é compatível com o terreno nessa grade.");
  const Coordinate center{std::atan2(sy, sx) / rad,
                          std::atan2(sz, std::hypot(sx, sy)) / rad};
  double radius = .5;
  for (auto c : changed)
    radius = std::max(
        radius, project::geo::distance_m(center, c, terrain.planet.radius_m) /
                        static_cast<double>(terrain.planet.radius_m) / rad +
                    180. / h.height * .71);
  if (radius > 15)
    throw std::runtime_error("O ajuste excede o raio regional de 15 graus; "
                             "divida a orientação em trechos menores.");
  // Rebuild exactly averaged coarse levels before assembling ordinary C02
  // deltas.
  int width = w;
  for (int level = terrain.planet.detail; level >= 0; --level) {
    for (auto &c : generated.chunks)
      if (c.key.level == level)
        for (int y = 0; y < 64; ++y)
          std::copy_n(fine.begin() + (c.key.y * 64 + y) * width + c.key.x * 64,
                      64, c.elevation.begin() + 64 * y);
    if (level) {
      std::vector<std::int16_t> next(fine.size() / 4);
      for (int y = 0; y < width / 4; ++y)
        for (int x = 0; x < width / 2; ++x) {
          const auto i = static_cast<std::size_t>(2 * y) * width + 2 * x;
          next[static_cast<std::size_t>(y) * (width / 2) + x] =
              static_cast<std::int16_t>((fine[i] + fine[i + 1] +
                                         fine[i + width] +
                                         fine[i + width + 1]) /
                                        4);
        }
      fine = std::move(next);
      width /= 2;
    }
  }
  project::geo::TerrainPatch patch;
  patch.planet_id = terrain.planet.id;
  patch.center = center;
  patch.radius_degrees = radius;
  patch.changed_samples = changed.size();
  for (std::size_t i = 0; i < terrain.chunks.size(); ++i)
    if (terrain.chunks[i].elevation != generated.chunks[i].elevation)
      patch.chunks.push_back(
          {terrain.chunks[i].key, terrain.chunks[i], generated.chunks[i]});
  return patch;
}
void refine_fluvial_relief(project::geo::GeneratedPlanet &terrain,
                           double strength, std::stop_token stop) {
  if (!std::isfinite(strength) || strength < 0 || strength > 1)
    throw std::runtime_error("Intensidade fluvial inválida.");
  if (!strength)
    return;
  HydroOptions o;
  const auto h = generate_hydrology(terrain, o, {}, stop);
  const int w = h.width;
  std::vector<std::int16_t> fine(h.cells.size());
  for (auto &c : terrain.chunks)
    if (c.key.level == terrain.planet.detail)
      for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 64; ++x) {
          const auto i =
              static_cast<std::size_t>(c.key.y * 64 + y) * w + c.key.x * 64 + x;
          const auto z = c.elevation[static_cast<std::size_t>(y) * 64 + x];
          const double a = h.cells[i].area_km2;
          const double incision =
              std::clamp(std::log1p(a / 10000.) / 6., 0., 1.) * strength * .35;
          fine[i] = z > 0 ? static_cast<std::int16_t>(
                                std::max(1., std::round(z * (1 - incision))))
                          : z;
        }
  int width = w;
  for (int level = terrain.planet.detail; level >= 0; --level) {
    check(stop);
    for (auto &c : terrain.chunks)
      if (c.key.level == level)
        for (int y = 0; y < 64; ++y)
          std::copy_n(fine.begin() + (c.key.y * 64 + y) * width + c.key.x * 64,
                      64, c.elevation.begin() + 64 * y);
    if (level) {
      std::vector<std::int16_t> next(fine.size() / 4);
      for (int y = 0; y < width / 4; ++y)
        for (int x = 0; x < width / 2; ++x) {
          const auto i = static_cast<std::size_t>(2 * y) * width + 2 * x;
          next[static_cast<std::size_t>(y) * (width / 2) + x] =
              static_cast<std::int16_t>((fine[i] + fine[i + 1] +
                                         fine[i + width] +
                                         fine[i + width + 1]) /
                                        4);
        }
      fine = std::move(next);
      width /= 2;
    }
  }
  project::geo::validate_terrain_pyramid(terrain.planet, terrain.chunks);
}
} // namespace inde::carto

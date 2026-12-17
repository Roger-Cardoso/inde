#include "ecology.hpp"
#include "hydrology.hpp"
#include "inde/persistence/json.hpp"
#include "inde/project/manifest.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <numbers>
#include <queue>
#include <set>
namespace inde::carto {
namespace {
using V = persistence::json::Value;
constexpr double rad = std::numbers::pi / 180;
std::array<int, 4> adjacent(int i, int w, int h) {
  const int x = i % w, y = i / w;
  return {y * w + (x + w - 1) % w, y * w + (x + 1) % w, y ? i - w : -1,
          y + 1 < h ? i + w : -1};
}
double number(const V &v) {
  if (auto *p = std::get_if<std::int64_t>(&v.storage()))
    return static_cast<double>(*p);
  return std::get<double>(v.storage());
}
const BiomeDefinition *definition(const Ecology &e, int id) {
  auto it = std::find_if(e.definitions.begin(), e.definitions.end(),
                         [&](const auto &b) { return b.id == id; });
  return it == e.definitions.end() ? nullptr : &*it;
}
std::string text(const V &v, const std::string &key,
                 const std::string &fallback = {}) {
  auto it = v.as_object().find(key);
  return it == v.as_object().end() ? fallback : it->second.as_string();
}
} // namespace
void validate(const BiomeDefinition &d) {
  validate(d.appearance);
  if (d.id < 1 || d.id > 63 || d.name.empty() || d.name.size() > 512 ||
      d.description.size() > 8192 || d.colour > 0xffffff ||
      !std::isfinite(d.min_temperature) || !std::isfinite(d.max_temperature) ||
      d.min_temperature < -150 || d.max_temperature > 80 ||
      d.min_temperature > d.max_temperature || !std::isfinite(d.min_rain) ||
      !std::isfinite(d.max_rain) || d.min_rain < 0 || d.max_rain > 12000 ||
      d.min_rain > d.max_rain || !std::isfinite(d.min_elevation) ||
      !std::isfinite(d.max_elevation) || d.min_elevation < 0 ||
      d.max_elevation > 30000 || d.min_elevation > d.max_elevation ||
      d.priority < 0 || d.priority > 100)
    throw std::runtime_error("Definição de bioma inválida.");
}
void validate(const BiomeAppearance &a) {
  static const std::set<std::string> formations{
      "forest", "conifer", "grass", "bare", "wetland", "crystal"};
  if (!formations.contains(a.formation) || a.ground > 0xffffff ||
      a.vegetation > 0xffffff || !std::isfinite(a.density) || a.density < 0 ||
      a.density > 1 || !std::isfinite(a.scale_km) || a.scale_km < 10 ||
      a.scale_km > 1000 || !std::isfinite(a.variation) || a.variation < 0 ||
      a.variation > .4 || !std::isfinite(a.transition) || a.transition < 0 ||
      a.transition > .5)
    throw std::runtime_error("Perfil visual de bioma inválido.");
}
BiomeAppearance biome_appearance(const Ecology &e, int id) {
  if (const auto *d = definition(e, id); d && d->appearance.enabled)
    return d->appearance;
  BiomeAppearance a;
  a.enabled = true;
  // Legacy/custom categories without an authored profile receive a neutral,
  // colour-based surface. Names never imply vegetation or fictional meaning.
  if (id > 14) {
    a.formation = "bare";
    a.ground = biome_colour(e, id);
    a.vegetation = a.ground;
    a.density = 0;
    return a;
  }
  if (id == 1 || id == 2 || id == 4 || id == 3 || id == 5 || id == 6) {
    a.formation = (id == 3 || id == 5 || id == 6) ? "conifer" : "forest";
    a.ground = 0xb4b58b;
    a.vegetation = id == 1 ? 0x39644b : 0x607a53;
    a.density = id == 1 ? .9 : .65;
  } else if (id == 9 || id == 14) {
    a.formation = "wetland"; a.ground = 0x94aba0;
    a.vegetation = 0x536e54; a.density = .6;
  } else if (id == 10 || id == 11 || id == 13) {
    a.formation = "bare"; a.density = .2;
    a.ground = id == 13 ? 0xd8c39a : 0xb5b5a1;
    a.vegetation = 0x8e987d;
  } else {
    a.formation = "grass"; a.ground = 0xc4c092;
    a.vegetation = 0x8a9b64; a.density = .55;
  }
  return a;
}
std::string biome_name(const Ecology &e, int id) {
  if (const auto *d = definition(e, id))
    return d->name;
  if (id >= 0 && id < static_cast<int>(biome_catalog.size()))
    return std::string(biome_catalog[static_cast<std::size_t>(id)].name);
  throw std::runtime_error("Bioma sem definição.");
}
std::uint32_t biome_colour(const Ecology &e, int id) {
  if (const auto *d = definition(e, id))
    return d->colour;
  if (id >= 0 && id < static_cast<int>(biome_catalog.size()))
    return biome_catalog[static_cast<std::size_t>(id)].colour;
  throw std::runtime_error("Bioma sem definição.");
}
void normalize_ecoregions(Ecology &e, double radius) {
  if (!std::isfinite(e.radius_m) || e.radius_m < 1000 || e.radius_m > 1e10)
    throw std::runtime_error("Raio ecológico inválido.");
  if (radius <= 0)
    radius = e.radius_m;
  const auto old = e.regions;
  const int w = e.width, h = e.height;
  const auto size = static_cast<std::size_t>(w) * h;
  if (e.cells.size() != size)
    throw std::runtime_error("Grade ecológica ausente.");
  struct Component {
    std::uint32_t source{};
    int biome{};
    std::vector<std::size_t> cells;
  };
  std::vector<Component> components;
  std::vector<bool> visited(size);
  for (std::size_t first = 0; first < size; ++first) {
    const auto cell = e.cells[first];
    if (!cell.biome || visited[first])
      continue;
    Component c;
    c.source = cell.region;
    c.biome = cell.biome;
    std::queue<int> pending;
    pending.push(static_cast<int>(first));
    visited[first] = true;
    while (!pending.empty()) {
      const int i = pending.front();
      pending.pop();
      c.cells.push_back(static_cast<std::size_t>(i));
      for (int j : adjacent(i, w, h))
        if (j >= 0 && !visited[static_cast<std::size_t>(j)] &&
            e.cells[static_cast<std::size_t>(j)].biome == cell.biome &&
            e.cells[static_cast<std::size_t>(j)].region == cell.region) {
          visited[static_cast<std::size_t>(j)] = true;
          pending.push(j);
        }
    }
    components.push_back(std::move(c));
  }
  if (components.size() > 8192)
    throw std::runtime_error(
        "Mais de 8192 ecorregiões; reduza a fragmentação da edição.");
  std::map<std::uint32_t, std::size_t> largest;
  for (std::size_t i = 0; i < components.size(); ++i) {
    const auto &c = components[i];
    auto it = largest.find(c.source);
    if (it == largest.end() ||
        components[it->second].cells.size() < c.cells.size())
      largest[c.source] = i;
  }
  e.regions.clear();
  std::set<std::string> used;
  for (std::size_t n = 0; n < components.size(); ++n) {
    const auto &c = components[n];
    EcoRegion r;
    if (c.source && c.source <= old.size())
      r = old[c.source - 1];
    if (r.biome != c.biome) {
      r.parent_uid = r.uid;
      r.uid.clear();
      r.name = biome_name(e, c.biome);
      r.note.clear();
      r.entity_id.clear();
    }
    const auto prior_uid = r.uid;
    r.id = static_cast<std::uint32_t>(e.regions.size() + 1);
    r.biome = c.biome;
    r.cells = c.cells.size();
    r.area_km2 = 0;
    r.temperature_c = 0;
    r.rain_mm = 0;
    if (r.name.empty())
      r.name = biome_name(e, c.biome) + " · região " + std::to_string(r.id);
    if (r.uid.empty())
      r.uid = "eco:" + e.terrain_sha + ":" + std::to_string(c.cells.front()) +
              ":" + std::to_string(c.biome);
    else if (largest[c.source] != n || used.contains(r.uid)) {
      r.parent_uid = r.uid;
      r.uid = prior_uid + ":parte:" + std::to_string(c.cells.front());
      r.name += " · subdivisão";
    }
    used.insert(r.uid);
    for (auto i : c.cells) {
      auto &cell = e.cells[i];
      cell.region = r.id;
      const int y = static_cast<int>(i / static_cast<std::size_t>(w));
      const double a = radius * radius * 2 * std::numbers::pi / w *
                       (std::sin((90 - y * 180. / h) * rad) -
                        std::sin((90 - (y + 1) * 180. / h) * rad)) /
                       1e6;
      r.area_km2 += a;
      r.temperature_c += cell.temperature10 * .1 * a;
      r.rain_mm += cell.rain_mm * a;
    }
    r.temperature_c /= r.area_km2;
    r.rain_mm /= r.area_km2;
    e.regions.push_back(std::move(r));
  }
  if (e.protected_cells.empty())
    e.protected_cells.resize(size);
  validate(e);
}
std::vector<std::uint8_t> ecology_circle(const Ecology &e, Coordinate center,
                                         double radius) {
  project::geo::validate(center);
  if (!std::isfinite(radius) || radius <= 0 || radius > 90)
    throw std::runtime_error("Raio do pincel deve estar entre 0 e 90 graus.");
  const int w = e.width, h = e.height;
  std::vector<std::uint8_t> out(static_cast<std::size_t>(w) * h);
  std::vector<double> longitude(static_cast<std::size_t>(w));
  for (int x = 0; x < w; ++x)
    longitude[static_cast<std::size_t>(x)] =
        std::cos((-180 + (x + .5) * 360 / w - center.longitude) * rad);
  const double target = std::cos(radius * rad),
               a = std::sin(center.latitude * rad),
               b = std::cos(center.latitude * rad);
  const int first_y =
                std::max(0, static_cast<int>(std::floor(
                                (90 - center.latitude - radius) * h / 180))),
            last_y = std::min(h - 1,
                              static_cast<int>(std::ceil(
                                  (90 - center.latitude + radius) * h / 180)));
  for (int y = first_y; y <= last_y; ++y) {
    const double lat = (90 - (y + .5) * 180 / h) * rad, s = std::sin(lat),
                 c = std::cos(lat);
    for (int x = 0; x < w; ++x)
      out[static_cast<std::size_t>(y) * w + x] = static_cast<std::uint8_t>(
          s * a + c * b * longitude[static_cast<std::size_t>(x)] >= target);
  }
  return out;
}
std::vector<std::uint8_t> ecology_polygon(const Ecology &e,
                                          const std::vector<Point> &polygon) {
  if (polygon.size() < 3 || polygon.size() > 4096 || e.width < 128 ||
      e.width > 1024 || e.height != e.width / 2)
    throw std::runtime_error(
        "Polígono ecológico exige 3 a 4096 pontos e uma grade válida.");
  const double anchor = polygon.front().x;
  std::vector<Point> p;
  for (const auto &v : polygon) {
    project::geo::validate(Coordinate{v.x, v.y});
    p.push_back({project::geo::normalize_longitude(v.x - anchor), v.y});
  }
  for (std::size_t i = 0; i < p.size(); ++i)
    if (std::abs(p[i].x - p[(i + 1) % p.size()].x) > 180)
      throw std::runtime_error(
          "Divida polígonos que contornam mais de meio mundo.");
  std::vector<std::uint8_t> mask(static_cast<std::size_t>(e.width) * e.height);
  for (int y = 0; y < e.height; ++y) {
    const double lat = 90 - (y + .5) * 180 / e.height;
    for (int x = 0; x < e.width; ++x) {
      const double lon = project::geo::normalize_longitude(
          -180 + (x + .5) * 360 / e.width - anchor);
      bool in = false;
      for (std::size_t i = 0, j = p.size() - 1; i < p.size(); j = i++) {
        if ((p[i].y > lat) != (p[j].y > lat) &&
            lon <
                (p[j].x - p[i].x) * (lat - p[i].y) / (p[j].y - p[i].y) + p[i].x)
          in = !in;
      }
      mask[static_cast<std::size_t>(y) * e.width + x] =
          static_cast<std::uint8_t>(in);
    }
  }
  return mask;
}
void paint_ecology(Ecology &e, const std::vector<std::uint8_t> &mask, int biome,
                   const std::string &name, bool protect,
                   const std::string &uid) {
  if (mask.size() != e.cells.size() || biome < 1 || biome > 63)
    throw std::runtime_error("Área ou categoria inválida.");
  (void)biome_name(e, biome);
  if (e.protected_cells.empty())
    e.protected_cells.resize(e.cells.size());
  auto target =
      std::find_if(e.regions.begin(), e.regions.end(), [&](const auto &r) {
        return !uid.empty() && r.uid == uid && r.biome == biome;
      });
  std::uint32_t id = target == e.regions.end()
                         ? static_cast<std::uint32_t>(e.regions.size() + 1)
                         : target->id;
  if (target == e.regions.end()) {
    EcoRegion r;
    r.id = id;
    r.biome = biome;
    r.name = name.empty() ? biome_name(e, biome) : name;
    r.uid = project::new_uuid();
    e.regions.push_back(r);
  }
  std::size_t affected = 0;
  for (std::size_t i = 0; i < e.cells.size(); ++i)
    if (mask[i] && e.cells[i].biome) {
      e.cells[i].biome = static_cast<std::uint8_t>(biome);
      e.cells[i].region = id;
      e.protected_cells[i] = static_cast<std::uint8_t>(protect);
      ++affected;
    }
  if (!affected)
    throw std::runtime_error(
        "A área não alcança células terrestres nessa resolução.");
  normalize_ecoregions(e);
}
void split_ecoregion(Ecology &e, const std::string &uid,
                     const std::vector<std::uint8_t> &mask,
                     const std::string &name) {
  auto it = std::find_if(e.regions.begin(), e.regions.end(),
                         [&](const auto &r) { return r.uid == uid; });
  if (it == e.regions.end() || mask.size() != e.cells.size())
    throw std::runtime_error("Selecione uma ecorregião e desenhe o recorte.");
  auto selected = mask;
  std::size_t total = 0, part = 0;
  for (std::size_t i = 0; i < selected.size(); ++i) {
    if (e.cells[i].region == it->id) {
      ++total;
      if (selected[i])
        ++part;
    } else
      selected[i] = 0;
  }
  if (!part || part == total)
    throw std::runtime_error(
        "A divisão precisa recortar apenas parte da ecorregião.");
  const auto biome = it->biome;
  paint_ecology(e, selected, biome,
                name.empty() ? it->name + " · divisão" : name, true);
}
void merge_ecoregions(Ecology &e, const std::string &a, const std::string &b) {
  if (a == b)
    throw std::runtime_error("Escolha duas ecorregiões diferentes.");
  const auto ia = std::find_if(e.regions.begin(), e.regions.end(),
                               [&](const auto &r) { return r.uid == a; }),
             ib = std::find_if(e.regions.begin(), e.regions.end(),
                               [&](const auto &r) { return r.uid == b; });
  if (ia == e.regions.end() || ib == e.regions.end() || ia->biome != ib->biome)
    throw std::runtime_error("União exige duas ecorregiões do mesmo bioma.");
  const auto aid = ia->id, bid = ib->id;
  bool touching = false;
  for (std::size_t i = 0; i < e.cells.size() && !touching; ++i)
    if (e.cells[i].region == aid)
      for (int j : adjacent(static_cast<int>(i), e.width, e.height))
        if (j >= 0 && e.cells[static_cast<std::size_t>(j)].region == bid)
          touching = true;
  if (!touching)
    throw std::runtime_error(
        "As ecorregiões devem compartilhar um limite para esta união.");
  if (e.protected_cells.empty())
    e.protected_cells.resize(e.cells.size());
  for (std::size_t i = 0; i < e.cells.size(); ++i)
    if (e.cells[i].region == bid || e.cells[i].region == aid) {
      e.cells[i].region = aid;
      e.protected_cells[i] = 1;
    }
  normalize_ecoregions(e);
}
void protect_ecoregion(Ecology &e, const std::string &uid, bool value) {
  const auto it = std::find_if(e.regions.begin(), e.regions.end(),
                               [&](const auto &r) { return r.uid == uid; });
  if (it == e.regions.end())
    throw std::runtime_error("Selecione uma ecorregião.");
  if (e.protected_cells.empty())
    e.protected_cells.resize(e.cells.size());
  for (std::size_t i = 0; i < e.cells.size(); ++i)
    if (e.cells[i].region == it->id)
      e.protected_cells[i] = static_cast<std::uint8_t>(value);
}
Ecology regenerate_ecology(const project::geo::GeneratedPlanet &g,
                           const EcologyOptions &o, const Ecology *previous,
                           const Hydrology *hydro, std::stop_token stop) {
  auto e = generate_ecology(g, o, stop);
  if (previous) {
    e.definitions = previous->definitions;
    if (previous->width != e.width || previous->height != e.height) {
      if (std::any_of(previous->protected_cells.begin(),
                      previous->protected_cells.end(),
                      [](auto v) { return v != 0; }))
        throw std::runtime_error(
            "Áreas protegidas exigem a mesma grade; reprojete-as "
            "explicitamente antes de mudar o detalhe.");
      previous = nullptr;
    }
  }
  std::vector<BiomeDefinition> automatic;
  for (const auto &d : e.definitions) {
    validate(d);
    if (d.automatic)
      automatic.push_back(d);
  }
  std::stable_sort(
      automatic.begin(), automatic.end(),
      [](const auto &a, const auto &b) { return a.priority > b.priority; });
  std::vector<std::int16_t> elevation(e.cells.size());
  for (const auto &c : g.chunks)
    if (c.key.level == g.planet.detail)
      for (int y = 0; y < 64; ++y)
        std::copy_n(c.elevation.begin() + y * 64, 64,
                    elevation.begin() + (c.key.y * 64 + y) * e.width +
                        c.key.x * 64);
  if (hydro) {
    if (hydro->options.climate != o)
      throw std::runtime_error(
          "O clima de referência mudou: gere e aplique a hidrografia com esses "
          "parâmetros antes dos biomas.");
    if (hydro->terrain_sha != e.terrain_sha ||
        hydro->terrain_revision != g.planet.terrain_revision)
      throw std::runtime_error(
          "Atualize a hidrografia antes de usá-la nos biomas.");
    e.hydro_sha =
        hydro->data_sha.empty() ? hydrology_hash(*hydro) : hydro->data_sha;
  }
  for (std::size_t i = 0; i < e.cells.size(); ++i) {
    if (!(i % 4096) && stop.stop_requested())
      throw std::runtime_error("Regeneração ecológica cancelada.");
    auto &c = e.cells[i];
    if (!c.biome)
      continue;
    if (hydro) {
      const auto &water = hydro->cells[i];
      if (water.lake) {
        c.biome = 0;
        c.region = 0;
        continue;
      }
      bool floodplain = false;
      for (int j : adjacent(static_cast<int>(i), e.width, e.height))
        if (j >= 0 &&
            (hydro->cells[static_cast<std::size_t>(j)].lake ||
             hydro->cells[static_cast<std::size_t>(j)].area_km2 > 50000))
          floodplain = true;
      if (floodplain && (c.biome == 7 || c.biome == 8) && elevation[i] < 500 &&
          c.temperature10 > 100 && c.rain_mm > 500)
        c.biome = 9;
    }
    for (const auto &d : automatic)
      if (c.temperature10 * .1 >= d.min_temperature &&
          c.temperature10 * .1 <= d.max_temperature &&
          c.rain_mm >= d.min_rain && c.rain_mm <= d.max_rain &&
          elevation[i] >= d.min_elevation && elevation[i] <= d.max_elevation) {
        c.biome = static_cast<std::uint8_t>(d.id);
        break;
      }
  }
  // Remove isolated classification speckles while preserving substantial
  // boundaries.
  const auto before = e.cells;
  for (std::size_t i = 0; i < e.cells.size(); ++i)
    if (e.cells[i].biome) {
      std::array<int, 64> votes{};
      for (int j : adjacent(static_cast<int>(i), e.width, e.height))
        if (j >= 0)
          ++votes[before[static_cast<std::size_t>(j)].biome];
      const auto majority = std::max_element(votes.begin() + 1, votes.end());
      if (*majority == 4 && votes[before[i].biome] == 0)
        e.cells[i].biome = static_cast<std::uint8_t>(majority - votes.begin());
    }
  normalize_ecoregions(e);
  if (previous) {
    e.protected_cells.resize(e.cells.size());
    std::map<std::string, std::uint32_t> authored;
    for (std::size_t i = 0; i < e.cells.size(); ++i)
      if (!previous->protected_cells.empty() && previous->protected_cells[i]) {
        if (!e.cells[i].biome)
          throw std::runtime_error(
              "Uma área ecológica protegida virou água; revise o lago ou "
              "desproteja explicitamente antes de regenerar.");
        const auto &old = previous->regions.at(previous->cells[i].region - 1);
        auto [it, inserted] = authored.emplace(old.uid, 0);
        if (inserted) {
          auto region = old;
          region.id = static_cast<std::uint32_t>(e.regions.size() + 1);
          it->second = region.id;
          e.regions.push_back(std::move(region));
        }
        e.cells[i].biome = previous->cells[i].biome;
        e.cells[i].region = it->second;
        e.protected_cells[i] = 1;
      }
    normalize_ecoregions(e);
    // Keep a unique dominant overlap; splits retain parent identity as a
    // suggestion.
    std::vector<std::map<std::uint32_t, std::size_t>> overlaps(
        e.regions.size() + 1);
    for (std::size_t i = 0; i < e.cells.size(); ++i)
      if (e.cells[i].biome && e.cells[i].biome == previous->cells[i].biome &&
          previous->cells[i].region)
        ++overlaps[e.cells[i].region][previous->cells[i].region];
    std::set<std::string> assigned;
    for (auto &r : e.regions)
      if (!authored.contains(r.uid)) {
        const auto &overlap = overlaps[r.id];
        if (overlap.empty())
          continue;
        auto best = std::max_element(
            overlap.begin(), overlap.end(),
            [](const auto &a, const auto &b) { return a.second < b.second; });
        const auto &old = previous->regions[best->first - 1];
        if (best->second * 5 >= r.cells * 3 && !old.uid.empty() &&
            !assigned.contains(old.uid) && !authored.contains(old.uid)) {
          r.uid = old.uid;
          r.name = old.name;
          r.note = old.note;
          r.entity_id = old.entity_id;
          assigned.insert(old.uid);
        } else if (!old.uid.empty()) {
          r.parent_uid = old.uid;
          if (e.reconciliation.size() < 64)
            e.reconciliation.push_back(
                r.name + ": sobreposição parcial com " + old.name +
                "; confira o nome após dividir ou unir.");
        }
      }
  }
  validate(e);
  return e;
}
std::string ecology_metadata(const Ecology &e) {
  V::Array regions, definitions, locks, notes;
  for (const auto &r : e.regions)
    regions.emplace_back(
        V::Object{{"id", static_cast<std::int64_t>(r.id)},
                  {"biome", r.biome},
                  {"cells", static_cast<std::int64_t>(r.cells)},
                  {"area_km2", r.area_km2},
                  {"temperature_c", r.temperature_c},
                  {"rain_mm", r.rain_mm},
                  {"name", r.name},
                  {"note", r.note},
                  {"uid", r.uid},
                  {"parent_uid", r.parent_uid},
                  {"entity_id", r.entity_id}});
  for (const auto &d : e.definitions)
    definitions.emplace_back(
        V::Object{{"id", d.id},
                  {"name", d.name},
                  {"description", d.description},
                  {"colour", static_cast<std::int64_t>(d.colour)},
                  {"automatic", d.automatic},
                  {"min_t", d.min_temperature},
                  {"max_t", d.max_temperature},
                  {"min_rain", d.min_rain},
                  {"max_rain", d.max_rain},
                  {"min_z", d.min_elevation},
                  {"max_z", d.max_elevation},
                  {"priority", d.priority},
                  {"appearance", V::Object{
                      {"enabled", d.appearance.enabled},
                      {"formation", d.appearance.formation},
                      {"ground", static_cast<std::int64_t>(d.appearance.ground)},
                      {"vegetation", static_cast<std::int64_t>(d.appearance.vegetation)},
                      {"density", d.appearance.density},
                      {"scale_km", d.appearance.scale_km},
                      {"variation", d.appearance.variation},
                      {"transition", d.appearance.transition}}}});
  for (std::size_t i = 0; i < e.protected_cells.size();) {
    if (!e.protected_cells[i]) {
      ++i;
      continue;
    }
    const auto start = i;
    while (i < e.protected_cells.size() && e.protected_cells[i])
      ++i;
    locks.emplace_back(V::Array{V(static_cast<std::int64_t>(start)),
                                V(static_cast<std::int64_t>(i - start))});
  }
  for (const auto &s : e.reconciliation)
    notes.emplace_back(s);
  auto text =
      persistence::json::serialize(V::Object{{"format", 3},
                                             {"regions", regions},
                                             {"definitions", definitions},
                                             {"locks", locks},
                                             {"hydro_sha", e.hydro_sha},
                                             {"radius", e.radius_m},
                                             {"reconciliation", notes}},
                                   false);
  if (text.size() > 8 * 1024 * 1024)
    throw std::runtime_error("Metadados ecológicos excedem 8 MiB.");
  return text;
}
void read_ecology_metadata(Ecology &e, const std::string &s) {
  if (e.width < 128 || e.width > 1024 || e.height != e.width / 2 ||
      (e.width & (e.width - 1)))
    throw std::runtime_error("Grade ecológica inválida nos metadados.");
  if (s.size() > 8 * 1024 * 1024)
    throw std::runtime_error("Metadados ecológicos excessivos.");
  const auto v = persistence::json::parse(s);
  const bool legacy = std::holds_alternative<V::Array>(v.storage());
  const auto &list = legacy ? v.as_array() : v.at("regions").as_array();
  for (const auto &r : list) {
    EcoRegion region{static_cast<std::uint32_t>(r.at("id").as_integer()),
                     static_cast<int>(r.at("biome").as_integer()),
                     static_cast<std::size_t>(r.at("cells").as_integer()),
                     number(r.at("area_km2")),
                     number(r.at("temperature_c")),
                     number(r.at("rain_mm")),
                     r.at("name").as_string(),
                     r.at("note").as_string()};
    region.uid = text(r, "uid",
                      "eco:" + e.world_id + ":" + e.version_id + ":" +
                          std::to_string(region.id));
    if (region.uid.empty())
      region.uid = "eco:" + e.world_id + ":" + e.version_id + ":" +
                   std::to_string(region.id);
    if (region.id != e.regions.size() + 1 || region.biome < 1 ||
        region.biome > 63 || region.cells == 0 ||
        region.cells > static_cast<std::size_t>(e.width) * e.height ||
        region.name.empty() || region.name.size() > 512 ||
        region.note.size() > 8192 || region.uid.size() > 1024 ||
        !std::isfinite(region.area_km2) || region.area_km2 <= 0)
      throw std::runtime_error(
          "Identidade ou dimensão de ecorregião inválida.");
    region.parent_uid = text(r, "parent_uid");
    region.entity_id = text(r, "entity_id");
    e.regions.push_back(std::move(region));
    if (e.regions.size() > 8192)
      throw std::runtime_error("Metadados excedem 8192 ecorregiões.");
  }
  if (legacy)
    return;
  const auto format = v.at("format").as_integer();
  if (format != 2 && format != 3)
    throw std::runtime_error("Formato de metadados ecológicos desconhecido.");
  e.hydro_sha = v.at("hydro_sha").as_string();
  e.radius_m = number(v.at("radius"));
  for (const auto &x : v.at("definitions").as_array()) {
    BiomeDefinition d;
    d.id = static_cast<int>(x.at("id").as_integer());
    d.name = x.at("name").as_string();
    d.description = x.at("description").as_string();
    d.colour = static_cast<std::uint32_t>(x.at("colour").as_integer());
    d.automatic = x.at("automatic").as_boolean();
    d.min_temperature = number(x.at("min_t"));
    d.max_temperature = number(x.at("max_t"));
    d.min_rain = number(x.at("min_rain"));
    d.max_rain = number(x.at("max_rain"));
    d.min_elevation = number(x.at("min_z"));
    d.max_elevation = number(x.at("max_z"));
    d.priority = static_cast<int>(x.at("priority").as_integer());
    if (auto it = x.as_object().find("appearance"); it != x.as_object().end()) {
      const auto &a = it->second;
      d.appearance.enabled = a.at("enabled").as_boolean();
      d.appearance.formation = a.at("formation").as_string();
      auto read_colour = [&](const char *key) {
        auto value = a.at(key).as_integer();
        if (value < 0 || value > 0xffffff)
          throw std::runtime_error("Cor do perfil visual inválida.");
        return static_cast<std::uint32_t>(value);
      };
      d.appearance.ground = read_colour("ground");
      d.appearance.vegetation = read_colour("vegetation");
      d.appearance.density = number(a.at("density"));
      d.appearance.scale_km = number(a.at("scale_km"));
      d.appearance.variation = number(a.at("variation"));
      d.appearance.transition = number(a.at("transition"));
    }
    validate(d);
    e.definitions.push_back(std::move(d));
  }
  const auto size = static_cast<std::size_t>(e.width) * e.height;
  if (size > 1024 * 512)
    throw std::runtime_error("Máscara ecológica excessiva.");
  e.protected_cells.resize(size);
  for (const auto &r : v.at("locks").as_array()) {
    const auto start = r.as_array().at(0).as_integer(),
               count = r.as_array().at(1).as_integer();
    if (start < 0 || count <= 0 ||
        static_cast<std::uint64_t>(start) + static_cast<std::uint64_t>(count) >
            size)
      throw std::runtime_error("Proteção ecológica fora da grade.");
    std::fill_n(e.protected_cells.begin() + start,
                static_cast<std::size_t>(count), 1);
  }
  for (const auto &x : v.at("reconciliation").as_array())
    e.reconciliation.push_back(x.as_string());
}
} // namespace inde::carto

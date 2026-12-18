#include "unified_model.hpp"
#include "authored_terrain.hpp"
#include "ecology_store.hpp"
#include "geometry_reads.hpp"
#include "hydrology_store.hpp"
#include "inde/persistence/json.hpp"
#include "inde/persistence/project_database_repository.hpp"
#include "inde/persistence/sqlite_cartography_repository.hpp"
#include "inde/persistence/sqlite_database.hpp"
#include "inde/project/manifest.hpp"
#include "procedural_store.hpp"
#include "real_provider.hpp"
#include "regional_model.hpp"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <fstream>
#include <glib.h>
#include <limits>
#include <map>
#include <numbers>
#include <set>
#include <zlib.h>

namespace inde::carto {
namespace {
using persistence::SqliteDatabase;
using persistence::SqliteTransaction;
namespace json = persistence::json;
using V = json::Value;
constexpr double rad = std::numbers::pi / 180.0;
constexpr std::size_t maximum_geometry = 4 * 1024 * 1024;
double number(const V &v) {
  if (auto *i = std::get_if<std::int64_t>(&v.storage()))
    return static_cast<double>(*i);
  return std::get<double>(v.storage());
}
std::filesystem::path database(const std::filesystem::path &p) {
  auto f = persistence::ProjectDatabaseRepository::database_path(p);
  if (!std::filesystem::is_regular_file(f))
    throw std::runtime_error("Banco do Projeto indisponível.");
  return f;
}
std::string owner(SqliteDatabase &db) {
  if (db.query_integer("SELECT count(*) FROM projects") != 1)
    throw std::runtime_error("Escopo de Projeto inválido.");
  return db.query_text("SELECT id FROM projects");
}
bool installed(SqliteDatabase &db) {
  if (!db.query_integer("SELECT count(*) FROM sqlite_master WHERE "
                        "name='unified_cartography_meta' AND type='table'"))
    return false;
  if (db.query_integer("SELECT count(*) FROM unified_cartography_meta") != 1 ||
      db.query_integer("SELECT version FROM unified_cartography_meta") < 1 ||
      db.query_integer("SELECT version FROM unified_cartography_meta") > 2)
    throw std::runtime_error("Versão cartográfica incompatível.");
  return true;
}
void install(SqliteDatabase &db) {
  if (installed(db))
    return;
  db.execute(R"SQL(
CREATE TABLE unified_cartography_meta(version INTEGER NOT NULL CHECK(version=1),epoch INTEGER NOT NULL);
INSERT INTO unified_cartography_meta VALUES(1,0);
CREATE TABLE unified_worlds(id TEXT PRIMARY KEY,project_id TEXT NOT NULL REFERENCES projects(id),name TEXT NOT NULL,planet_id TEXT NOT NULL,earth INTEGER NOT NULL,radius TEXT NOT NULL,UNIQUE(id,project_id));
CREATE TABLE unified_regions(id TEXT PRIMARY KEY,project_id TEXT NOT NULL REFERENCES projects(id),name TEXT NOT NULL,parent_id TEXT,source TEXT NOT NULL,base_snapshot TEXT NOT NULL DEFAULT '',geographic INTEGER NOT NULL,frozen INTEGER NOT NULL,width TEXT NOT NULL,height TEXT NOT NULL,revision INTEGER NOT NULL DEFAULT 0,UNIQUE(id,project_id),FOREIGN KEY(parent_id,project_id) REFERENCES unified_regions(id,project_id) DEFERRABLE INITIALLY DEFERRED);
CREATE TABLE unified_geometries(id TEXT PRIMARY KEY,project_id TEXT NOT NULL REFERENCES projects(id),raw_bytes INTEGER NOT NULL,data BLOB NOT NULL,west REAL NOT NULL,east REAL NOT NULL,south REAL NOT NULL,north REAL NOT NULL,UNIQUE(id,project_id));
CREATE INDEX unified_geometry_bounds ON unified_geometries(west,east,south,north);
CREATE TABLE unified_features(id TEXT PRIMARY KEY,region_id TEXT NOT NULL,project_id TEXT NOT NULL,origin_id TEXT NOT NULL,entity_id TEXT,external_id TEXT NOT NULL,name TEXT NOT NULL,note TEXT NOT NULL,kind INTEGER NOT NULL,layer INTEGER NOT NULL,geometry_id TEXT NOT NULL,revision INTEGER NOT NULL DEFAULT 0,
FOREIGN KEY(region_id,project_id) REFERENCES unified_regions(id,project_id) DEFERRABLE INITIALLY DEFERRED,
FOREIGN KEY(entity_id,project_id) REFERENCES entities(id,project_id) ON DELETE RESTRICT ON UPDATE CASCADE DEFERRABLE INITIALLY DEFERRED,
FOREIGN KEY(geometry_id,project_id) REFERENCES unified_geometries(id,project_id) DEFERRABLE INITIALLY DEFERRED);
CREATE INDEX unified_feature_region ON unified_features(region_id);
CREATE INDEX unified_feature_entity ON unified_features(entity_id);
CREATE TABLE unified_placements(id TEXT PRIMARY KEY,project_id TEXT NOT NULL,world_id TEXT NOT NULL,region_id TEXT NOT NULL,longitude TEXT NOT NULL,latitude TEXT NOT NULL,heading TEXT NOT NULL,scale TEXT NOT NULL,enabled INTEGER NOT NULL,revision INTEGER NOT NULL DEFAULT 0,
FOREIGN KEY(world_id,project_id) REFERENCES unified_worlds(id,project_id) DEFERRABLE INITIALLY DEFERRED,
FOREIGN KEY(region_id,project_id) REFERENCES unified_regions(id,project_id) DEFERRABLE INITIALLY DEFERRED);
CREATE INDEX unified_placement_world ON unified_placements(world_id);
CREATE TABLE unified_views(world_id TEXT PRIMARY KEY,project_id TEXT NOT NULL,payload TEXT NOT NULL,FOREIGN KEY(world_id,project_id) REFERENCES unified_worlds(id,project_id) DEFERRABLE INITIALLY DEFERRED);
)SQL");
}
void require_kind_contract(SqliteDatabase &db,const Region &r) {
  if (std::ranges::none_of(r.features,[](const auto &f){return static_cast<int>(f.kind)>7;}) ||
      db.query_integer("SELECT version FROM unified_cartography_meta")==2) return;
  // Only this cartographic extension changes; the authorial schema is intact.
  db.execute(R"SQL(
    ALTER TABLE unified_cartography_meta RENAME TO unified_cartography_meta_v1;
    CREATE TABLE unified_cartography_meta(version INTEGER NOT NULL CHECK(version IN(1,2)),epoch INTEGER NOT NULL);
    INSERT INTO unified_cartography_meta SELECT 2,epoch FROM unified_cartography_meta_v1;
    DROP TABLE unified_cartography_meta_v1;
  )SQL");
}
std::string decimal(double n) {
  if (!std::isfinite(n))
    throw std::runtime_error("Número não finito.");
  if (n==0) return "0";
  char buffer[64];
  const auto [end, error] = std::to_chars(
      buffer, buffer + sizeof(buffer), n, std::chars_format::general,
      std::numeric_limits<double>::max_digits10);
  if (error != std::errc{})
    throw std::runtime_error("Número fora da faixa.");
  return {buffer, end};
}
double parse_number(const std::string &s) {
  const auto n = number(json::parse(s));
  if (!std::isfinite(n))
    throw std::runtime_error("Número não finito.");
  return n;
}
void touch(SqliteDatabase &db, const std::string &command) {
  db.execute("UPDATE unified_cartography_meta SET epoch=epoch+1");
  auto q = db.prepare(
      "INSERT INTO change_log(id,project_id,command_name,system_created_at) "
      "VALUES(?,?,?,?)");
  q.bind(1, project::new_uuid());
  q.bind(2, owner(db));
  q.bind(3, command);
  q.bind(4, project::utc_now());
  q.run();
}
std::string put_geometry(SqliteDatabase &db, const Paths &paths) {
  auto raw = encode_paths(paths);
  if (raw.size() > maximum_geometry)
    throw std::runtime_error("Geometria excede 4 MiB.");
  const auto hash = content_hash(paths);
  auto q = db.prepare(
      "SELECT id FROM unified_geometries WHERE id=? AND project_id=?");
  q.bind(1, hash);
  q.bind(2, owner(db));
  if (q.step())
    return hash;
  uLongf count = compressBound(static_cast<uLong>(raw.size()));
  std::vector<std::uint8_t> compressed(count);
  if (compress2(compressed.data(), &count,
                reinterpret_cast<const Bytef *>(raw.data()),
                static_cast<uLong>(raw.size()), 6) != Z_OK)
    throw std::runtime_error("Compressão de geometria falhou.");
  compressed.resize(count);
  auto add = db.prepare(
      "INSERT INTO "
      "unified_geometries(id,project_id,raw_bytes,data,west,east,south,north) "
      "VALUES(?,?,?,?,?,?,?,?)");
  add.bind(1, hash);
  add.bind(2, owner(db));
  add.bind(3, static_cast<std::int64_t>(raw.size()));
  add.bind_blob(4, compressed);
  double west = 180000000, east = -180000000, south = 180000000,
         north = -180000000;
  for (const auto &part : paths)
    for (auto xy : part) {
      west = std::min(west, xy.x);
      east = std::max(east, xy.x);
      south = std::min(south, xy.y);
      north = std::max(north, xy.y);
    }
  add.bind(5, decimal(west));
  add.bind(6, decimal(east));
  add.bind(7, decimal(south));
  add.bind(8, decimal(north));
  add.run();
  return hash;
}
Paths get_geometry(SqliteDatabase &db, const std::string &hash) {
  auto q = db.prepare("SELECT raw_bytes,data FROM unified_geometries WHERE "
                      "id=? AND project_id=?");
  q.bind(1, hash);
  q.bind(2, owner(db));
  if (!q.step())
    throw std::runtime_error("Bloco de geometria ausente.");
  const auto raw_size = q.column_integer(0);
  if (raw_size <= 0 || raw_size > static_cast<std::int64_t>(maximum_geometry))
    throw std::runtime_error("Tamanho de bloco inválido.");
  auto compressed = q.column_blob(1);
  uLongf size = static_cast<uLongf>(raw_size);
  std::string raw(size, '\0');
  if (uncompress(reinterpret_cast<Bytef *>(raw.data()), &size,
                 compressed.data(), compressed.size()) != Z_OK ||
      size != static_cast<uLongf>(raw_size))
    throw std::runtime_error("Bloco corrompido.");
  auto paths = decode_paths(raw);
  if (content_hash(paths) != hash)
    throw std::runtime_error("Integridade de geometria divergente.");
  return paths;
}
Region read_region(SqliteDatabase &db, const std::string &id, bool geometry,
                   unsigned mask = all_layers,
                   const std::vector<project::geo::Bounds> &bounds = {},
                   GeometryReadCache *cache = nullptr) {
  auto q = db.prepare(
      "SELECT "
      "name,COALESCE(parent_id,''),source,geographic,frozen,width,height,"
      "revision FROM unified_regions WHERE id=? AND project_id=?");
  q.bind(1, id);
  q.bind(2, owner(db));
  if (!q.step())
    throw std::runtime_error("Região não encontrada.");
  Region r;
  r.id = id;
  r.name = q.column_text(0);
  r.parent_id = q.column_text(1);
  r.source = q.column_text(2);
  r.geographic = q.column_integer(3) != 0;
  r.frozen = q.column_integer(4) != 0;
  r.width_m = parse_number(q.column_text(5));
  r.height_m = parse_number(q.column_text(6));
  r.revision = q.column_integer(7);
  std::string filter;
  if (geometry) {
    if (mask > 255 || bounds.size() > 2)
      throw std::runtime_error("Consulta de camadas inválida.");
    filter = " AND (" + std::to_string(mask) + " & (1 << f.layer)) != 0";
    if (r.geographic && !bounds.empty()) {
      filter += " AND (g.id IS NULL OR ";
      bool first = true;
      for (const auto &b : bounds) {
        if (!first)
          filter += " OR ";
        first = false;
        filter += "(g.east>=" + decimal(b.west) +
                  " AND g.west<=" + decimal(b.east) +
                  " AND g.north>=" + decimal(b.south) +
                  " AND g.south<=" + decimal(b.north) + ")";
      }
      filter += ")";
    }
  }
  auto f = db.prepare(
      "SELECT f.id,f.origin_id,COALESCE(f.entity_id,''),f.external_id,CASE "
      "WHEN f.entity_id IS NOT NULL AND f.name='' THEN e.name ELSE f.name "
      "END,f.note,f.kind,f.layer,f.geometry_id,f.revision,g.id,g.raw_bytes,"
      "length(g.data) FROM "
      "unified_features f LEFT JOIN entities e ON e.id=f.entity_id AND "
      "e.project_id=f.project_id LEFT JOIN unified_geometries g ON "
      "g.id=f.geometry_id AND g.project_id=f.project_id WHERE f.region_id=? "
      "AND f.project_id=?" +
      filter + " ORDER BY f.kind,f.external_id,f.id LIMIT 1001");
  std::size_t decoded_vertices = 0;
  f.bind(1, id);
  f.bind(2, owner(db));
  while (f.step()) {
    Feature v;
    v.id = f.column_text(0);
    v.region_id = id;
    v.origin_id = f.column_text(1);
    v.entity_id = f.column_text(2);
    v.external_id = f.column_text(3);
    v.name = f.column_text(4);
    v.note = f.column_text(5);
    v.kind = static_cast<Kind>(f.column_integer(6));
    v.layer = static_cast<Layer>(f.column_integer(7));
    v.geometry_id = f.column_text(8);
    v.revision = f.column_integer(9);
    if (static_cast<int>(v.kind) < 0 || static_cast<int>(v.kind) > 13 ||
        static_cast<int>(v.layer) < 0 || static_cast<int>(v.layer) > 7 ||
        v.layer != layer_for(v.kind))
      throw std::runtime_error("Metadados de camada inválidos.");
    if (geometry && (mask & (1U << static_cast<unsigned>(v.layer)))) {
      if (f.column_text(10).empty())
        throw std::runtime_error("Bloco de geometria ausente.");
      const auto raw = f.column_integer(11), compressed = f.column_integer(12);
      if (raw <= 0 || raw > static_cast<std::int64_t>(maximum_geometry) ||
          compressed <= 0 || compressed > 8 * 1024 * 1024)
        throw std::runtime_error("Tamanho de bloco inválido.");
      if (cache) {
        const auto key = v.geometry_id + ":" + std::to_string(raw) + ":" +
                         std::to_string(compressed);
        v.paths =
            *cache->read(key, [&] { return get_geometry(db, v.geometry_id); });
      } else
        v.paths = get_geometry(db, v.geometry_id);
      for (const auto &part : v.paths)
        decoded_vertices += part.size();
      if (decoded_vertices > 150000)
        throw std::runtime_error("Consulta excede orçamento vetorial.");
      validate(r, v);
    }
    r.features.push_back(std::move(v));
  }
  if (r.features.size() > 1000)
    throw std::runtime_error("Região excede o orçamento de feições.");
  return r;
}
World read_world(SqliteDatabase &db, const std::string &id) {
  auto q = db.prepare("SELECT name,planet_id,earth,radius FROM unified_worlds "
                      "WHERE id=? AND project_id=?");
  q.bind(1, id);
  q.bind(2, owner(db));
  if (!q.step())
    throw std::runtime_error("Mundo não encontrado.");
  return {id, q.column_text(0), q.column_text(1), q.column_integer(2) != 0,
          parse_number(q.column_text(3))};
}
void add_region_row(SqliteDatabase &db, const Region &r) {
  auto q = db.prepare(
      "INSERT INTO "
      "unified_regions(id,project_id,name,parent_id,source,geographic,frozen,"
      "width,height,revision) VALUES(?,?,?,?,?,?,?,?,?,?)");
  q.bind(1, r.id);
  q.bind(2, owner(db));
  q.bind(3, r.name);
  if (r.parent_id.empty())
    q.bind_null(4);
  else
    q.bind(4, r.parent_id);
  q.bind(5, r.source);
  q.bind(6, r.geographic ? 1 : 0);
  q.bind(7, r.frozen ? 1 : 0);
  q.bind(8, decimal(r.width_m));
  q.bind(9, decimal(r.height_m));
  q.bind(10, r.revision);
  q.run();
}
void add_feature_row(SqliteDatabase &db, const Feature &f) {
  auto q = db.prepare("INSERT INTO "
                      "unified_features(id,region_id,project_id,origin_id,"
                      "entity_id,external_id,name,note,kind,layer,geometry_id,"
                      "revision) VALUES(?,?,?,?,?,?,?,?,?,?,?,?)");
  q.bind(1, f.id);
  q.bind(2, f.region_id);
  q.bind(3, owner(db));
  q.bind(4, f.origin_id);
  if (f.entity_id.empty())
    q.bind_null(5);
  else
    q.bind(5, f.entity_id);
  q.bind(6, f.external_id);
  q.bind(7, f.entity_id.empty() ? f.name : "");
  q.bind(8, f.note);
  q.bind(9, static_cast<int>(f.kind));
  q.bind(10, static_cast<int>(f.layer));
  q.bind(11, f.geometry_id.empty() ? put_geometry(db, f.paths) : f.geometry_id);
  q.bind(12, f.revision);
  q.run();
}
std::string clone_region(SqliteDatabase &db, const std::string &source,
                         const std::string &name) {
  auto r = read_region(db, source, false);
  V::Array entries;
  for (const auto &f : r.features)
    entries.emplace_back(V::Object{{"id", f.id},
                                   {"origin", f.origin_id},
                                   {"entity", f.entity_id},
                                   {"external", f.external_id},
                                   {"name", f.name},
                                   {"note", f.note},
                                   {"geometry", f.geometry_id},
                                   {"revision", f.revision},
                                   {"kind", static_cast<int>(f.kind)},
                                   {"layer", static_cast<int>(f.layer)}});
  const auto baseline =
      json::serialize(V::Object{{"parent", r.id},
                                {"revision", r.revision},
                                {"features", std::move(entries)}},
                      false);
  const auto parent = r.id;
  r.parent_id = parent;
  r.id = project::new_uuid();
  r.name = name;
  r.frozen = false;
  r.revision = 0;
  add_region_row(db, r);
  auto snapshot = db.prepare(
      "UPDATE unified_regions SET base_snapshot=? WHERE id=? AND project_id=?");
  snapshot.bind(1, baseline);
  snapshot.bind(2, r.id);
  snapshot.bind(3, owner(db));
  snapshot.run();
  for (auto f : r.features) {
    f.origin_id = f.id;
    f.id = project::new_uuid();
    f.region_id = r.id;
    f.revision = 0;
    add_feature_row(db, f);
  }
  return r.id;
}
void add_placement(SqliteDatabase &db, const Placement &p) {
  auto q = db.prepare(
      "INSERT INTO "
      "unified_placements(id,project_id,world_id,region_id,longitude,latitude,"
      "heading,scale,enabled,revision) VALUES(?,?,?,?,?,?,?,?,?,?)");
  q.bind(1, p.id);
  q.bind(2, owner(db));
  q.bind(3, p.world_id);
  q.bind(4, p.region_id);
  q.bind(5, decimal(p.anchor.longitude));
  q.bind(6, decimal(p.anchor.latitude));
  q.bind(7, decimal(p.heading));
  q.bind(8, decimal(p.scale));
  q.bind(9, p.enabled ? 1 : 0);
  q.bind(10, p.revision);
  q.run();
}
void expected_placement(SqliteDatabase &db, const Placement &p) {
  auto q = db.prepare(
      "SELECT region_id,longitude,latitude,heading,scale,enabled,revision FROM "
      "unified_placements WHERE id=? AND world_id=? AND project_id=?");
  q.bind(1, p.id);
  q.bind(2, p.world_id);
  q.bind(3, owner(db));
  if (!q.step() || q.column_text(0) != p.region_id ||
      parse_number(q.column_text(1)) != p.anchor.longitude ||
      parse_number(q.column_text(2)) != p.anchor.latitude ||
      parse_number(q.column_text(3)) != p.heading ||
      parse_number(q.column_text(4)) != p.scale ||
      (q.column_integer(5) != 0) != p.enabled ||
      q.column_integer(6) != p.revision)
    throw std::runtime_error("A inserção mudou; recarregue antes de aplicar.");
}
} // namespace

std::string layer_name(Layer l) {
  switch (l) {
  case Layer::Terrain:
    return "Terreno";
  case Layer::Water:
    return "Rios e água";
  case Layer::Places:
    return "Lugares e pontes";
  case Layer::Roads:
    return "Caminhos";
  case Layer::Areas:
    return "Serras e territórios";
  case Layer::Boundaries:
    return "Limites administrativos";
  case Layer::Labels:
    return "Nomes";
  case Layer::Context:
    return "Base geográfica";
  }
  throw std::runtime_error("Camada inválida.");
}
std::string kind_name(Kind k) {
  if (static_cast<int>(k) < 6)
    return regional::kind_name(static_cast<regional::Kind>(k));
  switch (k) {
  case Kind::Boundary: return "Limite interno";
  case Kind::Land: return "Contexto terrestre";
  case Kind::Lake: return "Lago";
  case Kind::Biome: return "Bioma";
  case Kind::Ecoregion: return "Limite de ecorregião";
  case Kind::Contour: return "Curva de altitude";
  case Kind::DepthContour: return "Curva de profundidade";
  case Kind::Label: return "Rótulo cartográfico";
  default: throw std::runtime_error("Tipo inválido.");
  }
}
bool area_kind(Kind k) {
  return k == Kind::Ridge || k == Kind::Territory || k == Kind::Land ||
         k == Kind::Lake || k == Kind::Biome;
}
bool point_kind(Kind k) {
  return k == Kind::City || k == Kind::Bridge || k == Kind::Label;
}
Layer layer_for(Kind k) {
  switch (k) {
  case Kind::City:
  case Kind::Bridge:
    return Layer::Places;
  case Kind::River:
  case Kind::Lake:
    return Layer::Water;
  case Kind::Ridge:
  case Kind::Territory:
  case Kind::Biome:
  case Kind::Ecoregion:
    return Layer::Areas;
  case Kind::Road:
    return Layer::Roads;
  case Kind::Boundary:
    return Layer::Boundaries;
  case Kind::Land:
    return Layer::Context;
  case Kind::Contour:
  case Kind::DepthContour:
    return Layer::Terrain;
  case Kind::Label:
    return Layer::Labels;
  }
  throw std::runtime_error("Tipo inválido.");
}
double normalize(double v) { return project::geo::normalize_longitude(v); }
Coordinate to_world(Point p, const Region &r, const Placement &i,
                    double radius) {
  if (r.geographic)
    return {p.x, p.y};
  const double h = i.heading * rad, x = (p.x - r.width_m / 2) * i.scale,
               y = (p.y - r.height_m / 2) * i.scale,
               e = x * std::cos(h) + y * std::sin(h),
               n = -x * std::sin(h) + y * std::cos(h),
               distance = std::hypot(e, n) / radius;
  if (distance > 0.25 || radius < 1 || !std::isfinite(distance))
    throw std::runtime_error("Inserção fora do domínio local de 0,25 radiano.");
  if (distance < 1e-14)
    return i.anchor;
  const double bearing = std::atan2(e, n), lat = i.anchor.latitude * rad,
               lon = i.anchor.longitude * rad;
  const double phi = std::asin(
      std::clamp(std::sin(lat) * std::cos(distance) +
                     std::cos(lat) * std::sin(distance) * std::cos(bearing),
                 -1.0, 1.0));
  return {normalize(
              (lon + std::atan2(
                         std::sin(bearing) * std::sin(distance) * std::cos(lat),
                         std::cos(distance) - std::sin(lat) * std::sin(phi))) /
              rad),
          phi / rad};
}
Point to_local(Coordinate c, const Region &r, const Placement &i,
               double radius) {
  if (r.geographic)
    return {c.longitude, c.latitude};
  const double a = i.anchor.latitude * rad, b = c.latitude * rad,
               d = normalize(c.longitude - i.anchor.longitude) * rad;
  const double xx = std::sin(d) * std::cos(b),
               yy = std::cos(a) * std::sin(b) -
                    std::sin(a) * std::cos(b) * std::cos(d),
               cross = std::hypot(xx, yy),
               dot = std::sin(a) * std::sin(b) +
                     std::cos(a) * std::cos(b) * std::cos(d),
               angular = std::atan2(cross, dot);
  if (angular > 0.250001 || i.scale <= 0)
    throw std::runtime_error("Ponto fora do domínio local.");
  const double az = std::atan2(xx, yy), e = radius * angular * std::sin(az),
               n = radius * angular * std::cos(az), h = i.heading * rad;
  return {(e * std::cos(h) - n * std::sin(h)) / i.scale + r.width_m / 2,
          (e * std::sin(h) + n * std::cos(h)) / i.scale + r.height_m / 2};
}
std::string encode_paths(const Paths &paths) {
  std::string out = "[";
  bool first_part = true;
  for (const auto &part : paths) {
    if (!first_part)
      out += ",";
    first_part = false;
    out += "[";
    bool first = true;
    for (auto xy : part) {
      if (!first)
        out += ",";
      first = false;
      out += '[';
      out += decimal(xy.x);
      out += ',';
      out += decimal(xy.y);
      out += ']';
    }
    out += "]";
  }
  out += "]";
  return out;
}
Paths decode_paths(const std::string &raw) {
  if (raw.size() > maximum_geometry)
    throw std::runtime_error("Geometria excessiva.");
  const auto v = json::parse(raw);
  Paths paths;
  std::size_t count = 0;
  for (const auto &p : v.as_array()) {
    std::vector<Point> part;
    for (const auto &xy : p.as_array()) {
      const auto &a = xy.as_array();
      if (a.size() != 2 || ++count > 40000)
        throw std::runtime_error("Vértices inválidos ou excessivos.");
      part.push_back({number(a[0]), number(a[1])});
    }
    paths.push_back(std::move(part));
    if (paths.size() > 256)
      throw std::runtime_error("Partes excessivas.");
  }
  return paths;
}
std::string content_hash(const Paths &p) {
  const auto raw = encode_paths(p);
  gchar *h = g_compute_checksum_for_data(
      G_CHECKSUM_SHA256, reinterpret_cast<const guchar *>(raw.data()),
      raw.size());
  const std::string hash(h);
  g_free(h);
  return hash;
}
bool same_geometry(const Feature &a, const Feature &b) {
  return a.paths == b.paths;
}
void validate(const Region &r, const Feature &f) {
  if (!std::isfinite(r.width_m) || !std::isfinite(r.height_m) ||
      r.width_m < 1 || r.height_m < 1 || r.width_m > 10000000 ||
      r.height_m > 10000000)
    throw std::runtime_error("Dimensões regionais inválidas.");
  if (r.id.empty() || f.id.empty() || f.region_id != r.id || f.paths.empty() ||
      f.paths.size() > 256 || static_cast<int>(f.kind) < 0 ||
      static_cast<int>(f.kind) > 13 || f.layer != layer_for(f.kind))
    throw std::runtime_error("Feição cartográfica inválida.");
  std::size_t total = 0;
  for (const auto &p : f.paths) {
    const auto min = point_kind(f.kind) ? 1U
                     : area_kind(f.kind)
                         ? 3U
                         : 2U;
    if (p.size() < min || (min == 1 && p.size() != 1))
      throw std::runtime_error("Traçado incompleto.");
    for (const auto &xy : p) {
      if (++total > 40000 || !std::isfinite(xy.x) || !std::isfinite(xy.y))
        throw std::runtime_error("Geometria excede orçamento.");
      if (r.geographic) {
        if (std::abs(xy.x) > 180 || std::abs(xy.y) > 85)
          throw std::runtime_error("Coordenada geográfica fora da cobertura.");
      } else if (xy.x < 0 || xy.y < 0 || xy.x > r.width_m || xy.y > r.height_m)
        throw std::runtime_error("Vértice fora da região.");
    }
  }
  if (!r.geographic && static_cast<int>(f.kind) < 6) {
    regional::Map m;
    m.id = r.id;
    m.name = r.name;
    m.width_m = std::llround(r.width_m);
    m.height_m = std::llround(r.height_m);
    regional::Feature a;
    a.id = f.id;
    a.map_id = r.id;
    a.entity_id = f.entity_id.empty() ? "geometry-only" : f.entity_id;
    a.kind = static_cast<regional::Kind>(f.kind);
    for (const auto &p : f.paths) {
      std::vector<regional::Point> out;
      for (auto xy : p)
        out.push_back({std::llround(xy.x), std::llround(xy.y)});
      a.paths.push_back(std::move(out));
    }
    regional::validate(m, a);
  }
}
void validate(const Region &r, const Placement &p, const World &w) {
  project::geo::validate(p.anchor);
  if (p.world_id != w.id || p.region_id != r.id || !std::isfinite(p.heading) ||
      std::abs(p.heading) > 180 || !std::isfinite(p.scale) || p.scale < 0.1 ||
      p.scale > 10 || !std::isfinite(w.radius_m) || w.radius_m < 1)
    throw std::runtime_error("Inserção inválida.");
  if (r.geographic) {
    if (p.heading != 0 || p.scale != 1 || p.anchor.longitude != 0 ||
        p.anchor.latitude != 0)
      throw std::runtime_error(
          "Referência geográfica conserva seu referencial.");
    return;
  }
  for (Point xy : std::vector<Point>{
           {0, 0}, {r.width_m, 0}, {0, r.height_m}, {r.width_m, r.height_m}}) {
    const auto g = to_world(xy, r, p, w.radius_m);
    if (std::abs(g.latitude) > 85)
      throw std::runtime_error("Inserção ultrapassa a cobertura de latitude.");
  }
}
Catalog Repository::catalog() const {
  SqliteDatabase db(database(project_));
  Catalog c;
  c.project_id = owner(db);
  if (!installed(db))
    return c;
  SqliteTransaction tx(db, SqliteTransaction::Mode::Deferred);
  c.epoch = db.query_integer("SELECT epoch FROM unified_cartography_meta");
  auto w = db.prepare("SELECT id,name,planet_id,earth,radius FROM "
                      "unified_worlds WHERE project_id=? ORDER BY earth,name");
  w.bind(1, c.project_id);
  while (w.step())
    c.worlds.push_back({w.column_text(0), w.column_text(1), w.column_text(2),
                        w.column_integer(3) != 0,
                        parse_number(w.column_text(4))});
  auto r = db.prepare(
      "SELECT id FROM unified_regions WHERE project_id=? ORDER BY name");
  r.bind(1, c.project_id);
  while (r.step())
    c.regions.push_back(read_region(db, r.column_text(0), false));
  auto p = db.prepare(
      "SELECT "
      "id,world_id,region_id,longitude,latitude,heading,scale,enabled,revision "
      "FROM unified_placements WHERE project_id=? ORDER BY rowid");
  p.bind(1, c.project_id);
  while (p.step())
    c.placements.push_back(
        {p.column_text(0),
         p.column_text(1),
         p.column_text(2),
         {parse_number(p.column_text(3)), parse_number(p.column_text(4))},
         parse_number(p.column_text(5)),
         parse_number(p.column_text(6)),
         p.column_integer(7) != 0,
         p.column_integer(8)});
  tx.commit();
  return c;
}
Region Repository::region(const std::string &id, bool geometry, unsigned mask,
                          const std::vector<project::geo::Bounds> &bounds,
                          GeometryReadCache *cache) const {
  SqliteDatabase db(database(project_));
  if (!installed(db))
    throw std::runtime_error("Projeto sem composição cartográfica.");
  SqliteTransaction tx(db, SqliteTransaction::Mode::Deferred);
  if (cache)
    cache->bind_scope(std::filesystem::weakly_canonical(project_).string() +
                      ":" + owner(db));
  auto r = read_region(db, id, geometry, mask, bounds, cache);
  tx.commit();
  return r;
}
Region Repository::origin(const std::string &id, unsigned mask,
                          GeometryReadCache *cache) const {
  if (mask > 255)
    throw std::runtime_error("Camada inválida.");
  SqliteDatabase db(database(project_));
  SqliteTransaction tx(db, SqliteTransaction::Mode::Deferred);
  auto q = db.prepare(
      "SELECT base_snapshot FROM unified_regions WHERE id=? AND project_id=?");
  q.bind(1, id);
  q.bind(2, owner(db));
  if (!q.step() || q.column_text(0).empty())
    throw std::runtime_error("Região não possui versão de partida.");
  const auto baseline = json::parse(q.column_text(0));
  auto r = read_region(db, baseline.at("parent").as_string(), false);
  r.revision = baseline.at("revision").as_integer();
  r.features.clear();
  r.frozen = true;
  std::size_t count = 0;
  for (const auto &entry : baseline.at("features").as_array()) {
    Feature f;
    f.id = entry.at("id").as_string();
    f.region_id = r.id;
    f.origin_id = entry.at("origin").as_string();
    f.entity_id = entry.at("entity").as_string();
    f.external_id = entry.at("external").as_string();
    f.name = entry.at("name").as_string();
    f.note = entry.at("note").as_string();
    f.geometry_id = entry.at("geometry").as_string();
    f.revision = entry.at("revision").as_integer();
    f.kind = static_cast<Kind>(entry.at("kind").as_integer());
    f.layer = static_cast<Layer>(entry.at("layer").as_integer());
    if (static_cast<int>(f.kind) < 0 || static_cast<int>(f.kind) > 13 ||
        f.layer != layer_for(f.kind))
      throw std::runtime_error("Versão de partida inválida.");
    if (!(mask & (1U << static_cast<unsigned>(f.layer))))
      continue;
    if (cache) {
      auto geometry =
          db.prepare("SELECT raw_bytes,length(data) FROM unified_geometries "
                     "WHERE id=? AND project_id=?");
      geometry.bind(1, f.geometry_id);
      geometry.bind(2, owner(db));
      if (!geometry.step())
        throw std::runtime_error("Bloco de geometria ausente.");
      const auto raw = geometry.column_integer(0),
                 compressed = geometry.column_integer(1);
      if (raw <= 0 || raw > static_cast<std::int64_t>(maximum_geometry) ||
          compressed <= 0 || compressed > 8 * 1024 * 1024)
        throw std::runtime_error("Tamanho de bloco inválido.");
      cache->bind_scope(std::filesystem::weakly_canonical(project_).string() +
                        ":" + owner(db));
      f.paths = *cache->read(f.geometry_id + ":" + std::to_string(raw) + ":" +
                                 std::to_string(compressed),
                             [&] { return get_geometry(db, f.geometry_id); });
    } else
      f.paths = get_geometry(db, f.geometry_id);
    for (const auto &part : f.paths)
      count += part.size();
    if (count > 150000)
      throw std::runtime_error("Versão de partida excede orçamento.");
    validate(r, f);
    r.features.push_back(std::move(f));
    if (r.features.size() > 1000)
      throw std::runtime_error("Versão de partida excessiva.");
  }
  tx.commit();
  return r;
}
View Repository::view(const std::string &world) const {
  SqliteDatabase db(database(project_));
  View out;
  if (!installed(db))
    return out;
  auto q = db.prepare(
      "SELECT payload FROM unified_views WHERE world_id=? AND project_id=?");
  q.bind(1, world);
  q.bind(2, owner(db));
  if (!q.step())
    return out;
  const auto v = json::parse(q.column_text(0));
  out.camera = {{number(v.at("lon")), number(v.at("lat"))},
                number(v.at("zoom"))};
  out.mask = static_cast<unsigned>(v.at("mask").as_integer());
  out.selected_placement = v.at("selected").as_string();
  if (auto it = v.as_object().find("mercator"); it != v.as_object().end())
    out.mercator = it->second.as_boolean();
  if (auto it = v.as_object().find("relief"); it != v.as_object().end())
    out.relief = it->second.as_boolean();
  if (auto it = v.as_object().find("depths"); it != v.as_object().end())
    out.depths = it->second.as_boolean();
  if (auto it = v.as_object().find("biome_landscape");
      it != v.as_object().end())
    out.biome_landscape = it->second.as_boolean();
  if (auto it = v.as_object().find("biomes"); it != v.as_object().end())
    out.biomes = it->second.as_boolean();
  if (auto it = v.as_object().find("ecoregions"); it != v.as_object().end())
    out.ecoregions = it->second.as_boolean();
  if (auto it = v.as_object().find("hydro_basins"); it != v.as_object().end())
    out.hydro_basins = it->second.as_boolean();
  if (auto it = v.as_object().find("dry_season"); it != v.as_object().end())
    out.dry_season = it->second.as_boolean();
  if (auto it = v.as_object().find("display_quality");
      it != v.as_object().end()) {
    const auto quality = it->second.as_integer();
    if (quality < 0 || quality > 2)
      throw std::runtime_error("Qualidade de exibição inválida.");
    out.display_quality = static_cast<int>(quality);
  }
  if (out.display_quality < 0 || out.display_quality > 2)
    throw std::runtime_error("Qualidade de exibição inválida.");
  if (auto it = v.as_object().find("ecology_opacity");
      it != v.as_object().end())
    out.ecology_opacity = number(it->second);
  if (!std::isfinite(out.ecology_opacity) || out.ecology_opacity < 0 ||
      out.ecology_opacity > 1)
    throw std::runtime_error("Opacidade ecológica inválida.");
  if (!std::isfinite(out.camera.zoom) || out.camera.zoom < 0.5 ||
      out.camera.zoom > 16384 || out.mask > 255)
    throw std::runtime_error("Composição inválida.");
  project::geo::validate(out.camera.center);
  return out;
}
void Repository::save_view(const std::string &world, const View &v) const {
  project::geo::validate(v.camera.center);
  if (v.display_quality < 0 || v.display_quality > 2)
    throw std::runtime_error("Qualidade de exibição inválida.");
  if (!std::isfinite(v.camera.zoom) || v.camera.zoom < 0.5 ||
      v.camera.zoom > 16384 || v.mask > 255)
    throw std::runtime_error("Composição inválida.");
  SqliteDatabase db(database(project_));
  if (!installed(db))
    return;
  auto q = db.prepare(
      "INSERT INTO unified_views(world_id,project_id,payload) VALUES(?,?,?) ON "
      "CONFLICT(world_id) DO UPDATE SET payload=excluded.payload WHERE "
      "unified_views.project_id=excluded.project_id");
  q.bind(1, world);
  q.bind(2, owner(db));
  if (!std::isfinite(v.ecology_opacity) || v.ecology_opacity < 0 ||
      v.ecology_opacity > 1)
    throw std::runtime_error("Opacidade ecológica inválida.");
  q.bind(3,
         "{\"lon\":" + decimal(v.camera.center.longitude) +
             ",\"lat\":" + decimal(v.camera.center.latitude) +
             ",\"zoom\":" + decimal(v.camera.zoom) +
             ",\"mask\":" + std::to_string(v.mask) + ",\"selected\":" +
             json::serialize(V(v.selected_placement), false) +
             ",\"relief\":" + (v.relief ? "true" : "false") +
             ",\"mercator\":" + (v.mercator ? "true" : "false") +
             ",\"depths\":" + (v.depths ? "true" : "false") +
             ",\"biome_landscape\":" + (v.biome_landscape ? "true" : "false") +
             ",\"display_quality\":" + std::to_string(v.display_quality) +
             ",\"biomes\":" + (v.biomes ? "true" : "false") +
             ",\"ecoregions\":" + (v.ecoregions ? "true" : "false") +
             ",\"ecology_opacity\":" + decimal(v.ecology_opacity) +
             ",\"hydro_basins\":" + (v.hydro_basins ? "true" : "false") +
             ",\"dry_season\":" + (v.dry_season ? "true" : "false") + "}");
  q.run();
}
World Repository::accept_generation(const project::geo::GeneratedPlanet &g,
                                    const std::string &parent,
                                    std::int64_t expected_epoch,
                                    int expected_terrain, bool copy_vectors,
                                    const AuthoringOptions &options,
                                    const AuthoringReport &report) const {
  project::geo::validate_terrain_pyramid(g.planet, g.chunks);
  if ((g.planet.generator != 2 && g.planet.generator != 3 &&
       !(options.exact_copy && g.planet.generator == 1)) ||
      g.planet.terrain_revision != 0)
    throw std::runtime_error("Prévia de geração inválida.");
  if (!std::isfinite(options.feather_degrees) || options.feather_degrees < .1 ||
      options.feather_degrees > 15 ||
      ((options.preserve_locks || options.preserve_region ||
        options.guide_vectors) &&
       (g.planet.generator != 3 || parent.empty())) ||
      ((options.preserve_region || options.guide_vectors) &&
       (!copy_vectors || options.placement_id.empty())) ||
      (options.exact_copy && parent.empty()))
    throw std::runtime_error("Contexto de derivação/geração inválido.");
  if ((options.landform != "mixed" && options.landform != "cordillera" &&
       options.landform != "plateau" && options.landform != "basin") ||
      !std::isfinite(options.formation_strength) ||
      options.formation_strength < 0 || options.formation_strength > 1 ||
      !std::isfinite(options.formation_heading) ||
      options.formation_heading < -180 || options.formation_heading > 180 ||
      !std::isfinite(options.slope_softening) || options.slope_softening < 0 ||
      options.slope_softening > 1 || !std::isfinite(options.ridge_detail) ||
      options.ridge_detail < 0 || options.ridge_detail > 1 ||
      !std::isfinite(options.talus_strength) || options.talus_strength < 0 ||
      options.talus_strength > 1 || !std::isfinite(options.fluvial_strength) ||
      options.fluvial_strength < 0 || options.fluvial_strength > 1 ||
      !std::isfinite(options.fine_relief) || options.fine_relief < 0 ||
      options.fine_relief > 1 ||
      (g.planet.generator != 3 &&
       (options.landform != "mixed" || options.slope_softening > 0 ||
        options.ridge_detail > 0 || options.talus_strength > 0 ||
        options.fluvial_strength > 0 || options.fine_relief > 0)))
    throw std::runtime_error("Receita de formação inválida.");
  const auto fingerprint = terrain_hash(g);
  SqliteDatabase db(database(project_));
  SqliteTransaction tx(db);
  install(db);
  if (db.query_integer("SELECT epoch FROM unified_cartography_meta") !=
      expected_epoch)
    throw std::runtime_error(
        "O Projeto mudou durante a prévia; gere novamente.");
  install_quality_storage(db);
  if (db.query_integer(
          "SELECT (SELECT count(*) FROM cartographic_planets)+(SELECT count(*) "
          "FROM procedural_planets)+(SELECT count(*) FROM authored_planets)") >=
      100)
    throw std::runtime_error("Limite de 100 planetas neste Projeto.");
  if ((options.preserve_region || options.guide_vectors)) {
    auto placement = db.prepare(
        "SELECT p.region_id,r.geographic FROM unified_placements p JOIN "
        "unified_regions r ON r.id=p.region_id AND r.project_id=p.project_id "
        "WHERE p.id=? AND p.world_id=? AND p.project_id=? AND p.enabled=1");
    placement.bind(1, options.placement_id);
    placement.bind(2, parent);
    placement.bind(3, owner(db));
    if (!placement.step() || placement.column_integer(1) != 0)
      throw std::runtime_error(
          "A região orientadora não pertence ao mundo de partida.");
  }
  std::vector<Placement> placements;
  std::vector<project::geo::TerrainLock> source_locks;
  if (!parent.empty()) {
    auto source = read_world(db, parent);
    if (source.earth)
      throw std::runtime_error(
          "Uma geração fictícia não substitui a referência real.");
    auto q = prepare_terrain(db,
                             "SELECT terrain_revision FROM "
                             "cartographic_planets WHERE id=? AND project_id=?",
                             source.planet_id);
    q.bind(1, source.planet_id);
    q.bind(2, owner(db));
    if (!q.step() || q.column_integer(0) != expected_terrain)
      throw std::runtime_error("O relevo de origem mudou durante a prévia.");
    if (options.exact_copy || options.preserve_locks) {
      source_locks = persistence::SqliteCartographyRepository{}.terrain_locks(
          project_, source.planet_id);
      if (locks_hash(source_locks) != report.source_locks_sha256)
        throw std::runtime_error(
            "As proteções mudaram durante a prévia; gere novamente.");
    }
    if (options.exact_copy) {
      const auto original = load_terrain(project_, source.planet_id);
      if (terrain_hash(original) != fingerprint ||
          original.planet.generator != g.planet.generator ||
          original.planet.radius_m != g.planet.radius_m ||
          original.planet.detail != g.planet.detail ||
          original.planet.seed != g.planet.seed ||
          original.planet.water_percent != g.planet.water_percent ||
          original.planet.fragmentation != g.planet.fragmentation ||
          original.planet.height_m != g.planet.height_m ||
          original.planet.depth_m != g.planet.depth_m)
        throw std::runtime_error(
            "A derivação exata deve conservar o terreno de partida.");
    }
    if (copy_vectors) {
      auto p = db.prepare(
          "SELECT "
          "id,region_id,longitude,latitude,heading,scale,revision,enabled FROM "
          "unified_placements WHERE world_id=? AND project_id=?" +
          std::string(options.exact_copy ? "" : " AND enabled=1"));
      p.bind(1, parent);
      p.bind(2, owner(db));
      while (p.step())
        placements.push_back(
            {p.column_text(0),
             parent,
             p.column_text(1),
             {parse_number(p.column_text(2)), parse_number(p.column_text(3))},
             parse_number(p.column_text(4)),
             parse_number(p.column_text(5)),
             p.column_integer(7) != 0,
             p.column_integer(6)});
    }
  }
  const auto &p = g.planet;
  const std::string prefix = p.generator == 1   ? "cartographic"
                             : p.generator == 2 ? "procedural"
                                                : "authored";
  auto planet =
      db.prepare("INSERT INTO " + prefix +
                 "_planets(id,project_id,name,radius_m,seed,water_"
                 "percent,fragmentation,height_m,depth_m,detail,generator,"
                 "created_at) VALUES(?,?,?,?,?,?,?,?,?,?,?,?)");
  planet.bind(1, p.id);
  planet.bind(2, owner(db));
  planet.bind(3, p.name);
  planet.bind(4, p.radius_m);
  planet.bind(5, p.seed);
  planet.bind(6, static_cast<std::int64_t>(p.water_percent));
  planet.bind(7, static_cast<std::int64_t>(p.fragmentation));
  planet.bind(8, static_cast<std::int64_t>(p.height_m));
  planet.bind(9, static_cast<std::int64_t>(p.depth_m));
  planet.bind(10, static_cast<std::int64_t>(p.detail));
  planet.bind(11, static_cast<std::int64_t>(p.generator));
  planet.bind(12, p.created_at);
  planet.run();
  auto chunk = db.prepare("INSERT INTO " + prefix +
                          "_chunks(planet_id,level,x,y,elevation) "
                          "VALUES(?,?,?,?,?)");
  for (const auto &c : g.chunks) {
    std::array<std::uint8_t, 8192> bytes{};
    for (std::size_t i = 0; i < c.elevation.size(); ++i) {
      const auto bits = static_cast<std::uint16_t>(c.elevation[i]);
      bytes[2 * i] = static_cast<std::uint8_t>(bits & 255);
      bytes[2 * i + 1] = static_cast<std::uint8_t>(bits >> 8);
    }
    chunk.bind(1, p.id);
    chunk.bind(2, static_cast<std::int64_t>(c.key.level));
    chunk.bind(3, static_cast<std::int64_t>(c.key.x));
    chunk.bind(4, static_cast<std::int64_t>(c.key.y));
    chunk.bind_blob(5, bytes);
    chunk.run();
    chunk.reset();
  }
  World world{project::new_uuid(), p.name, p.id, false,
              static_cast<double>(p.radius_m)};
  auto w = db.prepare(
      "INSERT INTO unified_worlds(id,project_id,name,planet_id,earth,radius) "
      "VALUES(?,?,?,?,0,?)");
  w.bind(1, world.id);
  w.bind(2, owner(db));
  w.bind(3, world.name);
  w.bind(4, world.planet_id);
  w.bind(5, decimal(world.radius_m));
  w.run();
  std::map<std::string, std::string> placement_copies;
  for (auto placement : placements) {
    const auto source = placement.region_id;
    const auto old_id = placement.id;
    placement.id = project::new_uuid();
    placement_copies.emplace(old_id, placement.id);
    placement.world_id = world.id;
    placement.region_id = clone_region(
        db, source,
        read_region(db, source, false).name +
            (options.exact_copy ? " — derivação exata" : " — nova geração"));
    placement.revision = 0;
    validate(read_region(db, placement.region_id, false), placement, world);
    add_placement(db, placement);
  }
  const auto recipe = json::serialize(
      V::Object{{"generator", p.generator},
                {"authoring", json::parse(authoring_recipe(options, report))},
                {"seed", p.seed},
                {"water_percent", p.water_percent},
                {"fragmentation", p.fragmentation},
                {"height_m", p.height_m},
                {"depth_m", p.depth_m},
                {"detail", p.detail},
                {"radius_m", p.radius_m}},
      false);
  auto provenance =
      db.prepare("INSERT INTO procedural_worlds VALUES(?,?,?,?,?,?,?)");
  provenance.bind(1, world.id);
  provenance.bind(2, owner(db));
  if (parent.empty())
    provenance.bind_null(3);
  else
    provenance.bind(3, parent);
  provenance.bind(4, static_cast<std::int64_t>(expected_terrain));
  provenance.bind(5, recipe);
  provenance.bind(6, fingerprint);
  provenance.bind(7, project::utc_now());
  provenance.run();
  for (auto lock : source_locks) {
    lock.id = project::new_uuid();
    lock.planet_id = p.id;
    auto add =
        db.prepare("INSERT INTO " + prefix +
                   "_terrain_locks(id,project_id,planet_id,name,longitude_e6,"
                   "latitude_e6,radius_e6,created_at) VALUES(?,?,?,?,?,?,?,?)");
    add.bind(1, lock.id);
    add.bind(2, owner(db));
    add.bind(3, p.id);
    add.bind(4, lock.name);
    add.bind(5, static_cast<std::int64_t>(
                    std::llround(lock.center.longitude * 1e6)));
    add.bind(
        6, static_cast<std::int64_t>(std::llround(lock.center.latitude * 1e6)));
    add.bind(
        7, static_cast<std::int64_t>(std::llround(lock.radius_degrees * 1e6)));
    add.bind(8, lock.created_at);
    add.run();
  }
  if (options.exact_copy) {
    auto saved = db.prepare(
        "SELECT payload FROM unified_views WHERE world_id=? AND project_id=?");
    saved.bind(1, parent);
    saved.bind(2, owner(db));
    if (saved.step()) {
      auto v = json::parse(saved.column_text(0));
      auto fields = v.as_object();
      const auto selected = v.at("selected").as_string();
      fields["selected"] = placement_copies.contains(selected)
                               ? placement_copies.at(selected)
                               : "";
      auto view = db.prepare("INSERT INTO unified_views VALUES(?,?,?)");
      view.bind(1, world.id);
      view.bind(2, owner(db));
      view.bind(3, json::serialize(fields, false));
      view.run();
    }
  }
  if (options.exact_copy) {
    clone_ecology_binding(db, parent, world.id, p.id, expected_terrain);
    clone_hydro_binding(db, parent, world.id, p.id, expected_terrain);
  } else if (!parent.empty()) {
    clone_ecology_binding(db, parent, world.id, p.id, expected_terrain, false);
    clone_hydro_binding(db, parent, world.id, p.id, expected_terrain, false);
  }
  touch(db,
        options.exact_copy ? "fork_world_exact" : "accept_procedural_world");
  tx.commit();
  return world;
}

World Repository::fork_world(const std::string &id, const std::string &name,
                             std::int64_t epoch, int revision) const {
  if (name.empty() || name.size() > 512)
    throw std::runtime_error("Nome da derivação inválido.");
  const auto c = catalog();
  auto source = std::find_if(c.worlds.begin(), c.worlds.end(),
                             [&](const auto &w) { return w.id == id; });
  if (source == c.worlds.end() || c.epoch != epoch)
    throw std::runtime_error("Mundo de partida mudou; recarregue.");
  if (!source->earth) {
    auto g = load_terrain(project_, source->planet_id);
    if (g.planet.terrain_revision != revision)
      throw std::runtime_error("Terreno de partida mudou; recarregue.");
    g.planet.id = project::new_uuid();
    g.planet.name = name;
    g.planet.terrain_revision = 0;
    g.planet.created_at = project::utc_now();
    AuthoringOptions options;
    options.exact_copy = true;
    AuthoringReport report;
    report.source_locks_sha256 =
        locks_hash(persistence::SqliteCartographyRepository{}.terrain_locks(
            project_, source->planet_id));
    return accept_generation(g, id, epoch, revision, true, options, report);
  }
  SqliteDatabase db(database(project_));
  SqliteTransaction tx(db);
  if (db.query_integer("SELECT epoch FROM unified_cartography_meta") != epoch)
    throw std::runtime_error("A composição mudou; recarregue.");
  install_quality_storage(db);
  if (db.query_integer("SELECT count(*) FROM unified_worlds") >= 100)
    throw std::runtime_error("Limite de 100 mundos.");
  World result{project::new_uuid(), name, {}, true, source->radius_m};
  auto add = db.prepare("INSERT INTO unified_worlds VALUES(?,?,?,?,1,?)");
  add.bind(1, result.id);
  add.bind(2, owner(db));
  add.bind(3, name);
  add.bind(4, "");
  add.bind(5, decimal(result.radius_m));
  add.run();
  std::map<std::string, std::string> copies;
  for (auto placement : c.placements)
    if (placement.world_id == id) {
      const auto original = placement.id;
      placement.id = project::new_uuid();
      copies[original] = placement.id;
      placement.world_id = result.id;
      placement.region_id = clone_region(
          db, placement.region_id,
          read_region(db, placement.region_id, false).name + " — derivação");
      placement.revision = 0;
      add_placement(db, placement);
    }
  auto q = db.prepare(
      "SELECT payload FROM unified_views WHERE world_id=? AND project_id=?");
  q.bind(1, id);
  q.bind(2, owner(db));
  if (q.step()) {
    auto v = json::parse(q.column_text(0));
    auto fields = v.as_object();
    const auto selected = v.at("selected").as_string();
    fields["selected"] = copies.contains(selected) ? copies.at(selected) : "";
    auto view = db.prepare("INSERT INTO unified_views VALUES(?,?,?)");
    view.bind(1, result.id);
    view.bind(2, owner(db));
    view.bind(3, json::serialize(fields, false));
    view.run();
  }
  auto origin =
      db.prepare("INSERT INTO procedural_worlds VALUES(?,?,?,-1,?,'',?)");
  origin.bind(1, result.id);
  origin.bind(2, owner(db));
  origin.bind(3, id);
  origin.bind(4, "{\"operation\":\"exact_vector_fork\"}");
  origin.bind(5, project::utc_now());
  origin.run();
  touch(db, "fork_real_composition");
  tx.commit();
  return result;
}

AuthoringOptions Repository::formation_options(const std::string &world) const {
  SqliteDatabase db(database(project_));
  AuthoringOptions out;
  if (!db.query_integer(
          "SELECT count(*) FROM sqlite_master WHERE name='procedural_worlds'"))
    return out;
  std::string current = world;
  std::set<std::string> seen;
  for (int depth = 0; depth < 32 && !current.empty(); ++depth) {
    if (!seen.insert(current).second)
      throw std::runtime_error("Ciclo na origem da formação.");
    auto q = db.prepare("SELECT recipe,COALESCE(parent_world_id,'') FROM "
                        "procedural_worlds WHERE world_id=? AND project_id=?");
    q.bind(1, current);
    q.bind(2, owner(db));
    if (!q.step())
      return out;
    const auto recipe = json::parse(q.column_text(0));
    const auto it = recipe.as_object().find("authoring");
    if (it == recipe.as_object().end())
      return out;
    const auto &fields = it->second.as_object();
    if (auto op = fields.find("operation");
        op != fields.end() && op->second.as_string() == "exact_fork") {
      current = q.column_text(1);
      continue;
    }
    if (auto value = fields.find("landform"); value != fields.end())
      out.landform = value->second.as_string();
    if (auto value = fields.find("formation_strength"); value != fields.end())
      out.formation_strength = number(value->second);
    if (auto value = fields.find("formation_heading"); value != fields.end())
      out.formation_heading = number(value->second);
    if (auto value = fields.find("slope_softening"); value != fields.end())
      out.slope_softening = number(value->second);
    if (auto value = fields.find("ridge_detail"); value != fields.end())
      out.ridge_detail = number(value->second);
    if (auto value = fields.find("fine_relief"); value != fields.end())
      out.fine_relief = number(value->second);
    if (auto value = fields.find("fluvial_strength"); value != fields.end())
      out.fluvial_strength = number(value->second);
    if (auto value = fields.find("talus_strength"); value != fields.end())
      out.talus_strength = number(value->second);
    return out;
  }
  if (!current.empty())
    throw std::runtime_error(
        "Histórico da formação excede o limite de leitura.");
  return out;
}

RegionAdoption Repository::adopt_region(
    const Region &input, const std::optional<Region> &baseline,
    const std::string &world_id, Coordinate anchor, std::int64_t expected_epoch,
    bool detach_links, const std::string &source_project, double heading, double scale) const {
  const auto check = [](const Region &r) {
    if (r.id.empty() || r.name.empty() || r.name.size() > 180 ||
        !std::isfinite(r.width_m) || !std::isfinite(r.height_m) ||
        r.width_m < 1 || r.height_m < 1 || r.width_m > 10000000 || r.height_m > 10000000 ||
        r.source.size() > 65536 || r.features.size() > 1000 ||
        (!r.geographic && (r.width_m < 1000 || r.height_m < 1000 ||
                          r.width_m > 2000000 || r.height_m > 2000000)))
      throw std::runtime_error("Nome, dimensões ou quantidade de elementos inválidos.");
    std::set<std::string> ids;
    std::size_t vertices = 0;
    for (const auto &f : r.features) {
      validate(r, f);
      if (!ids.insert(f.id).second || f.name.empty() || f.name.size() > 512 ||
          f.note.size() > 16384 || f.external_id.size() > 2048)
        throw std::runtime_error("Elemento repetido ou propriedades excessivas.");
      for (const auto &part : f.paths) vertices += part.size();
    }
    if (vertices > 150000)
      throw std::runtime_error("O recorte excede 150.000 vértices; aproxime o atlas.");
  };
  check(input);
  if (baseline) {
    check(*baseline);
    if (baseline->geographic != input.geographic ||
        baseline->width_m != input.width_m || baseline->height_m != input.height_m)
      throw std::runtime_error("O referencial da origem diverge da região.");
  }
  SqliteDatabase db(database(project_));
  SqliteTransaction tx(db);
  install(db);
  if (source_project.size()>180) throw std::runtime_error("Identidade de origem inválida.");
  if (!detach_links && !source_project.empty() && source_project!=owner(db)) {
    for (const auto *r:{&input,baseline?&*baseline:nullptr}) if (r)
      for (const auto &f:r->features) if (!f.entity_id.empty())
        throw std::runtime_error("Confirme a importação sem vínculos narrativos do Projeto de origem.");
  }
  if (db.query_integer("SELECT epoch FROM unified_cartography_meta") != expected_epoch)
    throw std::runtime_error("A cartografia mudou. Reabra a preparação; nada foi criado.");
  require_kind_contract(db,input);
  if (baseline) require_kind_contract(db,*baseline);
  if (db.query_integer("SELECT count(*) FROM unified_regions") + (baseline ? 2 : 1) > 100)
    throw std::runtime_error("Limite de 100 regiões atingido.");
  World w;
  if (!world_id.empty()) w = read_world(db, world_id);
  else {
    auto find = db.prepare("SELECT id FROM unified_worlds WHERE project_id=? AND earth=? "
                           "AND planet_id='' ORDER BY name LIMIT 1");
    find.bind(1, owner(db)); find.bind(2, input.geographic ? 1 : 0);
    if (find.step()) w = read_world(db, find.column_text(0));
    else {
      w = {project::new_uuid(), input.geographic ? "Terra — regiões autorais" :
                                                       "Regiões do Projeto", {}, input.geographic, 6371000};
      auto add = db.prepare("INSERT INTO unified_worlds(id,project_id,name,planet_id,earth,radius) "
                             "VALUES(?,?,?,'',?,?)");
      add.bind(1,w.id); add.bind(2,owner(db)); add.bind(3,w.name);
      add.bind(4,w.earth ? 1 : 0); add.bind(5,decimal(w.radius_m)); add.run();
    }
  }
  const auto reset = [&](Region r, bool frozen) {
    r.id = project::new_uuid(); r.parent_id.clear(); r.revision = 0; r.frozen = frozen;
    for (auto &f : r.features) {
      f.id = project::new_uuid(); f.region_id = r.id; f.revision = 0;
      if (detach_links && !f.entity_id.empty()) {
        f.note += "\nVínculo de origem: "+source_project+" / entidade "+f.entity_id+
                  ". Sem vínculo narrativo no destino.";
        if (f.note.size()>16384) throw std::runtime_error("Nota de origem excessiva.");
        f.entity_id.clear();
      }
      f.geometry_id = put_geometry(db, f.paths);
    }
    return r;
  };
  auto r = reset(input, false);
  if (!source_project.empty()) {
    r.source="Transferida do Projeto "+source_project+" / região "+input.id+
      " / revisão "+std::to_string(input.revision)+"\n"+r.source;
    if (r.source.size()>65536) throw std::runtime_error("Histórico de origem excessivo.");
  }
  std::string snapshot;
  if (baseline) {
    auto origin = reset(*baseline, true);
    origin.name = input.name;
    add_region_row(db, origin);
    V::Array entries;
    std::map<std::string, std::string> origins;
    for (std::size_t n=0; n<origin.features.size(); ++n) {
      auto &f = origin.features[n];
      origins[baseline->features[n].id] = f.id;
      add_feature_row(db, f);
      entries.emplace_back(V::Object{{"id",f.id},{"origin",f.origin_id},{"entity",f.entity_id},
        {"external",f.external_id},{"name",f.name},{"note",f.note},{"geometry",f.geometry_id},
        {"revision",f.revision},{"kind",static_cast<int>(f.kind)},{"layer",static_cast<int>(f.layer)}});
    }
    for (auto &f : r.features)
      if (origins.contains(f.origin_id)) f.origin_id = origins.at(f.origin_id);
    r.parent_id = origin.id;
    snapshot = json::serialize(V::Object{{"parent",origin.id},{"revision",0},
                                         {"features",std::move(entries)}}, false);
  }
  add_region_row(db, r);
  if (!snapshot.empty()) {
    auto save = db.prepare("UPDATE unified_regions SET base_snapshot=? WHERE id=? AND project_id=?");
    save.bind(1,snapshot); save.bind(2,r.id); save.bind(3,owner(db)); save.run();
  }
  for (const auto &f : r.features) add_feature_row(db,f);
  Placement p;
  p.id = project::new_uuid(); p.world_id = w.id; p.region_id = r.id;
  p.anchor = r.geographic ? Coordinate{0,0} : anchor;
  p.heading=heading;p.scale=scale;
  validate(r,p,w);
  add_placement(db,p);
  touch(db,"adopt_authored_region");
  tx.commit();
  return {w,std::move(r),p};
}

Feature Repository::add_feature(const std::string &id, std::int64_t revision, Feature f) const {
  SqliteDatabase db(database(project_));
  SqliteTransaction tx(db);
  auto r = read_region(db,id,true);
  if (r.frozen || r.revision != revision || r.features.size() >= 1000)
    throw std::runtime_error("A região mudou, está preservada ou atingiu o limite. Recarregue.");
  f.id=project::new_uuid(); f.region_id=id; f.revision=0; f.geometry_id.clear(); f.origin_id.clear();
  if (f.name.empty() || f.name.size()>512 || f.note.size()>16384)
    throw std::runtime_error("Preencha um nome válido para o elemento.");
  validate(r,f);
  std::size_t vertices=0;
  for (const auto &existing:r.features)
    for (const auto &part:existing.paths) vertices+=part.size();
  for (const auto &part:f.paths) vertices+=part.size();
  if (vertices>150000) throw std::runtime_error("A região excederia 150.000 vértices.");
  Region contract;contract.features.push_back(f);require_kind_contract(db,contract);
  add_feature_row(db,f);
  auto bump=db.prepare("UPDATE unified_regions SET revision=revision+1 WHERE id=? AND project_id=?");
  bump.bind(1,id); bump.bind(2,owner(db)); bump.run();
  touch(db,"create_authored_feature");
  tx.commit();
  f.geometry_id=content_hash(f.paths);
  return f;
}

void Repository::add_world(const World &w) const {
  if (w.id.empty() || w.name.empty() || w.radius_m < 1 ||
      !std::isfinite(w.radius_m))
    throw std::runtime_error("Mundo inválido.");
  SqliteDatabase db(database(project_));
  SqliteTransaction tx(db);
  install(db);
  auto q = db.prepare(
      "INSERT INTO unified_worlds(id,project_id,name,planet_id,earth,radius) "
      "VALUES(?,?,?,?,?,?)");
  q.bind(1, w.id);
  q.bind(2, owner(db));
  q.bind(3, w.name);
  q.bind(4, w.planet_id);
  q.bind(5, w.earth ? 1 : 0);
  q.bind(6, decimal(w.radius_m));
  q.run();
  touch(db, "create_unified_world");
  tx.commit();
}
void Repository::add_region(const Region &r) const {
  if (r.id.empty() || r.name.empty() || r.features.empty() ||
      r.features.size() > 1000)
    throw std::runtime_error("Região inválida.");
  for (const auto &f : r.features)
    validate(r, f);
  SqliteDatabase db(database(project_));
  SqliteTransaction tx(db);
  install(db);
  require_kind_contract(db,r);
  add_region_row(db, r);
  for (const auto &f : r.features)
    add_feature_row(db, f);
  touch(db, "create_unified_region");
  tx.commit();
}
Placement Repository::insert(const std::string &source,
                             const std::string &world, Placement p,
                             bool derive) const {
  SqliteDatabase db(database(project_));
  SqliteTransaction tx(db);
  if (!installed(db))
    throw std::runtime_error("Compositor não preparado.");
  auto region = read_region(db, source, false);
  auto w = read_world(db, world);
  p.world_id = world;
  p.region_id = source;
  validate(region, p, w);
  if (derive) {
    p.region_id = clone_region(db, source, region.name + " — trabalho");
  }
  p.id = project::new_uuid();
  p.revision = 0;
  add_placement(db, p);
  touch(db, "insert_unified_region");
  tx.commit();
  return p;
}
Placement Repository::move(const Placement &expected, Placement desired) const {
  if (expected.id != desired.id || expected.region_id != desired.region_id ||
      expected.world_id != desired.world_id)
    throw std::runtime_error("Mudança de identidade da inserção recusada.");
  SqliteDatabase db(database(project_));
  SqliteTransaction tx(db);
  expected_placement(db, expected);
  validate(read_region(db, desired.region_id, false), desired,
           read_world(db, desired.world_id));
  auto q = db.prepare("UPDATE unified_placements SET "
                      "longitude=?,latitude=?,heading=?,scale=?,enabled=?,"
                      "revision=revision+1 WHERE id=? AND project_id=?");
  q.bind(1, decimal(desired.anchor.longitude));
  q.bind(2, decimal(desired.anchor.latitude));
  q.bind(3, decimal(desired.heading));
  q.bind(4, decimal(desired.scale));
  q.bind(5, desired.enabled ? 1 : 0);
  q.bind(6, desired.id);
  q.bind(7, owner(db));
  q.run();
  touch(db, "move_unified_region");
  tx.commit();
  desired.revision = expected.revision + 1;
  return desired;
}
Placement Repository::fork(const Placement &expected,
                           const std::string &name) const {
  if (name.empty() || name.size() > 180)
    throw std::runtime_error("Nome da derivação inválido.");
  SqliteDatabase db(database(project_));
  SqliteTransaction tx(db);
  expected_placement(db, expected);
  auto next = expected;
  next.region_id = clone_region(db, expected.region_id, name);
  next.id = project::new_uuid();
  next.revision = 0;
  next.enabled = true;
  add_placement(db, next);
  auto hide = db.prepare(
      "UPDATE unified_placements SET enabled=0,revision=revision+1 WHERE id=?");
  hide.bind(1, expected.id);
  hide.run();
  touch(db, "fork_unified_region");
  tx.commit();
  return next;
}
Feature Repository::replace(const Feature &expected,
                            const Feature &desired) const {
  if (expected.id != desired.id || expected.region_id != desired.region_id ||
      expected.entity_id != desired.entity_id ||
      expected.kind != desired.kind || same_geometry(expected, desired))
    throw std::runtime_error("Edição vazia ou mudança de identidade.");
  SqliteDatabase db(database(project_));
  SqliteTransaction tx(db);
  auto r = read_region(db, expected.region_id, true);
  if (r.frozen)
    throw std::runtime_error("Crie uma derivação para editar esta referência.");
  validate(r, desired);
  std::size_t vertices=0;
  for (const auto &existing:r.features) if (existing.id!=expected.id)
    for (const auto &part:existing.paths) vertices+=part.size();
  for (const auto &part:desired.paths) vertices+=part.size();
  if (vertices>150000) throw std::runtime_error("A região excederia 150.000 vértices.");
  const auto hash = put_geometry(db, desired.paths);
  auto q = db.prepare(
      "UPDATE unified_features SET geometry_id=?,revision=revision+1 WHERE "
      "id=? AND region_id=? AND project_id=? AND revision=? AND geometry_id=?");
  q.bind(1, hash);
  q.bind(2, expected.id);
  q.bind(3, r.id);
  q.bind(4, owner(db));
  q.bind(5, expected.revision);
  q.bind(6, expected.geometry_id);
  q.run();
  if (db.changes() != 1)
    throw std::runtime_error("Traçado alterado em outra operação; recarregue.");
  auto bump =
      db.prepare("UPDATE unified_regions SET revision=revision+1 WHERE id=?");
  bump.bind(1, r.id);
  bump.run();
  touch(db, "edit_unified_geometry");
  tx.commit();
  auto result = desired;
  result.geometry_id = hash;
  result.revision = expected.revision + 1;
  return result;
}
void Repository::unbind(const Feature &expected) const {
  SqliteDatabase db(database(project_));
  SqliteTransaction tx(db);
  if (read_region(db, expected.region_id, false).frozen)
    throw std::runtime_error(
        "Referência preservada; derive para alterar o vínculo.");
  auto q = db.prepare(
      "UPDATE unified_features SET name=?,entity_id=NULL,revision=revision+1 "
      "WHERE id=? AND project_id=? AND revision=? AND entity_id=?");
  q.bind(1, expected.name);
  q.bind(2, expected.id);
  q.bind(3, owner(db));
  q.bind(4, expected.revision);
  q.bind(5, expected.entity_id);
  q.run();
  if (db.changes() != 1)
    throw std::runtime_error("Vínculo mudou.");
  touch(db, "unbind_unified_feature");
  tx.commit();
}
std::size_t Repository::geometry_count() const {
  SqliteDatabase db(database(project_));
  return installed(db) ? static_cast<std::size_t>(db.query_integer(
                             "SELECT count(*) FROM unified_geometries"))
                       : 0;
}
std::size_t Repository::geometry_bytes() const {
  SqliteDatabase db(database(project_));
  return installed(db) ? static_cast<std::size_t>(db.query_integer(
                             "SELECT COALESCE(sum(length(data)),0) FROM "
                             "unified_geometries"))
                       : 0;
}
std::filesystem::path prepare_demo(const std::filesystem::path &root,
                                   const std::filesystem::path &packages) {
  auto path = regional::prepare_demo(root);
  application::ProjectService service;
  service.open(path);
  auto planets = service.cartography().planets();
  if (planets.empty()) {
    project::geo::Planet p;
    p.id = project::new_uuid();
    p.name = "Mundo de Alva";
    p.seed = 41852791;
    p.created_at = project::utc_now();
    service.cartography().accept(project::geo::generate(p));
    planets = service.cartography().planets();
  }
  Repository repo(path);
  const auto p = planets.front();
  World fictional{project::new_uuid(), "Mundo de Alva", p.id, false,
                  static_cast<double>(p.radius_m)};
  repo.add_world(fictional);
  World earth{project::new_uuid(), "Terra — referência", {}, true, 6371000};
  repo.add_world(earth);
  const auto old = regional::Repository(path).load(
      regional::Repository(path).maps().front().id);
  Region r;
  r.id = project::new_uuid();
  r.name = old.name;
  r.frozen = true;
  r.source = "CART-REG-01 / " + old.id;
  for (const auto &f : old.features) {
    Feature v;
    v.id = project::new_uuid();
    v.origin_id = f.id;
    v.region_id = r.id;
    v.entity_id = f.entity_id;
    v.name = f.name;
    v.note = f.note;
    v.kind = static_cast<Kind>(f.kind);
    v.layer = layer_for(v.kind);
    for (const auto &part : f.paths) {
      std::vector<Point> a;
      for (auto xy : part)
        a.push_back({static_cast<double>(xy.x), static_cast<double>(xy.y)});
      v.paths.push_back(std::move(a));
    }
    r.features.push_back(std::move(v));
  }
  repo.add_region(r);
  for (auto real : load_real_pilot(packages)) {
    repo.add_region(real);
    Placement i;
    i.world_id = earth.id;
    i.region_id = real.id;
    i.anchor = {0, 0};
    repo.insert(real.id, earth.id, i, false);
  }
  repo.save_view(fictional.id, {{{-42, -15}, 1}, all_layers, {}});
  repo.save_view(earth.id, {{{-52, -15}, 5},
                            (1U << static_cast<unsigned>(Layer::Boundaries)) |
                                (1U << static_cast<unsigned>(Layer::Labels)) |
                                (1U << static_cast<unsigned>(Layer::Context)),
                            {},
                            false,
                            true});
  project::geo::Planet quality = p;
  quality.id = project::new_uuid();
  quality.name = "Alva — relevo e autoria";
  quality.generator = 3;
  quality.created_at = project::utc_now();
  const auto generated = project::geo::generate(quality);
  const auto created = repo.accept_generation(
      generated, fictional.id, repo.catalog().epoch, p.terrain_revision, false);
  repo.save_view(created.id, {{{0, 0}, 1}, all_layers, {}});
  service.close();
  std::ofstream(root / "PRONTA", std::ios::trunc) << "CART-HID-01\n";
  return path;
}
} // namespace inde::carto

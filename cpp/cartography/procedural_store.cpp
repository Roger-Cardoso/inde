#include "procedural_store.hpp"
#include "inde/persistence/project_database_repository.hpp"
#include <stdexcept>
namespace inde::carto {
namespace {
bool installed(persistence::SqliteDatabase &db) {
  return db.query_integer("SELECT count(*) FROM sqlite_master WHERE "
                          "name='procedural_planets' AND type='table'") != 0;
}
} // namespace
void install_quality_storage(persistence::SqliteDatabase &db) {
  if (!installed(db)) {
    // A separate versioned provider preserves the v1 table and its
    // CHECK(generator=1).
    db.execute(R"SQL(
CREATE TABLE procedural_planets (
 id TEXT PRIMARY KEY,project_id TEXT NOT NULL REFERENCES projects(id),name TEXT NOT NULL,
 radius_m INTEGER NOT NULL,seed INTEGER NOT NULL,water_percent INTEGER NOT NULL,
 fragmentation INTEGER NOT NULL,height_m INTEGER NOT NULL,depth_m INTEGER NOT NULL,
 detail INTEGER NOT NULL CHECK(detail BETWEEN 0 AND 3),generator INTEGER NOT NULL CHECK(generator=2),
 created_at TEXT NOT NULL,terrain_revision INTEGER NOT NULL DEFAULT 0 CHECK(terrain_revision>=0),UNIQUE(id,project_id));
CREATE INDEX procedural_planets_project ON procedural_planets(project_id,name,id);
CREATE TRIGGER procedural_planet_identity BEFORE INSERT ON procedural_planets
WHEN EXISTS(SELECT 1 FROM cartographic_planets WHERE id=NEW.id) BEGIN SELECT RAISE(ABORT,'planet identity already in v1');END;
CREATE TRIGGER legacy_planet_identity BEFORE INSERT ON cartographic_planets
WHEN EXISTS(SELECT 1 FROM procedural_planets WHERE id=NEW.id) BEGIN SELECT RAISE(ABORT,'planet identity already in v2');END;
CREATE TABLE procedural_chunks(planet_id TEXT NOT NULL REFERENCES procedural_planets(id) ON DELETE CASCADE,
 level INTEGER NOT NULL CHECK(level BETWEEN 0 AND 3),x INTEGER NOT NULL CHECK(x>=0 AND x<(2<<level)),y INTEGER NOT NULL CHECK(y>=0 AND y<(1<<level)),
 elevation BLOB NOT NULL CHECK(typeof(elevation)='blob' AND length(elevation)=8192),PRIMARY KEY(planet_id,level,x,y)) WITHOUT ROWID;
CREATE TABLE procedural_terrain_locks(id TEXT PRIMARY KEY,project_id TEXT NOT NULL,planet_id TEXT NOT NULL,
 name TEXT NOT NULL,longitude_e6 INTEGER NOT NULL,latitude_e6 INTEGER NOT NULL,radius_e6 INTEGER NOT NULL,created_at TEXT NOT NULL,
 FOREIGN KEY(planet_id,project_id) REFERENCES procedural_planets(id,project_id) DEFERRABLE INITIALLY DEFERRED);
CREATE INDEX procedural_locks_planet ON procedural_terrain_locks(project_id,planet_id);
CREATE TABLE procedural_worlds(world_id TEXT PRIMARY KEY,project_id TEXT NOT NULL,parent_world_id TEXT,parent_terrain_revision INTEGER NOT NULL,
 recipe TEXT NOT NULL,initial_terrain_sha256 TEXT NOT NULL,created_at TEXT NOT NULL,
 FOREIGN KEY(world_id,project_id) REFERENCES unified_worlds(id,project_id) DEFERRABLE INITIALLY DEFERRED,
 FOREIGN KEY(parent_world_id,project_id) REFERENCES unified_worlds(id,project_id) DEFERRABLE INITIALLY DEFERRED);
)SQL");
  }
  if (!db.query_integer(
          "SELECT count(*) FROM sqlite_master WHERE name='authored_planets'")) {
    db.execute(R"SQL(
CREATE TABLE authored_planets (
 id TEXT PRIMARY KEY,project_id TEXT NOT NULL REFERENCES projects(id),name TEXT NOT NULL,
 radius_m INTEGER NOT NULL,seed INTEGER NOT NULL,water_percent INTEGER NOT NULL,
 fragmentation INTEGER NOT NULL,height_m INTEGER NOT NULL,depth_m INTEGER NOT NULL,
 detail INTEGER NOT NULL CHECK(detail BETWEEN 0 AND 3),generator INTEGER NOT NULL CHECK(generator=3),
 created_at TEXT NOT NULL,terrain_revision INTEGER NOT NULL DEFAULT 0 CHECK(terrain_revision>=0),UNIQUE(id,project_id));
CREATE TABLE authored_chunks(planet_id TEXT NOT NULL REFERENCES authored_planets(id) ON DELETE CASCADE,
 level INTEGER NOT NULL CHECK(level BETWEEN 0 AND 3),x INTEGER NOT NULL CHECK(x>=0 AND x<(2<<level)),y INTEGER NOT NULL CHECK(y>=0 AND y<(1<<level)),
 elevation BLOB NOT NULL CHECK(typeof(elevation)='blob' AND length(elevation)=8192),PRIMARY KEY(planet_id,level,x,y)) WITHOUT ROWID;
CREATE TABLE authored_terrain_locks(id TEXT PRIMARY KEY,project_id TEXT NOT NULL,planet_id TEXT NOT NULL,
 name TEXT NOT NULL,longitude_e6 INTEGER NOT NULL,latitude_e6 INTEGER NOT NULL,radius_e6 INTEGER NOT NULL,created_at TEXT NOT NULL,
 FOREIGN KEY(planet_id,project_id) REFERENCES authored_planets(id,project_id) DEFERRABLE INITIALLY DEFERRED);
CREATE INDEX authored_locks_planet ON authored_terrain_locks(project_id,planet_id);
CREATE TRIGGER authored_identity BEFORE INSERT ON authored_planets
WHEN EXISTS(SELECT 1 FROM cartographic_planets WHERE id=NEW.id) OR EXISTS(SELECT 1 FROM procedural_planets WHERE id=NEW.id)
BEGIN SELECT RAISE(ABORT,'planet identity already used');END;
CREATE TRIGGER legacy_authored_identity BEFORE INSERT ON cartographic_planets
WHEN EXISTS(SELECT 1 FROM authored_planets WHERE id=NEW.id) BEGIN SELECT RAISE(ABORT,'planet identity already in v3');END;
CREATE TRIGGER quality_authored_identity BEFORE INSERT ON procedural_planets
WHEN EXISTS(SELECT 1 FROM authored_planets WHERE id=NEW.id) BEGIN SELECT RAISE(ABORT,'planet identity already in v3');END;
)SQL");
  }
}
persistence::SqliteStatement prepare_terrain(persistence::SqliteDatabase &db,
                                             const std::string &input,
                                             const std::string &planet) {
  std::string sql = input;
  bool quality = false;
  if (installed(db)) {
    auto q = db.prepare("SELECT count(*) FROM procedural_planets WHERE id=? "
                        "AND project_id=(SELECT id FROM projects)");
    q.bind(1, planet);
    q.step();
    quality = q.column_integer(0) != 0;
  }
  bool authored = false;
  if (db.query_integer(
          "SELECT count(*) FROM sqlite_master WHERE name='authored_planets'")) {
    auto q = db.prepare("SELECT count(*) FROM authored_planets WHERE id=? AND "
                        "project_id=(SELECT id FROM projects)");
    q.bind(1, planet);
    q.step();
    authored = q.column_integer(0) != 0;
  }
  if (quality || authored)
    for (const auto &[old, replacement] :
         std::vector<std::pair<std::string, std::string>>{
             {"cartographic_planets", "procedural_planets"},
             {"cartographic_chunks", "procedural_chunks"},
             {"cartographic_terrain_locks", "procedural_terrain_locks"}}) {
      std::size_t at = 0;
      while ((at = sql.find(old, at)) != std::string::npos) {
        sql.replace(at, old.size(),
                    authored ? "authored" + replacement.substr(10)
                             : replacement);
        at += authored ? (8 + replacement.size() - 10) : replacement.size();
      }
    }
  return db.prepare(sql);
}
std::vector<project::geo::Planet>
read_all_planets(const std::filesystem::path &path) {
  const auto file = persistence::ProjectDatabaseRepository::database_path(path);
  if (!std::filesystem::is_regular_file(file))
    throw std::runtime_error("Banco do Projeto indisponível.");
  persistence::SqliteDatabase db(file);
  if (db.query_integer("SELECT count(*) FROM projects") != 1)
    throw std::runtime_error("Escopo de Projeto inválido.");
  const std::string columns =
      "id,name,radius_m,seed,water_percent,fragmentation,height_m,depth_m,"
      "detail,generator,created_at,terrain_revision";
  std::string source =
      "SELECT " + columns +
      " FROM cartographic_planets WHERE project_id=(SELECT id FROM projects)";
  if (installed(db))
    source +=
        " UNION ALL SELECT " + columns +
        " FROM procedural_planets WHERE project_id=(SELECT id FROM projects)";
  if (db.query_integer(
          "SELECT count(*) FROM sqlite_master WHERE name='authored_planets'"))
    source +=
        " UNION ALL SELECT " + columns +
        " FROM authored_planets WHERE project_id=(SELECT id FROM projects)";
  auto q =
      db.prepare("SELECT * FROM (" + source + ") ORDER BY name,id LIMIT 101");
  std::vector<project::geo::Planet> out;
  while (q.step()) {
    project::geo::Planet p{q.column_text(0),
                           q.column_text(1),
                           q.column_integer(2),
                           q.column_integer(3),
                           static_cast<int>(q.column_integer(4)),
                           static_cast<int>(q.column_integer(5)),
                           static_cast<int>(q.column_integer(6)),
                           static_cast<int>(q.column_integer(7)),
                           static_cast<int>(q.column_integer(8)),
                           static_cast<int>(q.column_integer(9)),
                           q.column_text(10),
                           static_cast<int>(q.column_integer(11))};
    project::geo::validate(p);
    out.push_back(std::move(p));
  }
  if (out.size() > 100)
    throw std::runtime_error("Limite de 100 planetas por Projeto.");
  return out;
}
} // namespace inde::carto

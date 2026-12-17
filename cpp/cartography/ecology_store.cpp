#include "ecology_store.hpp"
#include "authored_terrain.hpp"
#include "hydrology_store.hpp"
#include "inde/persistence/json.hpp"
#include "inde/persistence/project_database_repository.hpp"
#include "inde/project/manifest.hpp"
#include <algorithm>
#include <cmath>
#include <zlib.h>
namespace inde::carto {
namespace {
using namespace persistence;
using V = json::Value;
bool installed(SqliteDatabase &db) {
  return db.query_integer("SELECT count(*) FROM sqlite_master WHERE "
                          "name='ecology_versions'") != 0;
}
std::filesystem::path database(const std::filesystem::path &p) {
  auto f = ProjectDatabaseRepository::database_path(p);
  if (!std::filesystem::is_regular_file(f))
    throw std::runtime_error("Projeto indisponível.");
  return f;
}
std::string owner(SqliteDatabase &db) {
  if (db.query_integer("SELECT count(*) FROM projects") != 1)
    throw std::runtime_error("Escopo de Projeto inválido.");
  return db.query_text("SELECT id FROM projects");
}
void install_bindings(SqliteDatabase &db) {
  db.execute(
      R"SQL(CREATE TABLE IF NOT EXISTS ecology_bindings(id TEXT PRIMARY KEY,project_id TEXT NOT NULL,version_id TEXT NOT NULL,region_uid TEXT NOT NULL,entity_id TEXT NOT NULL,UNIQUE(version_id,region_uid),FOREIGN KEY(version_id,project_id) REFERENCES ecology_versions(id,project_id) DEFERRABLE INITIALLY DEFERRED,FOREIGN KEY(entity_id,project_id) REFERENCES entities(id,project_id) DEFERRABLE INITIALLY DEFERRED);)SQL");
}
void install(SqliteDatabase &db) {
  if (installed(db)) {
    install_bindings(db);
    return;
  }
  db.execute(R"SQL(
CREATE TABLE ecology_blobs(id TEXT PRIMARY KEY,project_id TEXT NOT NULL REFERENCES projects(id),raw_bytes INTEGER NOT NULL,data BLOB NOT NULL,UNIQUE(id,project_id));
CREATE TABLE ecology_versions(id TEXT PRIMARY KEY,project_id TEXT NOT NULL,world_id TEXT NOT NULL,planet_id TEXT NOT NULL,ordinal INTEGER NOT NULL,terrain_revision INTEGER NOT NULL,terrain_sha TEXT NOT NULL,width INTEGER NOT NULL,height INTEGER NOT NULL,recipe TEXT NOT NULL,regions TEXT NOT NULL,blob_id TEXT NOT NULL,parent_id TEXT,created_at TEXT NOT NULL,metadata_revision INTEGER NOT NULL DEFAULT 0,stale INTEGER NOT NULL DEFAULT 0,UNIQUE(id,project_id),UNIQUE(world_id,ordinal),
FOREIGN KEY(world_id,project_id) REFERENCES unified_worlds(id,project_id) DEFERRABLE INITIALLY DEFERRED,
FOREIGN KEY(blob_id,project_id) REFERENCES ecology_blobs(id,project_id) DEFERRABLE INITIALLY DEFERRED,
FOREIGN KEY(parent_id,project_id) REFERENCES ecology_versions(id,project_id) DEFERRABLE INITIALLY DEFERRED);
CREATE TABLE ecology_active(world_id TEXT PRIMARY KEY,project_id TEXT NOT NULL,version_id TEXT NOT NULL,revision INTEGER NOT NULL DEFAULT 0,
FOREIGN KEY(world_id,project_id) REFERENCES unified_worlds(id,project_id) DEFERRABLE INITIALLY DEFERRED,
FOREIGN KEY(version_id,project_id) REFERENCES ecology_versions(id,project_id) DEFERRABLE INITIALLY DEFERRED);
)SQL");
  install_bindings(db);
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
int binding(SqliteDatabase &db, const std::string &world) {
  if (!installed(db))
    return -1;
  auto q = db.prepare(
      "SELECT revision FROM ecology_active WHERE world_id=? AND project_id=?");
  q.bind(1, world);
  q.bind(2, owner(db));
  return q.step() ? static_cast<int>(q.column_integer(0)) : -1;
}
std::string regions_json(const Ecology &e) { return ecology_metadata(e); }
std::shared_ptr<Ecology> read(SqliteDatabase &db, const std::string &world,
                              const std::string &id, bool cells) {
  auto q =
      db.prepare("SELECT "
                 "planet_id,ordinal,terrain_revision,terrain_sha,width,height,"
                 "recipe,regions,blob_id,metadata_revision,stale FROM "
                 "ecology_versions WHERE id=? AND world_id=? AND project_id=?");
  q.bind(1, id);
  q.bind(2, world);
  q.bind(3, owner(db));
  if (!q.step())
    throw std::runtime_error("Versão ecológica não pertence a este mundo.");
  auto e = std::make_shared<Ecology>();
  e->world_id = world;
  e->version_id = id;
  e->planet_id = q.column_text(0);
  e->ordinal = static_cast<int>(q.column_integer(1));
  e->terrain_revision = static_cast<int>(q.column_integer(2));
  e->terrain_sha = q.column_text(3);
  e->width = static_cast<int>(q.column_integer(4));
  e->height = static_cast<int>(q.column_integer(5));
  e->options = ecology_options_from_json(q.column_text(6));
  const auto blob_id = q.column_text(8);
  e->metadata_revision = static_cast<int>(q.column_integer(9));
  e->stale = q.column_integer(10) != 0;
  for (const auto &table :
       {std::string("authored_planets"), std::string("procedural_planets"),
        std::string("cartographic_planets")}) {
    auto exists = db.prepare("SELECT count(*) FROM sqlite_master WHERE name=?");
    exists.bind(1, table);
    exists.step();
    if (!exists.column_integer(0))
      continue;
    auto radius = db.prepare("SELECT radius_m FROM " + table +
                             " WHERE id=? AND project_id=?");
    radius.bind(1, e->planet_id);
    radius.bind(2, owner(db));
    if (radius.step()) {
      e->radius_m = static_cast<double>(radius.column_integer(0));
      break;
    }
  }
  const auto metadata = q.column_text(7);
  read_ecology_metadata(*e, metadata);
  if (cells) {
    auto b = db.prepare(
        "SELECT raw_bytes,data FROM ecology_blobs WHERE id=? AND project_id=?");
    b.bind(1, blob_id);
    b.bind(2, owner(db));
    if (!b.step() || b.column_integer(0) <= 0 ||
        b.column_integer(0) > 1024 * 512 * 9)
      throw std::runtime_error("Bloco ecológico indisponível.");
    const auto compressed = b.column_blob(1);
    uLongf length = static_cast<uLongf>(b.column_integer(0));
    std::vector<std::uint8_t> raw(length);
    if (uncompress(raw.data(), &length, compressed.data(), compressed.size()) !=
            Z_OK ||
        length != raw.size())
      throw std::runtime_error("Bloco ecológico corrompido.");
    decode_ecology_cells(*e, raw);
    validate(*e);
    if (ecology_hash(*e) != blob_id)
      throw std::runtime_error("Hash ecológico divergente.");
  }
  return e;
}
std::string add_version(SqliteDatabase &db, const std::string &world,
                        const Ecology &e, const std::string &blob,
                        const std::string &parent, int expected) {
  auto count = db.prepare("SELECT count(*),COALESCE(max(ordinal),0) FROM "
                          "ecology_versions WHERE world_id=? AND project_id=?");
  count.bind(1, world);
  count.bind(2, owner(db));
  count.step();
  if (count.column_integer(0) >= 100)
    throw std::runtime_error("Limite de 100 versões ecológicas por mundo.");
  const auto ordinal = count.column_integer(1) + 1;
  const auto id = project::new_uuid();
  auto q = db.prepare(
      "INSERT INTO "
      "ecology_versions(id,project_id,world_id,planet_id,ordinal,terrain_"
      "revision,terrain_sha,width,height,recipe,regions,blob_id,parent_id,"
      "created_at,stale) VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)");
  q.bind(1, id);
  q.bind(2, owner(db));
  q.bind(3, world);
  q.bind(4, e.planet_id);
  q.bind(5, ordinal);
  q.bind(6, static_cast<std::int64_t>(e.terrain_revision));
  q.bind(7, e.terrain_sha);
  q.bind(8, static_cast<std::int64_t>(e.width));
  q.bind(9, static_cast<std::int64_t>(e.height));
  q.bind(10, ecology_options_json(e.options));
  q.bind(11, regions_json(e));
  q.bind(12, blob);
  if (parent.empty())
    q.bind_null(13);
  else
    q.bind(13, parent);
  q.bind(14, project::utc_now());
  q.bind(15, e.stale ? 1 : 0);
  q.run();
  for (const auto &r : e.regions)
    if (!r.entity_id.empty()) {
      if (r.uid.empty())
        throw std::runtime_error(
            "A ecorregião vinculada exige identidade persistente.");
      auto link = db.prepare("INSERT INTO "
                             "ecology_bindings(id,project_id,version_id,region_"
                             "uid,entity_id) VALUES(?,?,?,?,?)");
      link.bind(1, project::new_uuid());
      link.bind(2, owner(db));
      link.bind(3, id);
      link.bind(4, r.uid);
      link.bind(5, r.entity_id);
      link.run();
    }
  auto a = db.prepare(
      "INSERT INTO ecology_active(world_id,project_id,version_id,revision) "
      "VALUES(?,?,?,0) ON CONFLICT(world_id) DO UPDATE SET "
      "version_id=excluded.version_id,revision=ecology_active.revision+1 WHERE "
      "ecology_active.project_id=excluded.project_id");
  a.bind(1, world);
  a.bind(2, owner(db));
  a.bind(3, id);
  a.run();
  if (binding(db, world) != (expected < 0 ? 0 : expected + 1))
    throw std::runtime_error("Conflito na versão ecológica.");
  return id;
}
} // namespace
EcologyState EcologyRepository::active(const std::string &world,
                                       bool cells) const {
  SqliteDatabase db(database(path_));
  if (!installed(db))
    return {};
  auto q = db.prepare("SELECT version_id,revision FROM ecology_active WHERE "
                      "world_id=? AND project_id=?");
  q.bind(1, world);
  q.bind(2, owner(db));
  if (!q.step())
    return {};
  return {read(db, world, q.column_text(0), cells),
          static_cast<int>(q.column_integer(1))};
}
std::vector<EcologyVersion>
EcologyRepository::versions(const std::string &world) const {
  SqliteDatabase db(database(path_));
  std::vector<EcologyVersion> out;
  if (!installed(db))
    return out;
  auto q = db.prepare(
      "SELECT id,ordinal,terrain_revision,created_at FROM ecology_versions "
      "WHERE world_id=? AND project_id=? ORDER BY ordinal DESC LIMIT 100");
  q.bind(1, world);
  q.bind(2, owner(db));
  while (q.step())
    out.push_back({q.column_text(0), static_cast<int>(q.column_integer(1)),
                   static_cast<int>(q.column_integer(2)), q.column_text(3)});
  return out;
}
std::string EcologyRepository::accept(const std::string &world,
                                      const Ecology &e, std::int64_t epoch,
                                      int expected) const {
  validate(e);
  SqliteDatabase db(database(path_));
  SqliteTransaction tx(db);
  if (db.query_integer("SELECT epoch FROM unified_cartography_meta") != epoch ||
      binding(db, world) != expected)
    throw std::runtime_error(
        "O mundo ou a camada mudou; gere outra prévia ecológica.");
  auto w = db.prepare(
      "SELECT planet_id,earth FROM unified_worlds WHERE id=? AND project_id=?");
  w.bind(1, world);
  w.bind(2, owner(db));
  if (!w.step() || w.column_integer(1) || w.column_text(0) != e.planet_id)
    throw std::runtime_error("Ecologia não corresponde ao mundo fictício.");
  const auto terrain = load_terrain(path_, e.planet_id);
  if (terrain.planet.terrain_revision != e.terrain_revision ||
      terrain_hash(terrain) != e.terrain_sha)
    throw std::runtime_error("O relevo mudou; atualize a prévia ecológica.");
  if (!e.hydro_sha.empty()) {
    const auto water = HydroRepository(path_).active(world);
    if (!water.layer || water.layer->stale ||
        water.layer->terrain_revision != terrain.planet.terrain_revision ||
        hydrology_hash(*water.layer) != e.hydro_sha ||
        water.layer->options.climate != e.options)
      throw std::runtime_error(
          "A hidrografia mudou; atualize a prévia ecológica.");
  }
  install(db);
  const auto raw = encode_ecology_cells(e);
  const auto blob = ecology_hash(e);
  uLongf length = compressBound(static_cast<uLong>(raw.size()));
  std::vector<std::uint8_t> compressed(length);
  if (compress2(compressed.data(), &length, raw.data(),
                static_cast<uLong>(raw.size()), 6) != Z_OK)
    throw std::runtime_error("Compressão ecológica falhou.");
  compressed.resize(length);
  auto b = db.prepare("INSERT OR IGNORE INTO ecology_blobs VALUES(?,?,?,?)");
  b.bind(1, blob);
  b.bind(2, owner(db));
  b.bind(3, static_cast<std::int64_t>(raw.size()));
  b.bind_blob(4, compressed);
  b.run();
  auto prior = db.prepare("SELECT version_id FROM ecology_active WHERE "
                          "world_id=? AND project_id=?");
  prior.bind(1, world);
  prior.bind(2, owner(db));
  const auto parent = prior.step() ? prior.column_text(0) : std::string{};
  auto result = add_version(db, world, e, blob, parent, expected);
  touch(db, "accept_ecology_layer");
  tx.commit();
  return result;
}
void EcologyRepository::rename(const std::string &world, std::uint32_t region,
                               const std::string &name, const std::string &note,
                               int expected, int metadata) const {
  if (name.empty() || name.size() > 512 || note.size() > 8192)
    throw std::runtime_error("Nome ou nota de ecorregião inválidos.");
  SqliteDatabase db(database(path_));
  SqliteTransaction tx(db);
  if (binding(db, world) != expected)
    throw std::runtime_error("A versão ecológica mudou.");
  auto a = db.prepare("SELECT version_id FROM ecology_active WHERE world_id=? "
                      "AND project_id=?");
  a.bind(1, world);
  a.bind(2, owner(db));
  a.step();
  auto e = read(db, world, a.column_text(0), false);
  if (e->metadata_revision != metadata || !region || region > e->regions.size())
    throw std::runtime_error("A ecorregião mudou; recarregue.");
  e->regions[region - 1].name = name;
  e->regions[region - 1].note = note;
  auto q = db.prepare("UPDATE ecology_versions SET "
                      "regions=?,metadata_revision=metadata_revision+1 WHERE "
                      "id=? AND project_id=? AND metadata_revision=?");
  q.bind(1, regions_json(*e));
  q.bind(2, e->version_id);
  q.bind(3, owner(db));
  q.bind(4, static_cast<std::int64_t>(metadata));
  q.run();
  if (db.changes() != 1)
    throw std::runtime_error("A ecorregião mudou.");
  touch(db, "rename_ecoregion");
  tx.commit();
}
void EcologyRepository::restore(const std::string &world,
                                const std::string &version,
                                int expected) const {
  SqliteDatabase db(database(path_));
  SqliteTransaction tx(db);
  if (binding(db, world) != expected)
    throw std::runtime_error("A camada mudou; recarregue.");
  auto e = read(db, world, version, true);
  const auto terrain = load_terrain(path_, e->planet_id);
  e->stale = terrain_hash(terrain) != e->terrain_sha;
  e->terrain_revision = terrain.planet.terrain_revision;
  add_version(db, world, *e, ecology_hash(*e), version, expected);
  touch(db, "restore_ecology_layer");
  tx.commit();
}
void clone_ecology_binding(SqliteDatabase &db, const std::string &source,
                           const std::string &world, const std::string &planet,
                           int revision, bool exact) {
  if (!installed(db))
    return;
  install_bindings(db);
  auto q = db.prepare("SELECT version_id FROM ecology_active WHERE world_id=? "
                      "AND project_id=?");
  q.bind(1, source);
  q.bind(2, owner(db));
  if (!q.step())
    return;
  const auto id = q.column_text(0);
  auto e = read(db, source, id, true);
  if (!exact && e->definitions.empty() &&
      std::none_of(e->protected_cells.begin(), e->protected_cells.end(),
                   [](auto v) { return v != 0; }))
    return;
  e->planet_id = planet;
  e->stale = !exact || e->stale || e->terrain_revision != revision;
  e->terrain_revision = 0;
  add_version(db, world, *e, ecology_hash(*e), id, -1);
}
} // namespace inde::carto

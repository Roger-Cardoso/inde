#include "regional_model.hpp"
#include "inde/application/project_service.hpp"
#include "inde/persistence/json.hpp"
#include "inde/persistence/project_database_repository.hpp"
#include "inde/persistence/sqlite_database.hpp"
#include "inde/project/manifest.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <set>
#include <stdexcept>

namespace inde::regional {
namespace {
using persistence::SqliteDatabase;
using persistence::SqliteTransaction;
namespace json = persistence::json;
using V = json::Value;
using A = V::Array;
using O = V::Object;
std::filesystem::path database(const std::filesystem::path &p) {
  const auto file = persistence::ProjectDatabaseRepository::database_path(p);
  if (!std::filesystem::is_regular_file(file))
    throw std::runtime_error("Banco do Projeto indisponível.");
  return file;
}
std::string owner(SqliteDatabase &db) {
  if (db.query_integer("SELECT count(*) FROM projects") != 1)
    throw std::runtime_error("Identidade do Projeto inválida.");
  return db.query_text("SELECT id FROM projects");
}
bool installed(SqliteDatabase &db) {
  if (!db.query_integer("SELECT count(*) FROM sqlite_master WHERE type='table' "
                        "AND name='regional_cartography_meta'"))
    return false;
  if (db.query_integer("SELECT count(*) FROM regional_cartography_meta") != 1 ||
      db.query_integer("SELECT version FROM regional_cartography_meta") != 1)
    throw std::runtime_error("Extensão cartográfica de versão incompatível.");
  return true;
}
void install(SqliteDatabase &db) {
  if (installed(db))
    return;
  db.execute(R"SQL(
    CREATE TABLE regional_cartography_meta(version INTEGER NOT NULL CHECK(version=1));
    INSERT INTO regional_cartography_meta VALUES(1);
    CREATE TABLE regional_cartography_maps(
      id TEXT PRIMARY KEY,project_id TEXT NOT NULL REFERENCES projects(id),name TEXT NOT NULL,
      width_m INTEGER NOT NULL,height_m INTEGER NOT NULL,revision INTEGER NOT NULL DEFAULT 0,
      UNIQUE(id,project_id));
    CREATE TABLE regional_cartography_features(
      id TEXT PRIMARY KEY,map_id TEXT NOT NULL,project_id TEXT NOT NULL,
      entity_id TEXT NOT NULL,
      payload TEXT NOT NULL,revision INTEGER NOT NULL DEFAULT 0,
      FOREIGN KEY(entity_id,project_id) REFERENCES entities(id,project_id)
        ON DELETE RESTRICT ON UPDATE CASCADE DEFERRABLE INITIALLY DEFERRED,
      FOREIGN KEY(map_id,project_id) REFERENCES regional_cartography_maps(id,project_id)
        ON DELETE CASCADE DEFERRABLE INITIALLY DEFERRED);
    CREATE INDEX regional_cartography_feature_map ON regional_cartography_features(map_id);
    CREATE TRIGGER regional_cartography_scope AFTER UPDATE OF project_id ON regional_cartography_features
      WHEN NEW.project_id != OLD.project_id BEGIN
        UPDATE regional_cartography_maps SET project_id=NEW.project_id
          WHERE id=NEW.map_id AND project_id=OLD.project_id;
      END;
  )SQL");
}
void log(SqliteDatabase &db, const std::string &label) {
  auto q = db.prepare(
      "INSERT INTO change_log(id,project_id,command_name,system_created_at) "
      "VALUES(?,?,?,?)");
  q.bind(1, project::new_uuid());
  q.bind(2, owner(db));
  q.bind(3, label);
  q.bind(4, project::utc_now());
  q.run();
}
Feature decode(const std::string &text) {
  if (text.size() > 1024 * 1024)
    throw std::runtime_error("Geometria excede o limite de leitura.");
  const auto v = json::parse(text);
  Feature f;
  f.id = v.at("id").as_string();
  f.map_id = v.at("map").as_string();
  f.entity_id = v.at("entity").as_string();
  const auto kind = v.at("kind").as_integer();
  if (kind < 0 || kind > 5)
    throw std::runtime_error("Tipo cartográfico inválido.");
  f.kind = static_cast<Kind>(kind);
  f.note = v.at("note").as_string();
  for (const auto &part : v.at("paths").as_array()) {
    std::vector<Point> path;
    for (const auto &p : part.as_array()) {
      const auto &xy = p.as_array();
      if (xy.size() != 2)
        throw std::runtime_error("Coordenada inválida.");
      path.push_back({xy[0].as_integer(), xy[1].as_integer()});
      if (path.size() > 2000)
        throw std::runtime_error("Traçado excede o limite.");
    }
    f.paths.push_back(std::move(path));
    if (f.paths.size() > 32)
      throw std::runtime_error("Geometria tem partes demais.");
  }
  return f;
}
long double cross(Point a, Point b, Point c) {
  return static_cast<long double>(b.x - a.x) * (c.y - a.y) -
         static_cast<long double>(b.y - a.y) * (c.x - a.x);
}
bool between(std::int64_t x, std::int64_t a, std::int64_t b) {
  return x >= std::min(a, b) && x <= std::max(a, b);
}
bool on(Point p, Point a, Point b) {
  return cross(a, b, p) == 0 && between(p.x, a.x, b.x) &&
         between(p.y, a.y, b.y);
}
bool intersects(Point a, Point b, Point c, Point d) {
  const auto ab1 = cross(a, b, c), ab2 = cross(a, b, d), cd1 = cross(c, d, a),
             cd2 = cross(c, d, b);
  return (((ab1 > 0 && ab2 < 0) || (ab1 < 0 && ab2 > 0)) &&
          ((cd1 > 0 && cd2 < 0) || (cd1 < 0 && cd2 > 0))) ||
         on(c, a, b) || on(d, a, b) || on(a, c, d) || on(b, c, d);
}
bool area(Kind k) { return k == Kind::Ridge || k == Kind::Territory; }
bool point(Kind k) { return k == Kind::City || k == Kind::Bridge; }
void map_valid(const Map &m) {
  if (m.id.empty() || m.name.empty() || m.name.size() > 512 ||
      m.width_m < 1000 || m.height_m < 1000 || m.width_m > 2000000 ||
      m.height_m > 2000000 || m.revision < 0)
    throw std::runtime_error("Referencial regional inválido.");
}
void entity_valid(SqliteDatabase &db, const Feature &f) {
  auto q =
      db.prepare("SELECT count(*) FROM entities WHERE id=? AND project_id=?");
  q.bind(1, f.entity_id);
  q.bind(2, owner(db));
  q.step();
  if (q.column_integer(0) != 1)
    throw std::runtime_error(
        "Elemento pertence a outro Projeto ou não existe.");
}
} // namespace
std::string kind_name(Kind k) {
  switch (k) {
  case Kind::City:
    return "Cidade";
  case Kind::River:
    return "Rio";
  case Kind::Bridge:
    return "Ponte";
  case Kind::Ridge:
    return "Serra";
  case Kind::Road:
    return "Estrada";
  case Kind::Territory:
    return "Território contestado";
  }
  throw std::runtime_error("Tipo cartográfico inválido.");
}
std::string theme_name(Theme t) {
  switch (t) {
  case Theme::Physical:
    return "Físico";
  case Theme::Political:
    return "Político";
  case Theme::Hydrography:
    return "Hidrografia";
  }
  throw std::runtime_error("Leitura cartográfica inválida.");
}
std::string encode(const Feature &f) {
  A paths;
  for (const auto &part : f.paths) {
    A p;
    for (auto xy : part)
      p.emplace_back(A{xy.x, xy.y});
    paths.emplace_back(std::move(p));
  }
  return json::serialize(O{{"id", f.id},
                           {"map", f.map_id},
                           {"entity", f.entity_id},
                           {"kind", static_cast<int>(f.kind)},
                           {"note", f.note},
                           {"paths", std::move(paths)}},
                         false);
}
bool same_content(const Feature &a, const Feature &b) {
  return encode(a) == encode(b);
}
void validate(const Map &m, const Feature &f) {
  map_valid(m);
  if (f.id.empty() || f.entity_id.empty() || f.map_id != m.id ||
      f.note.size() > 4096 || f.revision < 0 || f.paths.empty() ||
      f.paths.size() > 32)
    throw std::runtime_error(
        "Identidade ou propriedades da geometria inválidas.");
  (void)kind_name(f.kind);
  if ((area(f.kind) || point(f.kind)) && f.paths.size() != 1)
    throw std::runtime_error("Este tipo aceita uma única parte neste corte.");
  std::size_t total{};
  for (const auto &p : f.paths) {
    const std::size_t minimum = point(f.kind) ? 1 : area(f.kind) ? 3 : 2;
    if (p.size() < minimum || (point(f.kind) && p.size() != 1) ||
        p.size() > 2000)
      throw std::runtime_error("Quantidade de vértices inválida.");
    total += p.size();
    if (total > 2000)
      throw std::runtime_error("Máximo de 2.000 vértices por elemento.");
    for (std::size_t i = 0; i < p.size(); ++i) {
      if (p[i].x < 0 || p[i].y < 0 || p[i].x > m.width_m || p[i].y > m.height_m)
        throw std::runtime_error("Vértice fora da região.");
      if (i && p[i] == p[i - 1])
        throw std::runtime_error("Vértices consecutivos coincidentes.");
    }
    if (area(f.kind)) {
      long double sum{};
      for (std::size_t i = 0; i < p.size(); ++i) {
        const auto j = (i + 1) % p.size();
        sum += static_cast<long double>(p[i].x) * p[j].y -
               static_cast<long double>(p[j].x) * p[i].y;
      }
      if (sum == 0 || p.front() == p.back())
        throw std::runtime_error(
            "Área degenerada; não repita o primeiro vértice.");
      for (std::size_t i = 0; i < p.size(); ++i)
        for (std::size_t j = i + 1; j < p.size(); ++j) {
          const auto next = (i + 1) % p.size(), other = (j + 1) % p.size();
          if (next == j || other == i)
            continue;
          if (intersects(p[i], p[next], p[j], p[other]))
            throw std::runtime_error("A borda da área cruza a si mesma.");
        }
    }
  }
}
std::vector<Map> Repository::maps() const {
  SqliteDatabase db(database(project_));
  if (!installed(db))
    return {};
  auto q = db.prepare(
      "SELECT id,name,width_m,height_m,revision FROM regional_cartography_maps "
      "WHERE project_id=? ORDER BY name,id LIMIT 101");
  q.bind(1, owner(db));
  std::vector<Map> out;
  while (q.step()) {
    Map m{q.column_text(0),    q.column_text(1),    q.column_integer(2),
          q.column_integer(3), q.column_integer(4), {}};
    map_valid(m);
    out.push_back(std::move(m));
  }
  if (out.size() > 100)
    throw std::runtime_error("Limite de 100 regiões excedido.");
  return out;
}
Map Repository::load(const std::string &id) const {
  SqliteDatabase db(database(project_));
  if (!installed(db))
    throw std::runtime_error("Projeto sem mapas regionais.");
  SqliteTransaction tx(db, SqliteTransaction::Mode::Deferred);
  auto q = db.prepare("SELECT id,name,width_m,height_m,revision FROM "
                      "regional_cartography_maps WHERE id=? AND project_id=?");
  q.bind(1, id);
  q.bind(2, owner(db));
  if (!q.step())
    throw std::runtime_error("Região indisponível neste Projeto.");
  Map m{q.column_text(0),    q.column_text(1),    q.column_integer(2),
        q.column_integer(3), q.column_integer(4), {}};
  map_valid(m);
  auto f = db.prepare("SELECT f.id,f.entity_id,f.payload,f.revision,e.name "
                      "FROM regional_cartography_features f JOIN entities e ON "
                      "e.id=f.entity_id AND e.project_id=f.project_id WHERE "
                      "f.map_id=? AND f.project_id=? ORDER BY f.id LIMIT 1001");
  f.bind(1, id);
  f.bind(2, owner(db));
  while (f.step()) {
    auto feature = decode(f.column_text(2));
    feature.revision = f.column_integer(3);
    feature.name = f.column_text(4);
    if (feature.id != f.column_text(0) || feature.entity_id != f.column_text(1))
      throw std::runtime_error("Identidade da geometria divergente.");
    validate(m, feature);
    m.features.push_back(std::move(feature));
  }
  if (m.features.size() > 1000)
    throw std::runtime_error("Limite de 1.000 elementos por região excedido.");
  tx.commit();
  return m;
}
void Repository::create(const Map &m) const {
  map_valid(m);
  if (m.features.empty() || m.features.size() > 1000)
    throw std::runtime_error("Conjunto regional inválido.");
  std::set<std::string> ids;
  for (const auto &f : m.features) {
    validate(m, f);
    if (!ids.insert(f.id).second)
      throw std::runtime_error("Elemento duplicado.");
  }
  SqliteDatabase db(database(project_));
  SqliteTransaction tx(db);
  install(db);
  if (db.query_integer("SELECT count(*) FROM regional_cartography_maps") >= 100)
    throw std::runtime_error("Limite de regiões atingido.");
  auto q = db.prepare("INSERT INTO "
                      "regional_cartography_maps(id,project_id,name,width_m,"
                      "height_m) VALUES(?,?,?,?,?)");
  const auto project_id = owner(db);
  q.bind(1, m.id);
  q.bind(2, project_id);
  q.bind(3, m.name);
  q.bind(4, m.width_m);
  q.bind(5, m.height_m);
  q.run();
  auto f = db.prepare("INSERT INTO "
                      "regional_cartography_features(id,map_id,project_id,"
                      "entity_id,payload) VALUES(?,?,?,?,?)");
  for (const auto &item : m.features) {
    entity_valid(db, item);
    f.bind(1, item.id);
    f.bind(2, m.id);
    f.bind(3, project_id);
    f.bind(4, item.entity_id);
    f.bind(5, encode(item));
    f.run();
    f.reset();
  }
  log(db, "create_regional_map");
  tx.commit();
}
Feature Repository::replace(const Map &m, const Feature &expected,
                            const Feature &desired) const {
  validate(m, expected);
  validate(m, desired);
  if (expected.id != desired.id || expected.entity_id != desired.entity_id ||
      expected.kind != desired.kind || same_content(expected, desired))
    throw std::runtime_error(
        "Edição vazia ou mudança de identidade/tipo não permitida.");
  SqliteDatabase db(database(project_));
  SqliteTransaction tx(db);
  if (!installed(db))
    throw std::runtime_error("Extensão regional ausente.");
  const auto project_id = owner(db);
  entity_valid(db, desired);
  auto frame =
      db.prepare("SELECT width_m,height_m FROM regional_cartography_maps WHERE "
                 "id=? AND project_id=?");
  frame.bind(1, m.id);
  frame.bind(2, project_id);
  if (!frame.step() || frame.column_integer(0) != m.width_m ||
      frame.column_integer(1) != m.height_m)
    throw std::runtime_error(
        "O referencial mudou; recarregue a região antes de editar.");
  auto q =
      db.prepare("UPDATE regional_cartography_features SET "
                 "payload=?,revision=revision+1 WHERE id=? AND map_id=? AND "
                 "project_id=? AND entity_id=? AND revision=? AND payload=?");
  q.bind(1, encode(desired));
  q.bind(2, expected.id);
  q.bind(3, m.id);
  q.bind(4, project_id);
  q.bind(5, expected.entity_id);
  q.bind(6, expected.revision);
  q.bind(7, encode(expected));
  q.run();
  if (db.changes() != 1)
    throw std::runtime_error("O traçado mudou em outra operação. Recarregue "
                             "antes de editar; nada foi sobrescrito.");
  auto r = db.prepare("UPDATE regional_cartography_maps SET "
                      "revision=revision+1 WHERE id=? AND project_id=?");
  r.bind(1, m.id);
  r.bind(2, project_id);
  r.run();
  if (db.changes() != 1)
    throw std::runtime_error("Região desapareceu durante a edição.");
  log(db, "edit_regional_feature");
  tx.commit();
  auto result = desired;
  result.revision = expected.revision + 1;
  return result;
}
std::filesystem::path prepare_demo(const std::filesystem::path &root) {
  if (std::filesystem::exists(root))
    throw std::runtime_error("A demonstração exige uma pasta nova; nenhuma "
                             "amostra anterior foi substituída.");
  std::filesystem::create_directories(root);
  application::ProjectService s;
  const auto path = s.create(root / "Vale-da-Confluencia.inde",
                             "Cartografia — Vale da Confluência")
                        .path();
  Map m;
  m.id = project::new_uuid();
  m.name = "Vale da Confluência";
  const auto add = [&](Kind kind, const std::string &name,
                       std::vector<std::vector<Point>> paths,
                       const std::string &note) {
    const auto entity = s.narrative().create_entity(
        "00000000-0000-4000-9000-000000000002", name);
    m.features.push_back({project::new_uuid(), m.id, entity.id, name, kind,
                          std::move(paths), note, 0});
  };
  add(Kind::City, "Cidade de Alva", {{{45000, 35000}}},
      "Cidade fictícia junto à confluência; esta posição é uma declaração "
      "autoral.");
  add(Kind::River, "Rio das Duas Águas",
      {{{35000, 78000},
        {39000, 65000},
        {49000, 53000},
        {51000, 41000},
        {59000, 29000},
        {61000, 15000},
        {73000, 4000}},
       {{102000, 72000}, {83000, 65000}, {65000, 58000}, {49000, 53000}}},
      "Sentido declarado: das cabeceiras à saída sul. Sem simulação de "
      "drenagem.");
  add(Kind::Bridge, "Ponte de Alva", {{{55000, 35000}}},
      "Travessia declarada sobre o rio; o símbolo não valida automaticamente a "
      "estrada.");
  add(Kind::Ridge, "Serra do Leste",
      {{{77000, 19000},
        {95000, 25000},
        {108000, 49000},
        {103000, 76000},
        {87000, 73000},
        {78000, 50000}}},
      "Área de serra declarada. Hachuras ilustrativas; sem altitudes ou curvas "
      "de nível calculadas.");
  add(Kind::Road, "Estrada da Confluência",
      {{{8000, 18000},
        {28000, 26000},
        {45000, 35000},
        {55000, 35000},
        {69000, 37000},
        {82000, 46000},
        {107000, 53000}}},
      "Traçado autoral; distância geométrica não é tempo de viagem nem prova "
      "de acesso.");
  add(Kind::Territory, "Várzea em disputa",
      {{{26000, 45000},
        {46000, 64000},
        {75000, 61000},
        {76000, 33000},
        {58000, 19000},
        {31000, 24000}}},
      "Reivindicada pelo Reino de Alva e pela Liga da Várzea. Controle e "
      "administração não declarados.");
  Repository(path).create(m);
  auto d = s.writing().create_document("A travessia — roteiro da demonstração");
  d.content =
      "A comitiva deixa Alva, cruza a ponte e segue a estrada junto à serra. A "
      "várzea é reivindicada por duas facções. O mapa registra esses dados; "
      "não deduz tempo de viagem, soberania ou acontecimentos.\n\nAbra Mapas → "
      "Região vetorial. Compare as leituras, selecione um elemento, edite um "
      "vértice e use Desfazer. O Planejamento consulta a mesma entidade. A "
      "exportação gera o mapa inteiro com legenda e escala local.";
  (void)s.writing().update_document(d);
  s.close();
  std::ofstream(root / "PRONTA") << "CART-REG-01\n";
  return path;
}
} // namespace inde::regional

#include "attribute_growth_store.hpp"

#include "inde/persistence/json.hpp"
#include "inde/persistence/project_database_repository.hpp"
#include "inde/persistence/sqlite_database.hpp"
#include "inde/project/manifest.hpp"
#include <cmath>
#include <glib.h>

namespace inde::attribute_growth {
namespace {
namespace fs = std::filesystem;
namespace json = persistence::json;
using persistence::SqliteDatabase;
using persistence::SqliteTransaction;
using Value = json::Value;
using Object = Value::Object;
using Array = Value::Array;

fs::path database(const fs::path &root) {
  const auto path = persistence::ProjectDatabaseRepository::database_path(root);
  if (!fs::is_regular_file(path) || fs::is_symlink(path))
    throw std::runtime_error("Banco do Projeto indisponível.");
  return path;
}
bool installed(SqliteDatabase &db) {
  return db.query_integer("SELECT count(*) FROM sqlite_master WHERE type='table' AND name='attribute_growth_scenarios'") == 1;
}
void require(bool ok, const char *message) {
  if (!ok) throw std::runtime_error(message);
}
double number(const Value &value) {
  if (const auto *integer = std::get_if<std::int64_t>(&value.storage()))
    return static_cast<double>(*integer);
  return std::get<double>(value.storage());
}
int hour(const Value &value) {
  const auto h = value.as_integer();
  require(h >= 0 && h <= 200000, "Hora do cenário fora dos limites.");
  return static_cast<int>(h);
}
void check_text(const std::string &value, bool required) {
  require(value.size() <= 1024 && g_utf8_validate(value.data(), static_cast<gssize>(value.size()), nullptr),
          "Use texto UTF-8 com até 1024 bytes no cenário.");
  if (!required) return;
  const char *at = value.data();
  const auto *end = at + value.size();
  while (at < end && g_unichar_isspace(g_utf8_get_char(at))) at = g_utf8_next_char(at);
  require(at != end, "Preencha o nome do cenário e o atributo.");
}
void validate(const Scenario &scenario) {
  check_text(scenario.title, true);
  check_text(scenario.attribute, true);
  check_text(scenario.activity, false);
  for (const auto *ref:{&scenario.external_character,&scenario.external_activity}) {
    check_text(ref->name,!ref->name.empty() || !ref->source.empty());check_text(ref->source,false);
  }
  require((scenario.character.empty() || scenario.external_character.name.empty()) &&
          (scenario.activity_entity.empty() || scenario.external_activity.name.empty()),
          "Escolha vínculo do Projeto ou referência externa para cada papel.");
  require((scenario.character.empty() || g_uuid_string_is_valid(scenario.character.c_str())) &&
          (scenario.activity_entity.empty() || g_uuid_string_is_valid(scenario.activity_entity.c_str())),
          "Identidade de entidade inválida no cenário.");
  require(scenario.regimes.size() <= 128 && scenario.query_hour >= 0 && scenario.query_hour <= 200000 &&
          std::isfinite(scenario.target) && scenario.target >= 0 && scenario.target <= 1e9,
          "Meta, hora consultada ou número de regimes fora dos limites.");
  const auto &p = scenario.parameters;
  require(p.initial <= 1e9 && p.maximum <= 1e9 && p.inclination <= 100 && p.intensity <= 100 &&
          p.talent <= 100 && p.proficiency <= 100,
          "Parâmetros do cenário fora da faixa de edição.");
  for (const auto &r : scenario.regimes) require(r.disuse <= 1e9, "Perda por desuso fora da faixa de edição.");
  static_cast<void>(simulate(p, scenario.regimes));
}
Value encode(const Scenario &scenario) {
  const auto &p = scenario.parameters;
  Array regimes;
  for (const auto &r : scenario.regimes)
    regimes.emplace_back(Object{{"hour", r.hour}, {"weekly_hours", r.weekly_hours}, {"disuse", r.disuse}});
  return Object{{"version", 2}, {"title", scenario.title}, {"attribute", scenario.attribute},
    {"character", scenario.character}, {"activity", scenario.activity}, {"activity_entity", scenario.activity_entity},
    {"character_name",scenario.character_name},{"activity_entity_name",scenario.activity_entity_name},
    {"external_character",Object{{"name",scenario.external_character.name},{"source",scenario.external_character.source}}},
    {"external_activity",Object{{"name",scenario.external_activity.name},{"source",scenario.external_activity.source}}},
    {"parameters", Object{{"hours", p.hours}, {"weekly_hours", p.weekly_hours}, {"initial", p.initial},
      {"maximum", p.maximum}, {"inclination", p.inclination}, {"intensity", p.intensity},
      {"talent", p.talent}, {"proficiency", p.proficiency}}},
    {"regimes", std::move(regimes)}, {"target", scenario.target}, {"query_hour", scenario.query_hour}};
}
Scenario decode(const std::string &id, std::int64_t revision, const std::string &raw) {
  require(g_uuid_string_is_valid(id.c_str()) && revision > 0 && raw.size() <= 65536, "Registro de cenário inválido.");
  const auto record = json::parse(raw);
  const auto version=record.at("version").as_integer();
  require(version == 1 || version == 2, "Versão do cenário de atributo incompatível.");
  Scenario scenario;
  scenario.id = id;
  scenario.revision = revision;
  scenario.title = record.at("title").as_string();
  scenario.attribute = record.at("attribute").as_string();
  scenario.character = record.at("character").as_string();
  scenario.activity = record.at("activity").as_string();
  scenario.activity_entity = record.at("activity_entity").as_string();
  if (version==2) {
    scenario.character_name=record.at("character_name").as_string();
    scenario.activity_entity_name=record.at("activity_entity_name").as_string();
    const auto ref=[](const Value &v){return ExternalReference{v.at("name").as_string(),v.at("source").as_string()};};
    scenario.external_character=ref(record.at("external_character"));
    scenario.external_activity=ref(record.at("external_activity"));
    for (const auto *text:{&scenario.character_name,&scenario.activity_entity_name,
        &scenario.external_character.name,&scenario.external_character.source,
        &scenario.external_activity.name,&scenario.external_activity.source}) check_text(*text,false);
  }
  const auto &p = record.at("parameters");
  scenario.parameters = {hour(p.at("hours")), number(p.at("weekly_hours")), number(p.at("initial")),
    number(p.at("maximum")), number(p.at("inclination")), number(p.at("intensity")),
    number(p.at("talent")), number(p.at("proficiency"))};
  const auto &regimes = record.at("regimes").as_array();
  require(regimes.size() <= 128, "Número de regimes fora dos limites.");
  for (const auto &r : regimes)
    scenario.regimes.push_back({hour(r.at("hour")), number(r.at("weekly_hours")), number(r.at("disuse"))});
  scenario.target = number(record.at("target"));
  scenario.query_hour = hour(record.at("query_hour"));
  return scenario;
}
}

std::vector<Scenario> list(const fs::path &root) {
  SqliteDatabase db(database(root));
  std::vector<Scenario> scenarios;
  if (!installed(db)) return scenarios;
  auto query = db.prepare("SELECT id, revision, payload FROM attribute_growth_scenarios ORDER BY revised_at DESC, id");
  while (query.step())
    scenarios.push_back(decode(query.column_text(0), query.column_integer(1), query.column_text(2)));
  return scenarios;
}

Scenario save(const fs::path &root, Scenario scenario) {
  validate(scenario);
  SqliteDatabase db(database(root));
  SqliteTransaction transaction(db);
  db.execute(R"SQL(CREATE TABLE IF NOT EXISTS attribute_growth_scenarios(
    id TEXT PRIMARY KEY, revision INTEGER NOT NULL CHECK(revision>0),
    payload TEXT NOT NULL, revised_at TEXT NOT NULL
  ))SQL");
  const auto verify_entity = [&](const std::string &id, bool character) -> std::string {
    if (id.empty()) return {};
    auto exists = db.prepare(
        "SELECT t.key,e.name FROM entities e JOIN entity_types t ON t.id=e.entity_type_id AND t.project_id=e.project_id "
        "WHERE e.id=? AND e.project_id=(SELECT id FROM projects)");
    exists.bind(1, id);
    require(exists.step(), "O vínculo escolhido já não está no Projeto.");
    if (character)
      require(exists.column_text(0) == "character", "O vínculo de personagem tem outro tipo de entidade.");
    return exists.column_text(1);
  };
  scenario.character_name=verify_entity(scenario.character, true);
  scenario.activity_entity_name=verify_entity(scenario.activity_entity, false);
  const auto payload = json::serialize(encode(scenario), false);
  const auto now = project::utc_now();
  if (scenario.id.empty()) {
    require(db.query_integer("SELECT count(*) FROM attribute_growth_scenarios") < 500,
            "O Projeto atingiu o limite de 500 cenários.");
    scenario.id = project::new_uuid();
    auto insert = db.prepare("INSERT INTO attribute_growth_scenarios(id,revision,payload,revised_at) VALUES(?,1,?,?)");
    insert.bind(1, scenario.id);
    insert.bind(2, payload);
    insert.bind(3, now);
    insert.run();
    scenario.revision = 1;
  } else {
    auto update = db.prepare("UPDATE attribute_growth_scenarios SET revision=revision+1,payload=?,revised_at=? WHERE id=? AND revision=?");
    update.bind(1, payload);
    update.bind(2, now);
    update.bind(3, scenario.id);
    update.bind(4, scenario.revision);
    update.run();
    require(db.changes() == 1, "O cenário mudou em outra sessão. Reabra antes de salvar.");
    ++scenario.revision;
  }
  auto log = db.prepare("INSERT INTO change_log(id,project_id,command_name,system_created_at) VALUES(?,(SELECT id FROM projects),?,?)");
  log.bind(1, project::new_uuid());
  log.bind(2, "attribute_growth.save_scenario");
  log.bind(3, now);
  log.run();
  transaction.commit();
  return scenario;
}

Scenario for_entity(const fs::path &root,const std::string &id) {
  SqliteDatabase db(database(root));
  auto entity=db.prepare("SELECT e.name,t.key FROM entities e JOIN entity_types t "
    "ON t.id=e.entity_type_id AND t.project_id=e.project_id WHERE e.id=? AND e.project_id=(SELECT id FROM projects)");
  entity.bind(1,id);require(entity.step(),"A entidade selecionada já não está no Projeto.");
  Scenario scenario;
  if (entity.column_text(1)=="character") {scenario.character=id;scenario.character_name=entity.column_text(0);}
  else {scenario.activity_entity=id;scenario.activity_entity_name=entity.column_text(0);}
  return scenario;
}
bool related_to(const Scenario &s,const std::string &entity) {
  return !entity.empty() && (s.character==entity || s.activity_entity==entity);
}
}

#include "text_prediction_vocabulary.hpp"
#include "inde/application/proofreading_service.hpp"
#include "inde/persistence/json.hpp"
#include "persistence/calendar_codec.hpp"
#include <algorithm>
#include <glibmm/ustring.h>
#include <sqlite3.h>
#include <stdexcept>
#include <sys/stat.h>
namespace inde::prediction {
namespace {
std::string normalized(const std::string &s) {
  return Glib::ustring(s).normalize().casefold();
}
struct Database {
  sqlite3 *db{};
  explicit Database(const std::filesystem::path &path) {
    if (sqlite3_open_v2(path.c_str(), &db,
                        SQLITE_OPEN_READONLY | SQLITE_OPEN_NOMUTEX,
                        nullptr) != SQLITE_OK) {
      if (db)
        sqlite3_close(db);
      db = nullptr;
      throw std::runtime_error("Banco de vocabulário indisponível");
    }
    sqlite3_busy_timeout(db, 150);
    if (sqlite3_exec(db, "BEGIN", nullptr, nullptr, nullptr) != SQLITE_OK) {
      sqlite3_close(db);
      db = nullptr;
      throw std::runtime_error("Snapshot do vocabulário indisponível");
    }
  }
  ~Database() {
    if (db) {
      sqlite3_exec(db, "ROLLBACK", nullptr, nullptr, nullptr);
      sqlite3_close(db);
    }
  }
};
struct Statement {
  sqlite3_stmt *s{};
  Statement(sqlite3 *db, const char *sql, const std::string &owner) {
    if (sqlite3_prepare_v2(db, sql, -1, &s, nullptr) != SQLITE_OK)
      throw std::runtime_error("Consulta de vocabulário indisponível");
    if (sqlite3_bind_parameter_count(s))
      sqlite3_bind_text(s, 1, owner.c_str(), -1, SQLITE_TRANSIENT);
  }
  ~Statement() { sqlite3_finalize(s); }
  bool step() {
    const auto rc = sqlite3_step(s);
    if (rc == SQLITE_ROW)
      return true;
    if (rc == SQLITE_DONE)
      return false;
    throw std::runtime_error("Leitura de vocabulário interrompida");
  }
  std::string text(int i) {
    const auto *v = sqlite3_column_text(s, i);
    return v ? reinterpret_cast<const char *>(v) : "";
  }
};
} // namespace
const char *origin_label(Origin o) {
  switch (o) {
  case Origin::General:
    return "";
  case Origin::Personal:
    return "Dicionário pessoal";
  case Origin::Entity:
    return "Elemento do projeto";
  case Origin::Alias:
    return "Apelido do projeto";
  case Origin::Temporal:
    return "Tempo do projeto";
  }
  return "";
}
std::string vocabulary_stamp(const std::filesystem::path &database) {
  std::string stamp = database.string();
  for (const auto &p :
       {database, std::filesystem::path(database.string() + "-wal")}) {
    struct stat st {};
    if (::stat(p.c_str(), &st) == 0)
      stamp += std::string(":") + std::to_string(st.st_ino) + ":" +
               std::to_string(st.st_size) + ":" +
               std::to_string(st.st_mtim.tv_sec) + ":" +
               std::to_string(st.st_mtim.tv_nsec) + ":" +
               std::to_string(st.st_ctim.tv_nsec);
    else
      stamp += ":missing";
  }
  return stamp;
}
std::function<DictionarySnapshot()>
personal_dictionary_provider(application::ProofreadingService &service) {
  return [&service,
          last = std::shared_ptr<const std::unordered_set<std::string>>{},
          snapshot = DictionarySnapshot{},
          generation = std::uint64_t{}]() mutable {
    auto current = service.vocabulary_snapshot();
    if (last != current) {
      auto entries = std::make_shared<std::vector<VocabularyEntry>>();
      for (const auto &dictionary : service.dictionaries())
        if (dictionary.category == project::DictionaryCategory::User &&
            dictionary.enabled)
          for (const auto &word : dictionary.words)
            entries->push_back(
                {word, normalized(word), dictionary.id,
                 "Dicionário pessoal deste computador: " + dictionary.name,
                 Origin::Personal});
      snapshot = {std::to_string(++generation), entries};
      last = std::move(current);
    }
    return snapshot;
  };
}
std::shared_ptr<const VocabularySnapshot>
VocabularySource::snapshot(const VocabularyRequest &request) {
  std::lock_guard lock(mutex_);
  const auto cache_key =
      request.project_id + "|" + request.stamp + "|" +
      request.dictionary.revision + (request.personal ? "P" : "") +
      (request.entities ? "E" : "") + (request.temporal ? "T" : "");
  if (vocabulary_stamp(request.database) != request.stamp)
    throw std::runtime_error("Consulta de vocabulário desatualizada");
  if (cached_ && key_ == cache_key)
    return cached_;
  if (request.project_id.empty())
    throw std::runtime_error("Projeto do vocabulário ausente");
  auto out = std::make_shared<VocabularySnapshot>();
  out->project_id = request.project_id;
  out->revision = cache_key;
  const auto add = [&](std::string name, Origin origin, std::string id,
                       std::string detail) {
    if (name.empty() || name.size() > 1024 ||
        !g_utf8_validate(name.c_str(), -1, nullptr))
      return;
    if (out->entries.size() >= 100000) {
      out->notice = "Vocabulário parcial: limite de 100 mil entradas atingido.";
      return;
    }
    out->entries.push_back(
        {name, normalized(name), std::move(id), std::move(detail), origin});
  };
  // A read-only transaction and explicit project guard prevent path/owner
  // races.
  Database database(request.database);
  Statement owner(database.db, "SELECT id FROM projects", {});
  if (!owner.step() || owner.text(0) != request.project_id || owner.step())
    throw std::runtime_error("A identidade do projeto mudou");
  if (request.personal && request.dictionary.entries)
    for (const auto &e : *request.dictionary.entries)
      add(e.display, e.origin, e.id, e.detail);
  if (request.entities) {
    Statement entities(
        database.db,
        "SELECT e.id,e.name,t.name FROM entities e JOIN entity_types t ON "
        "t.id=e.entity_type_id AND t.project_id=e.project_id WHERE "
        "e.project_id=? ORDER BY e.id LIMIT 100001",
        request.project_id);
    while (entities.step())
      add(entities.text(1), Origin::Entity, entities.text(0),
          entities.text(2) + " · " + entities.text(1));
    Statement aliases(
        database.db,
        "SELECT a.id,a.name,e.name FROM entity_aliases a JOIN entities e ON "
        "e.id=a.entity_id AND e.project_id=a.project_id WHERE a.project_id=? "
        "ORDER BY a.id LIMIT 100001",
        request.project_id);
    while (aliases.step())
      add(aliases.text(1), Origin::Alias, aliases.text(0),
          "Apelido de " + aliases.text(2));
  }
  if (request.temporal) {
    Statement calendars(
        database.db,
        "SELECT id,name,payload,sha256 FROM fictional_calendars WHERE "
        "project_id=? ORDER BY id LIMIT 65",
        request.project_id);
    while (calendars.step()) {
      try {
        const auto calendar = persistence::calendar_codec::decode(
            calendars.text(2), calendars.text(3));
        if (calendar.id != calendars.text(0) ||
            calendar.name != calendars.text(1))
          throw std::runtime_error("Calendário divergente");
        const auto detail = "Calendário: " + calendar.name;
        add(calendar.name, Origin::Temporal, calendar.id, detail);
        for (const auto &month : calendar.months)
          add(month.name, Origin::Temporal, calendar.id, detail + " · mês");
        for (const auto &day : calendar.weekdays)
          add(day, Origin::Temporal, calendar.id, detail + " · dia da semana");
        for (const auto &unit : calendar.clock) {
          add(unit.singular, Origin::Temporal, calendar.id,
              detail + " · unidade");
          add(unit.plural, Origin::Temporal, calendar.id,
              detail + " · unidades");
          if (Glib::ustring(unit.symbol).size() >= 2)
            add(unit.symbol, Origin::Temporal, calendar.id,
                detail + " · símbolo");
        }
      } catch (const std::exception &) {
        out->notice = "Um calendário não pôde ser lido; confira o cadastro.";
      }
    }
    for (const auto *sql : {"SELECT id,name FROM fictional_time_axes WHERE "
                            "project_id=? ORDER BY id LIMIT 100001",
                            "SELECT id,label FROM fictional_time_points WHERE "
                            "project_id=? ORDER BY id LIMIT 100001",
                            "SELECT id,label FROM temporal_references WHERE "
                            "project_id=? ORDER BY id LIMIT 100001"}) {
      Statement rows(database.db, sql, request.project_id);
      while (rows.step())
        add(rows.text(1), Origin::Temporal, rows.text(0),
            "Nome temporal cadastrado neste projeto");
    }
  }
  if (vocabulary_stamp(request.database) != request.stamp)
    throw std::runtime_error("O vocabulário mudou durante a consulta");
  std::sort(out->entries.begin(), out->entries.end(),
            [](const auto &a, const auto &b) {
              return a.normalized == b.normalized ? a.id < b.id
                                                  : a.normalized < b.normalized;
            });
  key_ = cache_key;
  cached_ = out;
  return out;
}
} // namespace inde::prediction

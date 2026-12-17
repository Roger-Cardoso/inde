#include "editorial_organization.hpp"
#include "inde/persistence/json.hpp"
#include "inde/persistence/project_database_repository.hpp"
#include "inde/persistence/sqlite_database.hpp"
#include "inde/persistence/sqlite_structural_repository.hpp"
#include <algorithm>
#include <glib.h>
#include <map>
#include <set>
#include <stdexcept>
#include <tuple>

namespace inde::editorial {
namespace {
using persistence::SqliteDatabase;
using persistence::SqliteTransaction;
using V = persistence::json::Value;
using O = V::Object;
void need(bool v, const char *message) {
  if (!v)
    throw std::runtime_error(message);
}
std::filesystem::path path(application::ProjectService &s) {
  need(bool(s.current()), "Abra um projeto.");
  return persistence::ProjectDatabaseRepository::database_path(
      s.current()->path());
}
bool installed(SqliteDatabase &db) {
  return db.query_integer(
             "SELECT count(*) FROM sqlite_master WHERE type='table' AND "
             "name='editorial_document_placements'") == 1;
}
void ensure(SqliteDatabase &db) {
  if (installed(db))
    return;
  SqliteTransaction tx(db);
  db.execute(R"SQL(
 CREATE TABLE editorial_document_placements(
  structure_id TEXT NOT NULL REFERENCES editorial_structures(id) ON DELETE CASCADE,
  document_id TEXT NOT NULL REFERENCES documents(id) ON DELETE CASCADE,
  node_id TEXT REFERENCES editorial_nodes(id) ON DELETE SET NULL,
  position INTEGER NOT NULL CHECK(position>=0), PRIMARY KEY(structure_id,document_id));
 CREATE TABLE editorial_placement_cursor(id INTEGER PRIMARY KEY CHECK(id=1),revision INTEGER NOT NULL,head INTEGER NOT NULL);
 INSERT INTO editorial_placement_cursor VALUES(1,0,0);
 CREATE TABLE editorial_placement_history(seq INTEGER PRIMARY KEY,before_state TEXT NOT NULL,after_state TEXT NOT NULL);
 )SQL");
  tx.commit();
}
std::vector<Placement> rows(SqliteDatabase &db) {
  std::vector<Placement> out;
  if (!installed(db))
    return out;
  auto q = db.prepare(
      "SELECT structure_id,document_id,node_id,position FROM "
      "editorial_document_placements ORDER BY structure_id,document_id");
  while (q.step()) {
    need(out.size() < 100000, "Colocações editoriais em excesso.");
    out.push_back(
        {q.column_text(0), q.column_text(1),
         q.column_is_null(2) ? std::nullopt : std::optional{q.column_text(2)},
         q.column_integer(3)});
  }
  return out;
}
std::string encode(const std::vector<Placement> &input) {
  auto v = input;
  std::sort(v.begin(), v.end(), [](const auto &a, const auto &b) {
    return std::tie(a.structure, a.document) <
           std::tie(b.structure, b.document);
  });
  V::Array a;
  for (const auto &p : v)
    a.emplace_back(O{{"structure", p.structure},
                     {"document", p.document},
                     {"node", p.node ? V(*p.node) : V{}},
                     {"position", p.position}});
  return persistence::json::serialize(a);
}
std::vector<Placement> decode(const std::string &text) {
  need(text.size() <= 16 * 1024 * 1024, "Histórico editorial excede o limite.");
  const auto value = persistence::json::parse(text);
  std::vector<Placement> out;
  for (const auto &p : value.as_array()) {
    const auto &n = p.at("node");
    out.push_back({p.at("structure").as_string(), p.at("document").as_string(),
                   std::holds_alternative<std::nullptr_t>(n.storage())
                       ? std::nullopt
                       : std::optional{n.as_string()},
                   p.at("position").as_integer()});
  }
  return out;
}
std::int64_t revision(SqliteDatabase &db) {
  std::string state = encode(rows(db));
  const auto capture = [&](const char *sql, int columns) {
    auto q = db.prepare(sql);
    while (q.step())
      for (int i = 0; i < columns; ++i) {
        const auto value =
            q.column_is_null(i) ? std::string("<null>") : q.column_text(i);
        state += std::to_string(value.size()) + ":" + value;
      }
  };
  capture("SELECT id,work_id,CAST(is_active AS TEXT) FROM editorial_structures "
          "ORDER BY id",
          3);
  capture(
      "SELECT id,work_id,structure_id,parent_id,CAST(position AS TEXT) FROM "
      "editorial_nodes ORDER BY id",
      5);
  capture("SELECT id,editorial_node_id FROM documents ORDER BY id", 2);
  if (installed(db))
    capture("SELECT CAST(revision AS TEXT),CAST(head AS TEXT) FROM "
            "editorial_placement_cursor WHERE id=1",
            2);
  else
    state += "1:01:0";
  auto *hash = g_compute_checksum_for_string(G_CHECKSUM_SHA256, state.c_str(),
                                             static_cast<gssize>(state.size()));
  const auto token = static_cast<std::int64_t>(
      std::stoull(std::string(hash, 15), nullptr, 16));
  g_free(hash);
  return token;
}
void validate(SqliteDatabase &db, const Placement &p) {
  need(p.position >= 0 && !p.structure.empty() && !p.document.empty(),
       "Colocação inválida.");
  auto s = db.prepare("SELECT work_id FROM editorial_structures WHERE id=?");
  s.bind(1, p.structure);
  need(s.step(), "Estrutura não encontrada.");
  const auto work = s.column_text(0);
  auto d = db.prepare("SELECT 1 FROM documents WHERE id=?");
  d.bind(1, p.document);
  need(d.step(), "Documento não encontrado.");
  if (p.node) {
    auto n = db.prepare(
        "SELECT work_id,structure_id FROM editorial_nodes WHERE id=?");
    n.bind(1, *p.node);
    need(n.step() && n.column_text(0) == work &&
             n.column_text(1) == p.structure,
         "O destino não pertence à estrutura escolhida.");
  }
}
void write(SqliteDatabase &db, const std::vector<Placement> &values) {
  std::set<std::pair<std::string, std::string>> seen;
  for (const auto &p : values) {
    validate(db, p);
    need(seen.emplace(p.structure, p.document).second,
         "Documento repetido na mesma estrutura.");
  }
  db.execute("DELETE FROM editorial_document_placements");
  auto q =
      db.prepare("INSERT INTO editorial_document_placements VALUES(?,?,?,?)");
  for (const auto &p : values) {
    q.bind(1, p.structure);
    q.bind(2, p.document);
    if (p.node)
      q.bind(3, *p.node);
    else
      q.bind_null(3);
    q.bind(4, p.position);
    q.run();
    q.reset();
  }
}
void commit(application::ProjectService &s, const std::vector<Placement> &after,
            std::int64_t expected) {
  SqliteDatabase db(path(s));
  ensure(db);
  SqliteTransaction tx(db);
  auto cursor = db.prepare(
      "SELECT revision,head FROM editorial_placement_cursor WHERE id=1");
  need(cursor.step() && revision(db) == expected,
       "A organização mudou. Atualize antes de aplicar.");
  const auto head = cursor.column_integer(1);
  const auto before = encode(rows(db)), next = encode(after);
  if (before == next) {
    tx.rollback();
    return;
  }
  write(db, after);
  auto trim = db.prepare("DELETE FROM editorial_placement_history WHERE seq>?");
  trim.bind(1, head);
  trim.run();
  auto history =
      db.prepare("INSERT INTO editorial_placement_history VALUES(?,?,?)");
  history.bind(1, head + 1);
  history.bind(2, before);
  history.bind(3, next);
  history.run();
  auto advance = db.prepare("UPDATE editorial_placement_cursor SET "
                            "revision=revision+1,head=? WHERE id=1");
  advance.bind(1, head + 1);
  advance.run();
  auto limit =
      db.prepare("DELETE FROM editorial_placement_history WHERE seq<?");
  limit.bind(1, std::max<std::int64_t>(0, head - 48));
  limit.run();
  tx.commit();
}
} // namespace
Snapshot read(application::ProjectService &s) {
  Snapshot out;
  if (!s.current())
    return out;
  persistence::DocumentQuery query;
  query.limit = 500;
  for (;;) {
    const auto documents = s.writing().document_summaries(query);
    out.documents.insert(out.documents.end(), documents.begin(),
                         documents.end());
    if (documents.size() < query.limit)
      break;
    query.offset += documents.size();
    need(out.documents.size() < 100000, "Documentos em excesso.");
  }
  persistence::SqliteStructuralRepository repo;
  const auto nodes = repo.load(s.current()->path());
  SqliteDatabase db(path(s));
  const auto explicit_rows = rows(db);
  if (installed(db)) {
    auto cursor = db.prepare(
        "SELECT revision,head FROM editorial_placement_cursor WHERE id=1");
    need(cursor.step(), "Cursor editorial ausente.");
    const auto head = cursor.column_integer(1);
    auto q = db.prepare(
        "SELECT seq FROM editorial_placement_history WHERE seq=? OR seq=?");
    q.bind(1, head);
    q.bind(2, head + 1);
    while (q.step()) {
      if (q.column_integer(0) == head)
        out.can_undo = true;
      else
        out.can_redo = true;
    }
  }
  for (const auto &work : s.catalog().works)
    for (const auto &structure : s.structures().editorial_structures(work.id)) {
      Organization org{
          work.id, structure.id, structure.name, structure.is_active, {}, {}};
      for (const auto &n : nodes)
        if (n.structure_id == structure.id)
          org.nodes.push_back(n);
      for (const auto &d : out.documents) {
        const auto existing = std::find_if(
            explicit_rows.begin(), explicit_rows.end(), [&](const auto &p) {
              return p.structure == structure.id && p.document == d.id;
            });
        if (existing != explicit_rows.end()) {
          org.placements.push_back(*existing);
          continue;
        }
        if (d.editorial_node_id &&
            std::any_of(org.nodes.begin(), org.nodes.end(), [&](const auto &n) {
              return n.id == *d.editorial_node_id;
            }))
          org.placements.push_back(
              {structure.id, d.id, d.editorial_node_id, 0});
      }
      std::stable_sort(
          org.nodes.begin(), org.nodes.end(),
          [](const auto &a, const auto &b) { return a.position < b.position; });
      std::stable_sort(org.placements.begin(), org.placements.end(),
                       [](const auto &a, const auto &b) {
                         return a.position == b.position
                                    ? a.document < b.document
                                    : a.position < b.position;
                       });
      out.organizations.push_back(std::move(org));
    }
  out.revision = revision(db);
  return out;
}
void place(application::ProjectService &s, const Placement &p,
           std::int64_t expected) {
  SqliteDatabase db(path(s));
  auto all = rows(db);
  const auto at = std::find_if(all.begin(), all.end(), [&](const auto &v) {
    return v.structure == p.structure && v.document == p.document;
  });
  if (at == all.end())
    all.push_back(p);
  else
    *at = p;
  commit(s, all, expected);
}
void step_history(application::ProjectService &s, bool redo,
                  std::int64_t expected) {
  SqliteDatabase db(path(s));
  need(installed(db), "Não há histórico editorial.");
  SqliteTransaction tx(db);
  auto cursor = db.prepare(
      "SELECT revision,head FROM editorial_placement_cursor WHERE id=1");
  need(cursor.step() && revision(db) == expected,
       "A organização mudou. Atualize antes de desfazer.");
  const auto head = cursor.column_integer(1);
  auto q = db.prepare("SELECT before_state,after_state FROM "
                      "editorial_placement_history WHERE seq=?");
  q.bind(1, redo ? head + 1 : head);
  need(q.step(), "Não há operação para desfazer/refazer.");
  const auto before = q.column_text(0), after = q.column_text(1);
  need(encode(rows(db)) == (redo ? before : after),
       "A organização mudou externamente. O histórico foi preservado.");
  write(db, decode(redo ? after : before));
  auto update = db.prepare("UPDATE editorial_placement_cursor SET "
                           "revision=revision+1,head=? WHERE id=1");
  update.bind(1, redo ? head + 1 : head - 1);
  update.run();
  tx.commit();
}
void copy_placements(application::ProjectService &s, const std::string &source,
                     const std::string &target, std::int64_t expected) {
  need(source != target, "Escolha outra estrutura para copiar.");
  auto snap = read(s);
  auto find = [&](const std::string &id) -> const Organization & {
    const auto at =
        std::find_if(snap.organizations.begin(), snap.organizations.end(),
                     [&](const auto &v) { return v.structure == id; });
    need(at != snap.organizations.end(), "Estrutura não encontrada.");
    return *at;
  };
  const auto &a = find(source), &b = find(target);
  need(a.work == b.work, "As estruturas devem pertencer à mesma obra.");
  SqliteDatabase db(path(s));
  auto values = rows(db);
  std::erase_if(values, [&](const auto &p) { return p.structure == target; });
  const auto key = [](const Organization &org,
                      const project::StructuralNode &node) {
    V::Array chain;
    const auto *current = &node;
    std::set<std::string> seen;
    while (current) {
      need(seen.insert(current->id).second, "Ciclo na organização editorial.");
      chain.emplace_back(V::Array{current->title, current->designator,
                                  project::to_string(current->type),
                                  current->position});
      if (!current->parent_id)
        break;
      const auto parent =
          std::find_if(org.nodes.begin(), org.nodes.end(), [&](const auto &n) {
            return n.id == *current->parent_id;
          });
      need(parent != org.nodes.end(), "Pai editorial ausente.");
      current = &*parent;
    }
    return persistence::json::serialize(chain);
  };
  std::map<std::string, std::string> targets;
  for (const auto &n : b.nodes)
    need(targets.emplace(key(b, n), n.id).second,
         "A cópia contém posições editoriais ambíguas.");
  for (const auto &p : a.placements) {
    auto copy = p;
    copy.structure = target;
    copy.node.reset();
    if (p.node) {
      const auto node =
          std::find_if(a.nodes.begin(), a.nodes.end(),
                       [&](const auto &n) { return n.id == *p.node; });
      need(node != a.nodes.end(), "Unidade de origem ausente.");
      const auto at = targets.find(key(a, *node));
      need(at != targets.end(), "A cópia não corresponde à árvore de origem.");
      copy.node = at->second;
    }
    values.push_back(std::move(copy));
  }
  commit(s, values, expected);
}
std::vector<project::DocumentSummary>
documents_for_node(application::ProjectService &s, const std::string &node) {
  const auto snap = read(s);
  std::set<std::string> ids;
  for (const auto &org : snap.organizations)
    for (const auto &p : org.placements)
      if (p.node && *p.node == node)
        ids.insert(p.document);
  std::vector<project::DocumentSummary> out;
  for (const auto &d : snap.documents)
    if (ids.contains(d.id))
      out.push_back(d);
  return out;
}
} // namespace inde::editorial

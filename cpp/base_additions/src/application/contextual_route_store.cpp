#include "inde/application/contextual_route_store.hpp"
#include "contextual_planning_support.hpp"
#include <algorithm>
#include <set>
namespace inde::application::contextual_route_detail {
using persistence::SqliteDatabase;
namespace {
bool installed(SqliteDatabase &db) {
  return db.query_integer("SELECT count(*) FROM sqlite_master WHERE "
                          "type='table' AND name='contextual_visual_points'") ==
         1;
}
} // namespace
void ensure(SqliteDatabase &db) {
  if (installed(db))
    return;
  persistence::SqliteTransaction schema(db);
  db.execute(R"SQL(CREATE TABLE contextual_visual_points(
    visual_id TEXT NOT NULL, child_id TEXT NOT NULL,
    x INTEGER NOT NULL CHECK(x BETWEEN 0 AND 100000),
    y INTEGER NOT NULL CHECK(y BETWEEN 0 AND 100000),
    PRIMARY KEY(visual_id,child_id),
    FOREIGN KEY(visual_id) REFERENCES contextual_visual_items(id) ON DELETE CASCADE DEFERRABLE INITIALLY DEFERRED,
    FOREIGN KEY(child_id) REFERENCES contextual_participations(id) ON DELETE CASCADE DEFERRABLE INITIALLY DEFERRED
  );CREATE INDEX contextual_points_child ON contextual_visual_points(child_id);)SQL");
  schema.commit();
}
void load(SqliteDatabase &db, ContextualSnapshot &s, std::string &proof) {
  if (!installed(db))
    return;
  auto q = db.prepare(
      "SELECT p.visual_id,p.child_id,p.x,p.y FROM contextual_visual_points p "
      "JOIN contextual_visual_items v ON v.id=p.visual_id WHERE v.plan_id=? "
      "ORDER BY p.visual_id,p.child_id");
  q.bind(1, s.plan_id);
  std::size_t count{};
  while (q.step()) {
    if (++count > 20000)
      throw std::runtime_error(
          "A composição excede 20.000 posições de marcos; nada foi truncado.");
    const auto visual = q.column_text(0), child = q.column_text(1);
    const auto at = std::find_if(s.visual.begin(), s.visual.end(),
                                 [&](const auto &v) { return v.id == visual; });
    if (at == s.visual.end() || at->kind != "block")
      throw std::runtime_error("Marco sem trecho pai válido.");
    const auto x = q.column_integer(2), y = q.column_integer(3);
    if (x < 0 || x > 100000 || y < 0 || y > 100000 ||
        at->route_points.size() >= 2000)
      throw std::runtime_error("Posição de marco fora dos limites.");
    at->route_points.emplace(child, std::array<std::int64_t, 2>{x, y});
    for (const auto &value :
         {visual, child, std::to_string(x), std::to_string(y)})
      contextual_detail::evidence(proof, value);
  }
}
void validate(const ContextualSnapshot &s, const ContextualVisualItem &v,
              SqliteDatabase &db) {
  if (v.route_points.size() > 2000 ||
      (!v.route_points.empty() && v.kind != "block"))
    throw std::runtime_error(
        "Marcos só pertencem à face de um trecho, até 2.000 filhos.");
  if (v.route_points.empty())
    return;
  const auto &parent = contextual_detail::participation(s, v.participation_id);
  std::set<std::string> direct;
  auto children =
      db.prepare("SELECT id FROM contextual_participations WHERE plan_id=?");
  children.bind(1, parent.contents_plan_id);
  while (children.step())
    direct.insert(children.column_text(0));
  const auto old = std::find_if(s.visual.begin(), s.visual.end(),
                                [&](const auto &a) { return a.id == v.id; });
  for (const auto &[child, point] : v.route_points) {
    if (point[0] < 0 || point[0] > 100000 || point[1] < 0 || point[1] > 100000)
      throw std::runtime_error("O marco precisa permanecer na face do trecho.");
    // Retain dormant positions when a child is regrouped; never create or edit
    // a foreign child's position. Undo of regrouping can restore its layout.
    const bool unchanged = old != s.visual.end() &&
                           old->route_points.contains(child) &&
                           old->route_points.at(child) == point;
    if (!direct.contains(child) && !unchanged)
      throw std::runtime_error("O marco não pertence a um filho direto deste "
                               "trecho; atualize a composição.");
  }
}
void write(SqliteDatabase &db, const ContextualVisualItem &v) {
  if (!installed(db))
    return;
  auto erase =
      db.prepare("DELETE FROM contextual_visual_points WHERE visual_id=?");
  erase.bind(1, v.id);
  erase.run();
  auto insert =
      db.prepare("INSERT INTO contextual_visual_points(visual_id,child_id,x,y) "
                 "VALUES(?,?,?,?)");
  for (const auto &[child, point] : v.route_points) {
    insert.bind(1, v.id);
    insert.bind(2, child);
    insert.bind(3, point[0]);
    insert.bind(4, point[1]);
    insert.run();
    insert.reset();
  }
}
std::int64_t storage_budget(SqliteDatabase &db, const std::string &plan) {
  if (!installed(db))
    return 0;
  auto q = db.prepare(
      "SELECT count(*) FROM contextual_visual_points p JOIN "
      "contextual_visual_items v ON v.id=p.visual_id WHERE v.plan_id=?");
  q.bind(1, plan);
  q.step();
  return q.column_integer(0) * 220;
}
void budget(SqliteDatabase &db, const std::string &plan) {
  if (!installed(db))
    return;
  auto q = db.prepare(
      "SELECT count(*) FROM contextual_visual_points p JOIN "
      "contextual_visual_items v ON v.id=p.visual_id WHERE v.plan_id=?");
  q.bind(1, plan);
  q.step();
  if (q.column_integer(0) > 20000)
    throw std::runtime_error(
        "Limite de 20.000 posições de marcos nesta composição.");
}
} // namespace inde::application::contextual_route_detail

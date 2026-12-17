#include "inde/application/contextual_routes.hpp"
#include "inde/application/project_service.hpp"
#include "inde/persistence/json.hpp"
#include "inde/persistence/sqlite_database.hpp"
#include <fstream>
#include <glib.h>
#include <iostream>
using namespace inde;
namespace fs = std::filesystem;
using namespace application;
void check(bool ok, const char *message) {
  if (!ok)
    throw std::runtime_error(message);
}
template <class F> void refuses(F action) {
  bool failed = false;
  try {
    action();
  } catch (const std::exception &) {
    failed = true;
  }
  check(failed, "Invalid geometry or stale snapshot accepted");
}
int main(int argc, char **argv) {
  try {
    const auto root = argc == 2 ? fs::path(argv[1])
                                : fs::temp_directory_path() /
                                      ("inde-route-" + project::new_uuid());
    check(!fs::exists(root), "Use a new synthetic fixture path");
    fs::create_directories(root);
    g_setenv("XDG_CONFIG_HOME", (root / "perfil").c_str(), true);
    ProjectService p;
    p.create(root / "Percursos.inde", "Arrasto de marcos fictício");
    const auto work = p.start_work("Os marcos do farol", "", "Ficção").id;
    ContextualPlanningService s(p);
    const auto plan = s.create_plan(work, "Face do trecho");
    const auto parent = s.create_moment(s.snapshot(plan), "O percurso", "");
    const auto interior = s.develop(s.snapshot(plan), parent);
    for (int i = 0; i < 7; ++i)
      s.create_moment(s.snapshot(interior), "Filho " + std::to_string(i + 1),
                      "");
    const auto children = s.snapshot(interior);
    const auto child = children.participations[3].id;
    const auto nested =
        s.develop(s.snapshot(interior), children.participations[0].id);
    const auto foreign = s.create_moment(s.snapshot(nested), "Neto", "");
    auto layout = contextual_visual_layout(s.snapshot(plan));
    layout[0].shape = "wavy";
    layout[0].curve = {100, 800, 200, 900, 400};
    s.save_visual(s.snapshot(plan), layout);
    {
      persistence::SqliteDatabase db(root /
                                     "Percursos.inde/data/project.sqlite3");
      check(db.query_integer("SELECT count(*) FROM sqlite_master WHERE "
                             "name='contextual_visual_points'") == 0,
            "Reading installed a geometry table");
    }
    auto before = s.snapshot(plan);
    auto nodes = contextual_route_points(s.snapshot(interior), layout[0]);
    check(nodes.size() == 7, "Expected direct children only");
    auto straight = layout[0];
    straight.shape = "straight";
    const auto flat = contextual_route_points(s.snapshot(interior), straight);
    auto no_move =
        contextual_drag_route_point(straight, flat, child, flat[3].x, .9);
    check(no_move == straight, "Straight vertical gesture created a change");
    auto moved = contextual_drag_route_point(straight, flat, child, .55, .9);
    check(moved.route_points.at(child)[0] == 55000,
          "Straight horizontal position not applied");
    check(moved.route_points.at(child)[1] == 20000,
          "Straight drag lost the stored curved height");
    auto outside = contextual_drag_route_point(straight, flat, child, 1, 0);
    check(outside.route_points.at(child)[0] < std::llround(flat[4].x * 100000),
          "Marker crossed the next reading position");
    auto curve = contextual_drag_route_point(layout[0], nodes, child, .55, .7);
    check(curve.route_points.at(child)[0] == 55000 &&
              curve.route_points.at(child)[1] == 70000,
          "Curve must move in both axes");
    auto broken = layout[0];
    broken.shape = "ecg";
    auto sharp = contextual_drag_route_point(
        broken, contextual_route_points(s.snapshot(interior), broken), child,
        .55, .8);
    check(sharp.route_points.at(child)[1] == 80000,
          "Broken route refused vertical movement");
    auto proposed = layout;
    proposed[0] = curve;
    const auto child_revision = s.snapshot(interior).revision;
    const auto saved =
        s.save_visual(before, proposed, {{interior, child_revision}});
    check(saved.visual[0].route_points == curve.route_points,
          "Coordinates not persisted");
    check(saved.revision != before.revision,
          "Coordinates missing from optimistic revision");
    check(s.snapshot(interior).dependencies.empty(),
          "Geometry created narrative relations");
    // First use installs the extension before capturing the operation. Undo
    // must therefore include the very first insert, without changing the core
    // schema.
    const auto reversal = p.reversal_impact(p.project_operations().front().id);
    check(reversal.allowed, "First drag cannot be reversed");
    p.confirm_project_operation(reversal);
    check(s.snapshot(plan).visual[0].route_points.empty(),
          "First drag undo lost atomicity");
    s.save_visual(s.snapshot(plan), proposed, {{interior, child_revision}});
    before = s.snapshot(plan);
    s.create_moment(s.snapshot(interior), "Novo filho durante o gesto", "");
    refuses(
        [&] { s.save_visual(before, layout, {{interior, child_revision}}); });
    check(s.snapshot(plan).revision == before.revision,
          "Stale child changed parent geometry");
    auto invalid = proposed;
    invalid[0].route_points[foreign] = {50000, 50000};
    refuses([&] { s.save_visual(before, invalid); });
    invalid = proposed;
    invalid[0].route_points.at(child)[0] = 100001;
    refuses([&] { s.save_visual(before, invalid); });
    check(s.snapshot(plan).revision == before.revision,
          "Invalid geometry partly committed");
    auto local = s.snapshot(interior);
    std::vector<std::string> reversed;
    for (auto it = local.participations.rbegin();
         it != local.participations.rend(); ++it)
      reversed.push_back(it->id);
    s.sequence_selection(local, reversed, true, false);
    const auto reordered = contextual_route_points(s.snapshot(interior),
                                                   s.snapshot(plan).visual[0]);
    for (std::size_t i = 1; i < reordered.size(); ++i)
      check(reordered[i].x > reordered[i - 1].x, "Reordering crossed markers");
    const auto mark =
        std::find_if(reordered.begin(), reordered.end(), [&](const auto &n) {
          return n.participation_id == child;
        });
    check(mark != reordered.end() && mark->y == .7,
          "Height lost child identity after reorder");
    const auto removed = children.participations[5].id;
    const auto preserved = s.snapshot(plan).visual[0].route_points;
    s.detach(s.snapshot(interior), removed);
    check(!s.snapshot(plan).visual[0].route_points.contains(removed),
          "Deleted child's geometry orphaned");
    const auto restore = p.reversal_impact(p.project_operations().front().id);
    check(restore.allowed, "Child deletion with geometry cannot be reversed");
    p.confirm_project_operation(restore);
    check(s.snapshot(plan).visual[0].route_points == preserved,
          "Undo child removal did not restore points");
    p.save();
    p.close();
    p.open(root / "Percursos.inde");
    check(s.snapshot(plan).visual[0].route_points == preserved,
          "Reopen lost coordinates");
    p.save_as(root / "Copia.inde");
    check(s.snapshot(plan).visual[0].route_points == preserved,
          "Save As lost per-parent geometry");
    p.close();
    p.open(root / "Percursos.inde");
    std::ofstream fixture(root / "fixture.json");
    fixture << persistence::json::serialize(persistence::json::Value::Object{
        {"project", (root / "Percursos.inde").string()},
        {"plan", plan},
        {"interior", interior},
        {"parent", parent},
        {"child", child}});
    std::cout << "PASS route axes, spacing/order clamps, identity, "
                 "persistence, first-drag undo, stale child, foreign ID, "
                 "bounds, removal undo, reopen and Save As\n";
    if (argc == 1) {
      p.close();
      fs::remove_all(root);
    }
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

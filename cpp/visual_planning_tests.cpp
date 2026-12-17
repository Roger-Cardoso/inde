#include "cronoline.hpp"
#include "inde/application/contextual_routes.hpp"
#include "inde/application/project_service.hpp"
#include <fstream>
#include <glib.h>
#include <iostream>
using namespace inde;
namespace fs = std::filesystem;
void check(bool yes, const char *message) {
  if (!yes)
    throw std::runtime_error(message);
}
template <class F> void refuses(F action) {
  bool failed = false;
  try {
    action();
  } catch (const std::exception &) {
    failed = true;
  }
  check(failed, "Invalid or stale operation accepted");
}
int main(int argc, char **argv) {
  try {
    if (argc == 4 && std::string(argv[1]) == "--roundtrip") {
      const auto imported = cronoline::import_projection(argv[2]);
      std::ofstream out(argv[3], std::ios::binary);
      out << cronoline::encode(imported);
      check(bool(out), "Round-trip output failed");
      return 0;
    }
    const auto root = argc == 2 ? fs::path(argv[1])
                                : fs::temp_directory_path() /
                                      ("inde-visual-" + project::new_uuid());
    check(!fs::exists(root), "Fixture directory must be new");
    fs::create_directories(root);
    g_setenv("XDG_CONFIG_HOME", (root / "perfil").c_str(), true);
    application::ProjectService p;
    p.create(root / "Percursos.inde", "Percursos e projeção fictícios");
    const auto work =
        p.start_work("O farol e as sete pistas", "", "Universo fictício").id;
    application::ContextualPlanningService service(p);
    const auto plan = service.create_plan(work, "Percurso do farol");
    const auto parent =
        service.create_moment(service.snapshot(plan), "Sete pistas",
                              "Interior em ordem de leitura manual");
    const auto children = service.develop(service.snapshot(plan), parent);
    const auto empty =
        service.create_moment(service.snapshot(plan), "Sem interior", "");
    for (int i = 0; i < 7; ++i)
      service.create_moment(service.snapshot(children),
                            "Pista " + std::to_string(i + 1),
                            "Ideia fictícia " + std::to_string(i + 1));
    const auto nested =
        service.develop(service.snapshot(children),
                        service.snapshot(children).participations[2].id);
    for (int i = 0; i < 3; ++i)
      service.create_moment(service.snapshot(nested),
                            "Neta " + std::to_string(i), "");
    auto layout = application::contextual_visual_layout(service.snapshot(plan));
    for (auto &v : layout)
      if (v.participation_id == parent) {
        v.shape = "wavy";
        v.width = 1000;
        v.height = 230;
        v.curve = {100, 800, 200, 900, 400};
      }
    for (auto &v : layout)
      if (v.participation_id == empty) {
        v.x = 1120;
        v.y = 60;
      }
    service.save_visual(service.snapshot(plan), layout);
    const auto parent_visual = layout.front();
    auto before = service.snapshot(children);
    auto points = application::contextual_route_points(before, parent_visual);
    check(points.size() == 7,
          "Expected one marker per direct child, without grandchildren");
    check(points.front().x == 0 && points.back().x == 1,
          "Route endpoints do not follow reading rank");
    for (std::size_t i = 1; i < points.size(); ++i)
      check(points[i].x > points[i - 1].x, "Reading positions not ordered");
    auto zero = before;
    zero.participations.clear();
    check(application::contextual_route_points(zero, parent_visual).empty(),
          "Empty interior invented markers");
    zero.participations.push_back(before.participations.front());
    const auto single =
        application::contextual_route_points(zero, parent_visual);
    check(single.size() == 1 && single[0].x == .5, "Single child not centered");
    std::vector<std::string> order;
    for (auto it = before.participations.rbegin();
         it != before.participations.rend(); ++it)
      order.push_back(it->id);
    service.sequence_selection(before, order, true, false);
    const auto reordered = service.snapshot(children);
    points = application::contextual_route_points(reordered, parent_visual);
    check(points.front().participation_id == order.front() &&
              points.back().participation_id == order.back(),
          "Manual reading order not reflected");
    check(reordered.dependencies.empty(),
          "Reading order invented temporal succession");
    const auto actual_layout =
        application::contextual_visual_layout(service.snapshot(plan));
    check(actual_layout.size() == layout.size(),
          "Reading order changed visual items");
    for (const auto &v : layout)
      check(std::ranges::any_of(actual_layout,
                                [&](const auto &a) { return a == v; }),
            "Reading order moved the parent's visual geometry");
    refuses([&] { service.sequence_selection(before, order, true, false); });
    auto bad = order;
    bad[0] = bad[1];
    refuses([&] { service.sequence_selection(reordered, bad, true, false); });
    using namespace cronoline;
    Projection projection;
    projection.fields = {{"camera", Fields{{"x", 20}, {"y", 5}, {"zoom", 1.5}}},
                         {"author_note", "Ficção 🙂 — ação"}};
    Line line{
        {{"id", project::new_uuid()}, {"name", "Pistas"}, {"type", "wavy"}},
        {}};
    for (std::size_t i = 0; i < reordered.participations.size(); ++i)
      line.points.push_back(
          {{"id", project::new_uuid()},
           {"name", reordered.participations[i].title},
           {"x", static_cast<std::int64_t>(i * 100)},
           {"y", i % 2 ? 30 : -20},
           {"inde_participation_id", i == 0 ? parent
                                     : i + 1 == reordered.participations.size()
                                         ? empty
                                         : std::string{}},
           {"cp1", Fields{{"x", -30}, {"y", -10}}},
           {"cp2", Fields{{"x", 30}, {"y", 10}}}});
    projection.tracks.push_back({{{"id", project::new_uuid()},
                                  {"name", "O farol"},
                                  {"color", "#2a78c4"}},
                                 {line}});
    projection.separators.push_back(
        {{"id", project::new_uuid()}, {"name", "Revelação"}, {"x", 250}});
    auto attachment = load(p.current()->path(), plan);
    save(attachment, projection);
    const auto saved = load(p.current()->path(), plan);
    check(encode(saved.projection) == encode(projection),
          "Sopa round-trip changed authorial fields");
    auto edited = projection;
    edited.tracks.front().fields["name"] = "Faixa revisada";
    save(saved, edited);
    refuses([&] { save(saved, projection); });
    check(encode(load(p.current()->path(), plan).projection) == encode(edited),
          "Stale save overwrote projection");
    // Restore the demo's initial projection using a fresh observed attachment.
    save(load(p.current()->path(), plan), projection);
    Line a{{},
           {{{"x", 0}, {"name", "A"}},
            {{"x", 100}, {"name", "B"}, {"inde_participation_id", "same"}}}};
    Line b{{},
           {{{"x", 100},
             {"name", "B"},
             {"label", "Continuação"},
             {"inde_participation_id", "same"}},
            {{"x", 200}, {"name", "C"}}}};
    const auto joined = joined_points(a, b);
    check(joined.size() == 3 && text(joined[1], "label") == "Continuação",
          "Joining duplicated boundary or lost segment label");
    a.points.insert(a.points.begin() + 1,
                    {{"x", .05}, {"name", "Marco próximo preservado"}});
    check(joined_points(a, b).size() == 4,
          "Joining collapsed a nearby independent marker");
    b.points.front()["inde_participation_id"] = "other";
    refuses([&] { joined_points(a, b); });
    p.save();
    p.close();
    p.open(root / "Percursos.inde");
    check(service.snapshot(children).participations.front().id == order.front(),
          "Reading order lost after reopen");
    check(encode(load(p.current()->path(), plan).projection) ==
              encode(projection),
          "Projection lost after reopen");
    std::ofstream out(root / "fixture.json");
    out << persistence::json::serialize(persistence::json::Value::Object{
        {"project", (root / "Percursos.inde").string()},
        {"work", work},
        {"plan", plan},
        {"parent", parent},
        {"children", children},
        {"empty", empty}});
    std::cout << "PASS direct-child marker count/identity, manual order, no "
                 "succession, stale guard, reopen, sopa Unicode/handles/links, "
                 "join and conflict\n";
    if (argc == 1)
      fs::remove_all(root);
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

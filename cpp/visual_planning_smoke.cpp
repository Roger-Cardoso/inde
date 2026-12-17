#include "inde/ui/main_window.hpp"
#include "inde/ui/narrative_projection_workspace.hpp"
#include "inde/ui/narrative_structure_workspace.hpp"
#include "main_window_smoke.hpp"
#include "service_credentials.hpp"
#include "ui/contextual_planning_page.hpp"
#include <gdk/x11/gdkx.h>
#include <iostream>
namespace {
template <class T, class F> T *find(Gtk::Widget &w, F test) {
  if (auto *p = dynamic_cast<T *>(&w); p && test(*p))
    return p;
  for (auto *c = w.get_first_child(); c; c = c->get_next_sibling())
    if (auto *p = find<T>(*c, test))
      return p;
  return nullptr;
}
} // namespace
int run_visual_planning_studio(const Glib::RefPtr<Gtk::Application> &app,
                               const std::filesystem::path &path,
                               const std::filesystem::path &observation) {
  using namespace inde;
  using services::A;
  using services::O;
  using services::V;
  application::ProjectService source;
  source.open(path);
  const auto work = source.catalog().works.front().id;
  application::ContextualPlanningService plans(source);
  const auto list = plans.plans(work);
  const auto root = std::ranges::find_if(
      list, [](const auto &p) { return p.title == "Percurso do farol"; });
  if (root == list.end())
    throw std::runtime_error(
        "Use a amostra de percursos gerada pelo launcher.");
  const auto plan = root->id;
  const auto parent = plans.snapshot(plan).participations.front().id;
  source.close();
  std::unique_ptr<ui::MainWindow> window;
  sigc::connection timer;
  bool initial = false;
  app->signal_activate().connect([&] {
    window = std::make_unique<ui::MainWindow>(path);
    app->add_window(*window);
    window->signal_unmap().connect([&] { timer.disconnect(); });
    window->set_default_size(1400, 1000);
    window->present();
    timer = Glib::signal_timeout().connect(
        [&] {
          if (!window->get_mapped())
            return true;
          try {
            if (!initial) {
              window->lookup_action("show-planning")->activate();
              auto *pages = find<Gtk::Stack>(*window, [](auto &s) {
                return s.get_child_by_name("narrative") != nullptr;
              });
              if (!pages)
                throw std::runtime_error("Plano narrativo não encontrado");
              pages->set_visible_child("narrative");
              auto *builder = find<ui::NarrativeStructureWorkspace>(
                  *window, [](auto &) { return true; });
              builder->refresh();
              auto *page = find<ui::ContextualPlanningPage>(
                  *window, [](auto &) { return true; });
              page->reveal(work, plan, parent);
              auto *surface = find<Gtk::Stack>(*window, [](auto &s) {
                return s.get_child_by_name("contextual") != nullptr;
              });
              surface->set_visible_child("contextual");
              initial = true;
            }
            auto *surface = gtk_native_get_surface(GTK_NATIVE(window->gobj()));
            if (!surface)
              return true;
            A controls, labels, routes;
            std::function<void(Gtk::Widget &)> walk = [&](Gtk::Widget &w) {
              if (auto *canvas = dynamic_cast<ui::ContextualCanvas *>(&w))
                for (const auto &[parent, points] : canvas->routes()) {
                  A nodes;
                  for (const auto &p : points)
                    nodes.emplace_back(O{{"id", p.participation_id},
                                         {"title", p.title},
                                         {"x", p.x},
                                         {"y", p.y}});
                  const auto v = std::find_if(
                      canvas->items().begin(), canvas->items().end(),
                      [&](const auto &item) {
                        return item.participation_id == parent;
                      });
                  if (v == canvas->items().end())
                    continue;
                  const auto camera = canvas->camera();
                  routes.emplace_back(
                      O{{"parent", parent},
                        {"visual_id", v->id},
                        {"shape", v->shape},
                        {"points", nodes},
                        {"camera", A{camera[0], camera[1], camera[2]}},
                        {"frame", O{{"x", v->x},
                                    {"y", v->y},
                                    {"width", v->width},
                                    {"height", v->height},
                                    {"expanded", v->expanded}}}});
                }
              const auto name = w.get_name().raw();
              std::string caption, value;
              bool record = false;
              if (auto *b = dynamic_cast<Gtk::Button *>(&w)) {
                caption = b->get_label().raw();
                record = !caption.empty();
              }
              if (auto *l = dynamic_cast<Gtk::Label *>(&w);
                  l && l->get_mapped())
                labels.emplace_back(l->get_text().raw());
              if (auto *combo = dynamic_cast<Gtk::ComboBoxText *>(&w)) {
                value = combo->get_active_id().raw();
                record = true;
              }
              if (auto *spin = dynamic_cast<Gtk::SpinButton *>(&w)) {
                value = spin->get_text().raw();
                record = true;
              }
              if (auto *entry = dynamic_cast<Gtk::Entry *>(&w)) {
                value = entry->get_text().raw();
                record = true;
              }
              if (name == "contextual-canvas" || name == "projection-chart" ||
                  name == "narrative-projection-workspace")
                record = true;
              if (record && w.get_mapped()) {
                graphene_point_t zero{0, 0}, at{};
                const bool placed = gtk_widget_compute_point(
                    w.gobj(), GTK_WIDGET(window->gobj()), &zero, &at);
                const auto width = w.get_width(), height = w.get_height();
                auto *picked =
                    placed ? gtk_widget_pick(
                                 GTK_WIDGET(window->gobj()),
                                 at.x + static_cast<float>(width) / 2.0F,
                                 at.y + static_cast<float>(height) / 2.0F,
                                 GTK_PICK_DEFAULT)
                           : nullptr;
                const bool hit =
                    picked && (picked == w.gobj() ||
                               gtk_widget_is_ancestor(picked, w.gobj()));
                controls.emplace_back(O{{"name", name},
                                        {"label", caption},
                                        {"value", value},
                                        {"sensitive", w.get_sensitive()},
                                        {"hittable", hit},
                                        {"x", static_cast<int>(at.x)},
                                        {"y", static_cast<int>(at.y)},
                                        {"width", width},
                                        {"height", height}});
              }
              for (auto *c = w.get_first_child(); c; c = c->get_next_sibling())
                walk(*c);
            };
            walk(*window);
            A dialogs;
            auto *tops = gtk_window_get_toplevels();
            for (guint i = 0; i < g_list_model_get_n_items(tops); ++i) {
              auto *other = GTK_WINDOW(g_list_model_get_item(tops, i));
              if (other != GTK_WINDOW(window->gobj()) &&
                  gtk_widget_get_mapped(GTK_WIDGET(other)) &&
                  gtk_window_get_transient_for(other) ==
                      GTK_WINDOW(window->gobj())) {
                auto *child_surface = gtk_native_get_surface(GTK_NATIVE(other));
                if (child_surface)
                  dialogs.emplace_back(
                      O{{"window", static_cast<std::int64_t>(
                                       gdk_x11_surface_get_xid(child_surface))},
                        {"parent", static_cast<std::int64_t>(
                                       gdk_x11_surface_get_xid(surface))},
                        {"modal", bool(gtk_window_get_modal(other))}});
              }
              g_object_unref(other);
            }
            services::private_write(
                observation,
                persistence::json::serialize(
                    O{{"window", static_cast<std::int64_t>(
                                     gdk_x11_surface_get_xid(surface))},
                      {"controls", controls},
                      {"labels", labels},
                      {"routes", routes},
                      {"native_dialogs", dialogs}}));
          } catch (const std::exception &e) {
            std::cerr << "Visual observer: " << e.what() << '\n';
          }
          return true;
        },
        150);
  });
  app->run();
  timer.disconnect();
  window.reset();
  return 0;
}

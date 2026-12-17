#include "publication_ui.hpp"
#include "ui/theme_compatibility.hpp"
#include <fstream>
#include <gdk/x11/gdkx.h>
#include <iostream>
using namespace inde;
using services::A;
using services::O;
using services::V;
int main(int argc, char **argv) {
  try {
    services::require(argc == 2 || argc == 3, "Use PROJETO [OBSERVACAO.json]");
    ui::configure_gtk_theme_base();
    auto app = Gtk::Application::create("io.github.inde.github.studio",
                                        Gio::Application::Flags::NON_UNIQUE);
    application::ProjectService source;
    source.open(argv[1]);
    publication::Service service(source);
    Gtk::Window window;
    window.set_title("INDE — GitHub e publicação");
    window.set_default_size(1200, 1000);
    ui::PublicationPage page(service);
    Gtk::Box root(Gtk::Orientation::VERTICAL, 8);
    Gtk::Label banner;
    if (g_getenv("INDE_GITHUB_DEMO_CONFIG")) {
      banner.set_text("DEMO LOCAL — GitHub fictício, repositório Git real "
                      "isolado. Nenhum envio ao GitHub real.");
      root.append(banner);
    }
    root.append(page);
    page.set_vexpand(true);
    window.set_child(root);
    auto closing = window.signal_close_request().connect(
        [&] {
          if (!page.can_leave())
            return true;
          gtk_window_set_focus(window.gobj(), nullptr);
          window.hide();
          app->quit();
          return true;
        },
        false);
    sigc::connection observer;
    app->signal_activate().connect([&] {
      app->add_window(window);
      window.present();
      page.refresh();
      if (argc == 3)
        observer = Glib::signal_timeout().connect(
            [&] {
              auto *surface = gtk_native_get_surface(GTK_NATIVE(window.gobj()));
              if (!surface)
                return true;
              A controls, labels;
              bool busy = false;
              std::function<void(Gtk::Widget &)> walk =
                  [&](Gtk::Widget &widget) {
                    if (auto *panel = dynamic_cast<ui::GitHubPanel *>(&widget))
                      busy |= panel->busy();
                    std::string label;
                    if (auto *button = dynamic_cast<Gtk::Button *>(&widget))
                      label = button->get_label();
                    if (auto *caption = dynamic_cast<Gtk::Label *>(&widget);
                        caption && caption->get_mapped())
                      labels.emplace_back(caption->get_text().raw());
                    const auto name = widget.get_name().raw();
                    if (!label.empty() || name.starts_with("github-") ||
                        name == "publication-catalog-tab") {
                      graphene_point_t input{0, 0}, point{};
                      const bool position = gtk_widget_compute_point(
                          widget.gobj(), GTK_WIDGET(window.gobj()), &input,
                          &point);
                      const auto width = widget.get_width(),
                                 height = widget.get_height();
                      auto *picked =
                          position
                              ? gtk_widget_pick(
                                    GTK_WIDGET(window.gobj()),
                                    point.x + static_cast<float>(width) / 2,
                                    point.y + static_cast<float>(height) / 2,
                                    GTK_PICK_DEFAULT)
                              : nullptr;
                      const bool hit =
                          picked &&
                          (picked == widget.gobj() ||
                           gtk_widget_is_ancestor(picked, widget.gobj()));
                      controls.emplace_back(
                          O{{"label", label},
                            {"name", name},
                            {"mapped", widget.get_mapped()},
                            {"sensitive", widget.get_sensitive()},
                            {"hittable", hit},
                            {"x", static_cast<std::int64_t>(point.x)},
                            {"y", static_cast<std::int64_t>(point.y)},
                            {"width", width},
                            {"height", height}});
                    }
                    for (auto *child = widget.get_first_child(); child;
                         child = child->get_next_sibling())
                      walk(*child);
                  };
              walk(root);
              const V state = O{
                  {"window",
                   static_cast<std::int64_t>(gdk_x11_surface_get_xid(surface))},
                  {"busy", busy},
                  {"controls", controls},
                  {"labels", labels}};
              services::private_write(argv[2],
                                      persistence::json::serialize(state));
              return true;
            },
            150);
    });
    app->run(1, argv);
    observer.disconnect();
    closing.disconnect();
    window.unset_child();
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

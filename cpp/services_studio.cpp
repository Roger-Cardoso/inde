#include "comments_ui.hpp"
#include "services_ui.hpp"
#include "ui/theme_compatibility.hpp"
#include <cmath>
#include <fstream>
#include <gdk/x11/gdkx.h>
#include <iostream>

namespace json = inde::persistence::json;
using V = json::Value;
using O = V::Object;
int main(int argc, char **argv) {
  try {
    inde::ui::configure_gtk_theme_base();
    if (argc != 2 && argc != 3)
      throw std::runtime_error(
          "Use inde_comments_studio CONFIGURACAO.json [OBSERVACAO.json]");
    std::ifstream stream(argv[1]);
    std::string raw((std::istreambuf_iterator<char>(stream)), {});
    if (raw.size() > 65536)
      throw std::runtime_error("Configuração excessiva");
    const auto config = json::parse(raw);
    const std::filesystem::path observation = argc == 3 ? argv[2] : "";
    auto app = Gtk::Application::create("io.github.inde.comments.studio",
                                        Gio::Application::Flags::NON_UNIQUE);
    Gtk::Window window;
    window.set_title("INDE — Serviços de publicação");
    window.set_default_size(1120, 850);
    inde::ui::CommentsPanel panel;
    inde::ui::ServicesPanel services(
        std::getenv("INDE_PUBLICACAO_RECURSOS")
            ? std::getenv("INDE_PUBLICACAO_RECURSOS")
            : ".");
    Gtk::Notebook notebook;
    Gtk::Box root(Gtk::Orientation::VERTICAL, 8);
    Gtk::Label site_label;
    site_label.set_xalign(0);
    root.append(site_label);
    root.append(notebook);
    notebook.set_vexpand(true);
    notebook.append_page(services, "Serviços");
    notebook.append_page(panel, "Comentários");
    notebook.get_tab_label(services)->set_name("services-tab");
    notebook.get_tab_label(panel)->set_name("comments-tab");
    window.set_child(root);
    panel.configure(inde::services::text(config, "api_url"),
                    config.at("site_origin").as_string(), {},
                    inde::services::text(config, "credential"));
    services.configure(config.at("site_origin").as_string(),
                       inde::services::text(config, "api_url"));
    site_label.set_text("Site fictício: " +
                        config.at("site_origin").as_string());
    services.signal_ready.connect([&](const V &connection) {
      panel.configure(connection.at("api_url").as_string(),
                      config.at("site_origin").as_string(), {});
      site_label.set_text(
          "Site fictício: " + config.at("site_origin").as_string() + " · " +
          connection.at("api_url").as_string());
      auto state = config.as_object();
      state["api_url"] = connection.at("api_url");
      state["public_key"] = connection.at("public_key");
      inde::services::private_write(argv[1], json::serialize(state));
    });
    auto close = window.signal_close_request().connect(
        [&] {
          if (panel.busy() || services.busy())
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
      if (!observation.empty())
        observer = Glib::signal_timeout().connect(
            [&] {
              auto *surface = gtk_native_get_surface(GTK_NATIVE(window.gobj()));
              if (!surface)
                return true;
              V::Array controls, labels;
              O data{{"window", static_cast<std::int64_t>(
                                    gdk_x11_surface_get_xid(surface))},
                     {"busy", panel.busy() || services.busy()}};
              if (auto *focus = gtk_root_get_focus(GTK_ROOT(window.gobj())))
                data["focus_type"] = G_OBJECT_TYPE_NAME(focus);
              double transform_x = 0, transform_y = 0;
              gtk_native_get_surface_transform(GTK_NATIVE(window.gobj()),
                                               &transform_x, &transform_y);
              data["surface_offset_x"] = transform_x;
              data["surface_offset_y"] = transform_y;
              std::function<void(Gtk::Widget &)> walk = [&](Gtk::Widget &w) {
                std::string label;
                if (auto *b = dynamic_cast<Gtk::Button *>(&w)) {
                  label = b->get_label();
                  if (label.empty()) {
                    std::function<void(GtkWidget *)> find = [&](GtkWidget *v) {
                      if (GTK_IS_LABEL(v) && label.empty())
                        label = gtk_label_get_text(GTK_LABEL(v));
                      for (auto *c = gtk_widget_get_first_child(v); c;
                           c = gtk_widget_get_next_sibling(c))
                        find(c);
                    };
                    find(w.gobj());
                  }
                }
                if (auto *l = dynamic_cast<Gtk::Label *>(&w);
                    l && l->get_mapped())
                  labels.emplace_back(l->get_text().raw());
                const auto name = w.get_name().raw();
                if (!label.empty() || (name.starts_with("comments-") ||
                                       name.starts_with("services-"))) {
                  graphene_rect_t bounds{};
                  if (gtk_widget_compute_bounds(
                          w.gobj(), GTK_WIDGET(window.gobj()), &bounds)) {
                    auto *hit = gtk_widget_pick(
                        GTK_WIDGET(window.gobj()),
                        bounds.origin.x + bounds.size.width / 2,
                        bounds.origin.y + bounds.size.height / 2,
                        GTK_PICK_DEFAULT);
                    O item{
                        {"label", label},
                        {"name", name},
                        {"mapped", w.get_mapped()},
                        {"sensitive", bool(gtk_widget_is_sensitive(w.gobj()))},
                        {"hittable",
                         bool(hit && (hit == w.gobj() ||
                                      gtk_widget_is_ancestor(hit, w.gobj())))},
                        {"x", static_cast<std::int64_t>(
                                  std::lround(bounds.origin.x))},
                        {"y", static_cast<std::int64_t>(
                                  std::lround(bounds.origin.y))},
                        {"width", static_cast<std::int64_t>(
                                      std::lround(bounds.size.width))},
                        {"height", static_cast<std::int64_t>(
                                       std::lround(bounds.size.height))}};
                    if (auto *e = dynamic_cast<Gtk::Entry *>(&w))
                      item["value"] = e->get_text().raw();
                    if (auto *c = dynamic_cast<Gtk::ComboBoxText *>(&w))
                      item["value"] = c->get_active_id().raw();
                    if (auto *v = dynamic_cast<Gtk::TextView *>(&w))
                      item["value"] = v->get_buffer()->get_text().raw();
                    controls.emplace_back(std::move(item));
                  }
                }
                for (auto *c = w.get_first_child(); c;
                     c = c->get_next_sibling())
                  walk(*c);
              };
              walk(root);
              V::Array dialogs;
              auto *tops = gtk_window_get_toplevels();
              for (guint index = 0; index < g_list_model_get_n_items(tops);
                   ++index) {
                auto *top = GTK_WINDOW(g_list_model_get_item(tops, index));
                if (top != window.gobj() &&
                    gtk_widget_get_mapped(GTK_WIDGET(top)) &&
                    gtk_window_get_modal(top)) {
                  auto *s = gtk_native_get_surface(GTK_NATIVE(top));
                  const auto xid =
                      static_cast<std::int64_t>(gdk_x11_surface_get_xid(s));
                  auto *parent = gtk_window_get_transient_for(top);
                  dialogs.emplace_back(
                      O{{"window", xid},
                        {"modal", true},
                        {"parent", static_cast<std::int64_t>(
                                       parent ? gdk_x11_surface_get_xid(
                                                    gtk_native_get_surface(
                                                        GTK_NATIVE(parent)))
                                              : 0)}});
                  std::function<void(GtkWidget *)> inspect = [&](GtkWidget *w) {
                    const char *caption =
                        GTK_IS_BUTTON(w) ? gtk_button_get_label(GTK_BUTTON(w))
                                         : nullptr;
                    if (gtk_widget_get_mapped(w) &&
                        ((caption && *caption) || GTK_IS_EDITABLE(w))) {
                      graphene_rect_t b{};
                      if (gtk_widget_compute_bounds(w, GTK_WIDGET(top), &b)) {
                        auto *hit = gtk_widget_pick(
                            GTK_WIDGET(top), b.origin.x + b.size.width / 2,
                            b.origin.y + b.size.height / 2, GTK_PICK_DEFAULT);
                        O c{{"window", xid},
                            {"label", caption ? caption : ""},
                            {"name", gtk_widget_get_name(w)},
                            {"mapped", true},
                            {"sensitive", bool(gtk_widget_is_sensitive(w))},
                            {"hittable",
                             bool(hit && (hit == w ||
                                          gtk_widget_is_ancestor(hit, w)))},
                            {"x", static_cast<std::int64_t>(
                                      std::lround(b.origin.x))},
                            {"y", static_cast<std::int64_t>(
                                      std::lround(b.origin.y))},
                            {"width", static_cast<std::int64_t>(
                                          std::lround(b.size.width))},
                            {"height", static_cast<std::int64_t>(
                                           std::lround(b.size.height))}};
                        if (GTK_IS_EDITABLE(w))
                          c["value"] = gtk_editable_get_text(GTK_EDITABLE(w));
                        controls.emplace_back(std::move(c));
                      }
                    }
                    for (auto *child = gtk_widget_get_first_child(w); child;
                         child = gtk_widget_get_next_sibling(child))
                      inspect(child);
                  };
                  inspect(GTK_WIDGET(top));
                }
                g_object_unref(top);
              }
              data["native_dialogs"] = std::move(dialogs);
              data["controls"] = std::move(controls);
              data["labels"] = std::move(labels);
              std::ofstream temp(observation.string() + ".tmp");
              temp << json::serialize(data, false);
              temp.close();
              std::filesystem::rename(observation.string() + ".tmp",
                                      observation);
              return true;
            },
            100);
    });
    app->run(1, argv);
    observer.disconnect();
    close.disconnect();
    gtk_window_set_focus(window.gobj(), nullptr);
    while (notebook.get_n_pages())
      notebook.remove_page(-1);
    window.unset_child();
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

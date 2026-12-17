#include "publication_ui.hpp"
#include <fstream>
#include <iostream>
int main(int argc, char **argv) {
  if (argc != 3)
    return 2;
  try {
    auto app = Gtk::Application::create("io.github.inde.services.project.test",
                                        Gio::Application::Flags::NON_UNIQUE);
    inde::application::ProjectService source;
    source.open(argv[1]);
    inde::publication::Service service(source);
    inde::publication::Site site;
    site.name = "Site fictício do gerenciador";
    site.author = "Autoria fictícia";
    site.description = "Site fictício para a integração do gerenciador";
    site.origin = "https://farol.inde.invalid";
    site = service.create_site(site);
    Gtk::Window window;
    window.set_default_size(1120, 850);
    inde::ui::PublicationPage page(service);
    window.set_child(page);
    int result = 1;
    app->signal_activate().connect([&] {
      app->add_window(window);
      window.present();
      page.refresh();
      Glib::signal_idle().connect_once([&] {
        try {
          inde::ui::ServicesPanel *panel = nullptr;
          std::function<void(Gtk::Widget &)> walk = [&](Gtk::Widget &w) {
            if (auto *s = dynamic_cast<inde::ui::ServicesPanel *>(&w))
              panel = s;
            for (auto *c = w.get_first_child(); c; c = c->get_next_sibling())
              walk(*c);
          };
          walk(page);
          inde::services::require(panel, "Aba Serviços ausente na publicação");
          panel->signal_ready.emit(
              inde::services::O{{"api_url", "https://comments.inde.invalid"},
                                {"site_origin", site.origin},
                                {"public_key", "public-fixture-sitekey"}});
          inde::application::ProjectService reopened;
          reopened.open(argv[1]);
          inde::publication::Service stored(reopened);
          const auto saved = stored.site(site.id);
          inde::services::require(
              saved.community.api == "https://comments.inde.invalid" &&
                  saved.community.public_key == "public-fixture-sitekey" &&
                  saved.community.comments,
              "Conexão não persistiu no Site");
          const auto report =
              inde::services::O{{"passed", true},
                                {"injected_service_ready_event", true},
                                {"real_project_persistence", true},
                                {"private_credentials_in_project", false},
                                {"real_cloudflare_writes", false}};
          std::ofstream out(argv[2]);
          out << inde::persistence::json::serialize(report);
          result = 0;
        } catch (const std::exception &e) {
          std::cerr << e.what() << '\n';
        }
        gtk_window_set_focus(window.gobj(), nullptr);
        window.hide();
        app->quit();
      });
    });
    app->run(1, argv);
    window.unset_child();
    return result;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

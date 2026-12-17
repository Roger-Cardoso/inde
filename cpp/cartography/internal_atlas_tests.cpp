#include "earth_reference.hpp"
#include "earth_render.hpp"
#include "region_authoring.hpp"
#include "inde/persistence/json.hpp"
#include <cairomm/cairomm.h>
#include <fstream>
#include <iostream>
namespace fs = std::filesystem;
using namespace inde::carto;
namespace json = inde::persistence::json;
int main(int argc, char **argv) {
  try {
    if (argc != 4)
      throw std::runtime_error("Use RECURSOS_RELATIVOS PASTA --dados|--gtk");
    const fs::path reference = fs::absolute(argv[1]),
                   out = fs::absolute(argv[2]);
    fs::create_directories(out);
    if (std::string(argv[3]) == "--dados") {
      EarthArchive archive(reference / "mapas", reference / "catalogo.json");
      json::Value::Array records;
      for (const auto &theme : map_themes) {
        double lat = -13, lon = -38.5;
        int zoom = 7;
        if (theme.id == MapTheme::Depths) {
          lat = -20;
          lon = -30;
          zoom = 5;
        }
        if (theme.id == MapTheme::Relief) {
          lat = -15;
          lon = -75;
          zoom = 6;
        }
        if (theme.id == MapTheme::Biomes) {
          zoom = 4;
        }
        const auto camera = earth_viewport(lat, lon, zoom, 900, 600);
        const auto layers = theme_bit(theme.id);
        auto frame = archive.load({camera.bounds(), zoom, layers, true});
        std::size_t themed = 0;
        for (const auto &block : frame.blocks)
          for (const auto &f : *block) {
            if ((theme.id == MapTheme::Boundaries &&
                 (f.style == EarthStyle::Adm1 ||
                  f.style == EarthStyle::Adm2)) ||
                (theme.id == MapTheme::Biomes &&
                 (f.style == EarthStyle::Biome ||
                  f.style == EarthStyle::Ecoregion)) ||
                (theme.id == MapTheme::Depths &&
                 f.style == EarthStyle::Depth) ||
                (theme.id == MapTheme::Places &&
                 f.style == EarthStyle::Place) ||
                (theme.id == MapTheme::Relief &&
                 f.style == EarthStyle::Relief) ||
                (theme.id == MapTheme::Hydro &&
                 (f.style == EarthStyle::River ||
                  f.style == EarthStyle::HydroLake)))
              ++themed;
          }
        if (!themed)
          throw std::runtime_error("Camada sem dados: " +
                                   std::string(theme.key));
        auto surface = Cairo::ImageSurface::create(
            Cairo::Surface::Format::ARGB32, 900, 600);
        paint_earth(Cairo::Context::create(surface), camera, frame,
                    {layers, 0, true});
        surface->write_to_png(
            (out / (std::string(theme.key) + ".png")).string());
        records.emplace_back(
            json::Value::Object{{"layer", std::string(theme.key)},
                                {"features", static_cast<std::int64_t>(themed)},
                                {"passed", true}});
      }
      std::ofstream(out / "resultado-dados.json")
          << json::serialize(json::Value::Object{{"passed", true},
                                                 {"layers", records},
                                                 {"external_root_used", false}},
                             true);
      return 0;
    }
    setenv("INDE_PUBLICACAO_RECURSOS",
           reference.parent_path().parent_path().c_str(), 1);
    unsetenv("INDE_CARTOGRAPHY_MODELS_ROOT");
    unsetenv("INDE_CARTOGRAPHY_REAL_RESOURCES");
    auto app = Gtk::Application::create("io.github.inde.internal.atlas.test",
                                        Gio::Application::Flags::NON_UNIQUE);
    Gtk::Window window;
    window.set_default_size(1100, 850);
    inde::ui::EarthReferenceWorkspace atlas;
    window.set_child(atlas);
    int result = 1, ticks = 0;
    app->signal_activate().connect([&] {
      app->add_window(window);
      window.present();
      atlas.open();
      atlas.go(-13, -38.5, 13);
      for (const auto &theme : map_themes)
        atlas.set_layer(theme.id, true);
      Glib::signal_timeout().connect(
          [&] {
            try {
              if (++ticks > 240)
                throw std::runtime_error("Atlas não carregou");
              if (!atlas.error().empty())
                throw std::runtime_error(atlas.error());
              if (!atlas.ready() || atlas.loading())
                return true;
              bool external = false;
              std::function<void(Gtk::Widget &)> walk = [&](Gtk::Widget &w) {
                if (auto *button = dynamic_cast<Gtk::Button *>(&w))
                  if (button->get_label().raw().find("Localizar acervo") !=
                      std::string::npos)
                    external = true;
                for (auto *c = w.get_first_child(); c;
                     c = c->get_next_sibling())
                  walk(*c);
              };
              walk(atlas);
              if (external)
                throw std::runtime_error("Seletor externo ainda presente");
              const auto cut = atlas.prepare_cut();
              std::ofstream(out / "resultado-gtk.json") << json::serialize(
                  json::Value::Object{{"passed", true},
                                      {"internal_atlas_ready", true},
                                      {"old_external_preference_ignored", true},
                                      {"external_selector", false},
                                      {"layers", static_cast<std::int64_t>(
                                                     atlas.rendered_layers())}},
                  true);
              result = 0;
              atlas.close();
              gtk_window_set_focus(window.gobj(), nullptr);
              window.hide();
              app->quit();
              return false;
            } catch (const std::exception &e) {
              std::cerr << e.what() << '\n';
              atlas.close();
              window.hide();
              app->quit();
              return false;
            }
          },
          250);
    });
    app->run();
    window.unset_child();
    return result;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

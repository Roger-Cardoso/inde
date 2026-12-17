#include "publication_ui.hpp"
#include <cairomm/cairomm.h>
#include <fstream>
#include <iostream>
namespace fs = std::filesystem;
namespace inde::ui {
struct PublicationPageProbe {
  static void catalog(PublicationPage &p) { p.notebook_.set_current_page(2); }
  static void toggle(PublicationPage &p) {
    for (auto *w = p.catalog_box_.get_first_child(); w;
         w = w->get_next_sibling())
      if (auto *c = dynamic_cast<Gtk::CheckButton *>(w))
        if (c->get_name().raw().starts_with("catalog-comic-") &&
            c->get_active()) {
          c->set_active(false);
          if (p.can_leave() || p.site_.comics.size() != 0 ||
              p.service_.site(p.site_id_).comics.size() != 1)
            throw std::runtime_error("Escolha comic não ficou pendente");
          g_signal_emit_by_name(p.discard_.gobj(), "clicked");
          if (p.site_.comics.size() != 1)
            throw std::runtime_error("Descartar perdeu seleção");
          return;
        }
    throw std::runtime_error("Comic selecionado ausente na UI");
  }
  static void address(PublicationPage &p) {
    p.notebook_.set_current_page(0);
    p.destination_.set_active_id("github");
    p.origin_.set_text("https://biblioteca.example");
    p.repository_.set_text("Autoria/Literature");
    p.base_path_.set_text("/biblioteca");
    g_signal_emit_by_name(p.adjust_path_.gobj(), "clicked");
    if (!p.base_path_.get_text().empty())
      throw std::runtime_error("Ajuste manteve prefixo inválido");
    g_signal_emit_by_name(p.save_site_.gobj(), "clicked");
    if (p.service_.site(p.site_id_).base_path != "" || p.dirty_)
      throw std::runtime_error("Correção do caminho não foi salva");
  }
  static void generate(PublicationPage &p) {
    p.notebook_.set_current_page(2);
    p.prepare(true);
    if (!p.job_ || p.can_leave())
      throw std::runtime_error("Geração não iniciou ou não bloqueou troca");
  }
  static bool done(PublicationPage &p) {
    if (p.job_)
      return false;
    if (!p.preview_button_.get_sensitive())
      throw std::runtime_error(p.status_.get_text());
    return true;
  }
  static fs::path output(PublicationPage &p) { return p.output_; }
};
} // namespace inde::ui
void capture(Gtk::Widget &w, const fs::path &path) {
  auto *snapshot = gtk_snapshot_new();
  auto *paintable = gtk_widget_paintable_new(GTK_WIDGET(w.gobj()));
  gdk_paintable_snapshot(paintable, GDK_SNAPSHOT(snapshot), w.get_width(),
                         w.get_height());
  g_object_unref(paintable);
  auto *node = gtk_snapshot_free_to_node(snapshot);
  if (!node)
    throw std::runtime_error("Captura vazia");
  auto surface = Cairo::ImageSurface::create(Cairo::Surface::Format::ARGB32,
                                             w.get_width(), w.get_height());
  auto c = Cairo::Context::create(surface);
  gsk_render_node_draw(node, c->cobj());
  gsk_render_node_unref(node);
  surface->write_to_png(path.string());
}
int main(int argc, char **argv) {
  if (argc != 3)
    return 2;
  try {
    auto app = Gtk::Application::create("io.github.inde.site.mixed.test",
                                        Gio::Application::Flags::NON_UNIQUE);
    inde::application::ProjectService source;
    source.open(argv[1]);
    inde::publication::Service pub(source);
    Gtk::Window window;
    window.set_default_size(1200, 1000);
    inde::ui::PublicationPage page(pub);
    window.set_child(page);
    int stage = 0, ticks = 0, result = 1;
    const fs::path out = argv[2];
    fs::create_directories(out);
    app->signal_activate().connect([&] {
      app->add_window(window);
      window.present();
      page.refresh();
      Glib::signal_timeout().connect(
          [&] {
            try {
              if (++ticks > 180)
                throw std::runtime_error("Tempo GTK excedido");
              using Probe = inde::ui::PublicationPageProbe;
              if (stage == 0) {
                Probe::catalog(page);
                stage++;
                return true;
              }
              if (stage == 1) {
                capture(window, out / "01-catalogo-misto.png");
                Probe::toggle(page);
                stage++;
                return true;
              }
              if (stage == 2) {
                Probe::address(page);
                stage++;
                return true;
              }
              if (stage == 3) {
                capture(window, out / "02-caminho-corrigido.png");
                Probe::generate(page);
                stage++;
                return true;
              }
              if (!Probe::done(page))
                return true;
              const auto output = Probe::output(page);
              if (!fs::is_regular_file(
                      output / "uma-luz/comic/uma-luz-em-quadros/index.html") ||
                  !fs::is_regular_file(output /
                                       "uma-luz/capitulo-1/index.html"))
                throw std::runtime_error("Site misto não gerado");
              capture(window, out / "03-site-gerado.png");
              std::ofstream(out / "resultado.json")
                  << inde::persistence::json::serialize(
                         inde::publication::O{{"passed", true},
                                              {"draft_and_discard", true},
                                              {"address_adjustment", true},
                                              {"mixed_generation", true},
                                              {"remote_writes", false},
                                              {"output", output.string()}},
                         true);
              result = 0;
              gtk_window_set_focus(window.gobj(), nullptr);
              window.hide();
              app->quit();
              return false;
            } catch (const std::exception &e) {
              std::cerr << e.what() << '\n';
              gtk_window_set_focus(window.gobj(), nullptr);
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

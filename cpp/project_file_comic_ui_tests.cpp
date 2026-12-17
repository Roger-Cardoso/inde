#include "comic_ui.hpp"
#include "inde/project/manifest.hpp"
#include "project_file_task.hpp"
#include <chrono>
#include <future>
#include <iostream>
#include <thread>
using namespace inde;
using namespace project_file;
namespace fs = std::filesystem;
namespace {
ConfirmationResult completed(ConfirmationTask &task) {
  task.wait();
  return task.result();
}
void need(bool value, const char *message) {
  if (!value) throw std::runtime_error(message);
}
template<class F> void rejects(F work, const char *message) {
  bool rejected = false;
  try { work(); } catch (const std::exception &) { rejected = true; }
  need(rejected, message);
}
}
namespace inde::ui {
// A widget/receipt test, not an X11 keyboard/mouse acceptance test.
struct ComicWorkspaceProbe {
  static void load(ComicWorkspace &w, const comic::Book &book) {
    w.book_ = book;
    w.project_id_ = w.publication_.source().current()->manifest().project_id;
    w.panel_index_ = w.element_index_ = 0;
    w.dirty_ = false;
    w.reset_history();
    w.sync_sources();
    w.fill();
  }
  static void edit(ComicWorkspace &w, const std::string &text) {
    w.text_.get_buffer()->set_text(text);
    need(w.dirty_, "Text edit did not produce a comic draft");
  }
  static bool dirty(const ComicWorkspace &w) { return w.dirty_; }
  static const comic::Book &book(const ComicWorkspace &w) { return w.book_; }
};
}
int main() {
  using Probe = ui::ComicWorkspaceProbe;
  const auto root = fs::temp_directory_path() / ("inde-p5-comic-ui-" + project::new_uuid());
  try {
    fs::create_directories(root);
    setenv("XDG_CONFIG_HOME", (root / "profile").c_str(), 1);
    auto app = Gtk::Application::create("io.github.inde.tests.ComicReceipt", Gio::Application::Flags::NON_UNIQUE);
    need(app->register_application(), "Cannot initialize the GTK test application");
    application::ProjectService source;
    source.create(root / "synthetic.inde", "Comic widget receipt");
    const auto work = source.start_work("Obra fictícia", "", "Universo fictício");
    publication::Service publication(source);
    comic::Service comics(publication);
    auto book = comics.save(comic::example(work.id), 0);
    ui::ComicWorkspace widget(publication);
    Probe::load(widget, book);
    need(!widget.prepare_project_save(), "An unchanged comic requested another save");

    Probe::edit(widget, "Rascunho que será cancelado");
    {
      auto request = widget.prepare_project_save();
      need(!widget.ready_for_project_save() && !widget.can_switch() && !widget.can_leave(),
           "A pending receipt permitted a project transition");
      rejects([&] { widget.prepare_project_save(); }, "Duplicate preparation accepted");
      rejects([&] { widget.reset(); }, "Reset discarded a pending draft");
      rejects([&] { widget.save_changes(); }, "Synchronous save raced the worker");
      std::promise<void> entered, released;
      auto arrival = entered.get_future(); auto release = released.get_future();
      ConfirmationTask task([&](auto &control) {
        control.checkpoint(OperationPhase::Comic); request(); return 0;
      }, [&](auto phase, auto &) {
        if (phase == OperationPhase::Comic) {
          entered.set_value();
          need(release.wait_for(std::chrono::seconds(5)) == std::future_status::ready, "Test gate expired");
        }
      });
      need(arrival.wait_for(std::chrono::seconds(5)) == std::future_status::ready, "Comic worker did not start");
      need(task.cancel(), "Preparation cancellation refused"); released.set_value();
      need(completed(task).cancelled, "Native preparation cancellation was lost");
      widget.finish_project_save();
      need(Probe::dirty(widget) && widget.ready_for_project_save() &&
           Probe::book(widget).revision == book.revision, "Cancelled receipt discarded the draft");
    }

    // Keep an actual SQLite write reservation while GTK's main context runs.
    {
      persistence::SqliteDatabase db(comics.database_path());
      persistence::SqliteTransaction lock(db);
      auto request = widget.prepare_project_save();
      std::promise<void> entered; auto arrival = entered.get_future();
      ConfirmationTask task([&](auto &control) {
        control.checkpoint(OperationPhase::Comic); request(); return 0;
      }, [&](auto phase, auto &) {
        if (phase == OperationPhase::Comic) entered.set_value();
      });
      need(arrival.wait_for(std::chrono::seconds(5)) == std::future_status::ready, "Comic worker did not enter SQLite");
      int ticks = 0;
      auto heartbeat = Glib::signal_timeout().connect([&] { ++ticks; return true; }, 5);
      const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(2);
      auto context = Glib::MainContext::get_default();
      while (ticks < 5 && std::chrono::steady_clock::now() < end) {
        context->iteration(false);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
      }
      heartbeat.disconnect();
      const bool responsive = ticks >= 5 && !task.ready();
      lock.rollback();
      const auto result = completed(task);
      need(responsive, "GTK main context did not respond during SQLite wait");
      need(!result.error, "Comic worker failed after releasing SQLite");
      widget.finish_project_save();
      book = comics.book(book.id);
      need(!Probe::dirty(widget) && Probe::book(widget).revision == book.revision &&
           widget.can_leave() && !widget.prepare_project_save(), "Successful receipt was not adopted exactly once");
    }

    Probe::edit(widget, "Comic privado antes do cancelamento do arquivo");
    {
      auto request = widget.prepare_project_save();
      std::promise<void> entered, released;
      auto arrival = entered.get_future(); auto release = released.get_future();
      ConfirmationTask task([&](auto &control) {
        control.checkpoint(OperationPhase::Comic); request();
        control.checkpoint(OperationPhase::Objects); return 0;
      }, [&](auto phase, auto &) {
        if (phase == OperationPhase::Objects) {
          entered.set_value();
          need(release.wait_for(std::chrono::seconds(5)) == std::future_status::ready, "Test gate expired");
        }
      });
      need(arrival.wait_for(std::chrono::seconds(5)) == std::future_status::ready, "Native COMMIT did not complete");
      need(task.cancel(), "File cancellation after native COMMIT refused"); released.set_value();
      need(completed(task).cancelled, "File cancellation was lost");
      widget.finish_project_save();
      need(!Probe::dirty(widget) && !widget.prepare_project_save() &&
           Probe::book(widget).revision == book.revision + 1, "Outer cancellation lost a committed native receipt");
      book = comics.book(book.id);
    }

    Probe::edit(widget, "Rascunho preservado no conflito");
    {
      auto request = widget.prepare_project_save();
      auto changed = book; changed.title = "Edição concorrente";
      changed = comics.save(changed, changed.revision);
      ConfirmationTask task([&](auto &control) {
        control.checkpoint(OperationPhase::Comic); request(); return 0;
      });
      need(bool(completed(task).error), "Concurrent comic revision was overwritten");
      widget.finish_project_save();
      need(Probe::dirty(widget) && widget.ready_for_project_save() &&
           Probe::book(widget).panels.front().elements.front().text == "Rascunho preservado no conflito",
           "A failed native receipt discarded its GTK draft");
      need(comics.book(book.id).title == changed.title, "Failed receipt changed concurrent state");
    }
    // The widget is never presented and does not manipulate the user's windows.
    std::cout << "P5-D4 GTK widget: draft capture, exclusive receipt, responsive context, "
                 "cancel before/after native COMMIT, failure and no-op retry OK\n";
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << "\nPreserved synthetic root: " << root << '\n';
    return 1;
  }
}

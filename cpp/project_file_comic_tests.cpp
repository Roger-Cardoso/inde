#include "comic_service.hpp"
#include "inde/project/manifest.hpp"
#include "project_file_session.hpp"
#include "project_file_task.hpp"
#include "project_file_transport.hpp"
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
comic::Book read_book(const fs::path &folder, const std::string &id) {
  application::ProjectService source;
  source.open(folder);
  publication::Service publication(source);
  return comic::Service(publication).book(id);
}
std::function<comic::Book()> prepare(const fs::path &folder,
                                    const std::string &id, const std::string &text) {
  application::ProjectService source;
  source.open(folder);
  publication::Service publication(source);
  comic::Service comics(publication);
  auto book = comics.book(id);
  book.panels.front().elements.front().text = text;
  return comics.prepare_save(book, book.revision);
  // All three owners are destroyed before the returned work is executed.
}
struct Gate {
  std::promise<void> entered, released;
  std::future<void> arrival{entered.get_future()};
  std::shared_future<void> release{released.get_future().share()};
  void wait() {
    need(arrival.wait_for(std::chrono::seconds(5)) == std::future_status::ready,
         "Worker did not reach the requested boundary");
  }
};
}
int main() {
  const auto root = fs::temp_directory_path() / ("inde-p5-comic-" + project::new_uuid());
  try {
    fs::create_directories(root);
    setenv("XDG_CONFIG_HOME", (root / "profile").c_str(), 1);
    // First comic/database creation also survives destruction of UI owners.
    std::function<comic::Book()> first_save;
    {
      application::ProjectService source;
      source.create(root / "fresh.inde", "First detached comic");
      const auto work = source.start_work("Outra obra", "", "Outro universo");
      publication::Service publication(source);
      comic::Service comics(publication);
      first_save = comics.prepare_save(comic::example(work.id), 0);
      need(!fs::exists(comics.database_path()), "Capturing a comic request created a database");
    }
    const auto created = std::async(std::launch::async, std::move(first_save)).get();
    need(created.revision == 1 && read_book(root / "fresh.inde", created.id).id == created.id,
         "First detached comic save lost identity or revision");
    comic::Book original;
    {
      application::ProjectService source;
      source.create(root / "source.inde", "Synthetic comic preparation");
      const auto work = source.start_work("A passagem", "", "Universo fictício");
      publication::Service publication(source);
      comic::Service comics(publication);
      original = comics.save(comic::example(work.id), 0);
      source.save();
    }
    const auto file = root / "Projeto.inde";
    pack_directory(root / "source.inde", file, TransportProfile::Blocks);
    auto session = FileSession::open(file, root / "state");
    const auto initial = session->baseline().sequence;
    const auto working = session->working();

    // Cancellation before the native transaction leaves both stores unchanged.
    {
      auto request = prepare(working, original.id, "Cancelado antes do comic");
      Gate gate;
      ConfirmationTask task([&](auto &control) {
        control.checkpoint(OperationPhase::Comic);
        request();
        control.check();
        return session->save("Not reached", &control).sequence;
      }, [&](auto phase, auto &) {
        if (phase == OperationPhase::Comic) {
          gate.entered.set_value();
          need(gate.release.wait_for(std::chrono::seconds(5)) == std::future_status::ready, "Test gate expired");
        }
      });
      gate.wait();
      need(task.cancel(), "Cancellation before comic refused");
      gate.released.set_value();
      const auto result = completed(task);
      need(result.cancelled && !result.error, "Cancellation was not reported");
      need(read_book(working, original.id).revision == original.revision,
           "Cancellation before work wrote the comic");
    }

    // Native COMMIT may precede cancellation of the outer project file.
    auto receipt = std::make_shared<std::optional<comic::Book>>();
    {
      auto request = prepare(working, original.id, "Comic confirmado antes do arquivo");
      Gate gate;
      ConfirmationTask task([&](auto &control) {
        control.checkpoint(OperationPhase::Comic);
        *receipt = request();
        control.check();
        control.checkpoint(OperationPhase::Objects);
        return session->save("Not reached", &control).sequence;
      }, [&](auto phase, auto &) {
        if (phase == OperationPhase::Objects) {
          gate.entered.set_value();
          need(gate.release.wait_for(std::chrono::seconds(5)) == std::future_status::ready, "Test gate expired");
        }
      });
      gate.wait();
      need(task.cancel(), "Cancellation after native commit refused");
      gate.released.set_value();
      need(completed(task).cancelled, "Outer cancellation was not reported");
      need(receipt->has_value() && (*receipt)->revision == original.revision + 1,
           "Native receipt was lost after outer cancellation");
      need(session->baseline().sequence == initial, "Cancellation published the file");
    }
    {
      ConfirmationTask retry([&](auto &control) {
        return session->save("Confirmar comic preservado", &control).sequence;
      });
      const auto result = completed(retry);
      need(!result.error && result.sequence == initial + 1,
           "Retry did not capture the preserved private comic");
      need(read_book(working, original.id).revision == original.revision + 1,
           "Retry rewrote the native comic revision");
    }

    // Revisions and project identity are checked by the same owning service.
    {
      auto stale = prepare(working, original.id, "Rascunho desatualizado");
      auto current = prepare(working, original.id, "Edição concorrente");
      const auto saved = current();
      const auto before = session->baseline().sequence;
      ConfirmationTask task([&](auto &control) {
        control.checkpoint(OperationPhase::Comic);
        stale();
        return session->save("Not reached", &control).sequence;
      });
      const auto result = completed(task);
      need(bool(result.error) && !result.cancelled && task.phase() == OperationPhase::Comic,
           "A stale comic was accepted or classified as a file publication failure");
      need(read_book(working, original.id).revision == saved.revision &&
           session->baseline().sequence == before, "Conflict changed saved state");
    }

    // A real SQLite write reservation waits in the worker, never its caller.
    {
      auto request = prepare(working, original.id, "Depois da reserva SQLite");
      persistence::SqliteDatabase db(working / "data/comics.sqlite3");
      persistence::SqliteTransaction lock(db);
      std::promise<void> entered;
      auto arrival = entered.get_future();
      ConfirmationTask task([&](auto &control) {
        control.checkpoint(OperationPhase::Comic);
        *receipt = request();
        control.check();
        return session->save("Comic depois da reserva", &control).sequence;
      }, [&](auto phase, auto &) {
        if (phase == OperationPhase::Comic) entered.set_value();
      });
      need(arrival.wait_for(std::chrono::seconds(2)) == std::future_status::ready,
           "Worker did not start comic preparation");
      std::this_thread::sleep_for(std::chrono::milliseconds(80));
      need(!task.ready(), "SQLite reservation was not exercised");
      lock.rollback();
      need(!completed(task).error, "Worker failed after releasing SQLite reservation");
    }
    const auto expected_book = read_book(working, original.id);
    session->finish();
    session.reset();
    {
      auto store = Store::open(file);
      unpack_directory(store, store.head().sequence, root / "reopened.inde");
      const auto reopened = read_book(root / "reopened.inde", original.id);
      need(reopened.panels.front().elements.front().text == "Depois da reserva SQLite",
           "Outer project file did not preserve the comic");
      need(persistence::json::serialize(comic::encode(reopened), false) ==
               persistence::json::serialize(comic::encode(expected_book), false),
           "Reopening changed comic identities, resources, layout or metadata");
      store.verify();
    }
    fs::remove_all(root);
    std::cout << "P5-D4: detached comic owner, cancellation before/after native COMMIT, "
                 "retry, revision conflict, SQLite wait and exact file reopen OK\n";
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << "\nPreserved synthetic root: " << root << '\n';
    return 1;
  }
}

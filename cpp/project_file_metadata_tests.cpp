#include "project_file_metadata.hpp"
#include "project_file_session.hpp"
#include "project_file_task.hpp"
#include "project_file_transport.hpp"
#include "inde/application/project_service.hpp"
#include "inde/persistence/project_repository.hpp"
#include "inde/persistence/sqlite_database.hpp"
#include "inde/persistence/schema_migrator.hpp"
#include <atomic>
#include <chrono>
#include <fcntl.h>
#include <fstream>
#include <future>
#include <iostream>
#include <sys/file.h>
#include <thread>
#include <unistd.h>
using namespace inde;
using namespace project_file;
namespace fs = std::filesystem;
namespace {
int checks{};
void need(bool value, const char *message) {
  if (!value) throw std::runtime_error(message);
  ++checks;
}
template<class F> void rejects(F work, const char *message) {
  bool rejected = false;
  try { work(); } catch (const std::exception &) { rejected = true; }
  need(rejected, message);
}
std::string bytes(const fs::path &path) {
  std::ifstream input(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(input), {}};
}
ConfirmationResult completed(ConfirmationTask &task) {
  task.wait();
  return task.result();
}
struct Gate {
  std::promise<void> entered, released;
  std::future<void> arrival{entered.get_future()};
  std::shared_future<void> release{released.get_future().share()};
  void hold() {
    entered.set_value();
    if (release.wait_for(std::chrono::seconds(5)) != std::future_status::ready)
      throw std::runtime_error("Test observation gate expired");
  }
  void wait() {
    need(arrival.wait_for(std::chrono::seconds(5)) == std::future_status::ready,
         "Worker did not reach metadata boundary");
  }
};
struct Fixture {
  fs::path root, file;
  std::unique_ptr<FileSession> session;
  application::ProjectService owner;
  explicit Fixture(const fs::path &path) : root(path), file(path / "Project.inde") {
    fs::create_directories(root);
    {
      application::ProjectService builder;
      builder.create(root / "seed.inde", "Manifesto sintético");
      builder.save();
    }
    // Seed a deliberately old, coherent timestamp without delaying tests.
    auto seed = persistence::ProjectRepository{}.open(root / "seed.inde");
    seed.manifest().created_at = "2001-01-01T00:00:00Z";
    seed.manifest().updated_at = "2001-01-01T00:00:00Z";
    { std::ofstream output(seed.path() / "manifest.json"); output << seed.manifest().to_json(); }
    {
      persistence::SqliteDatabase db(seed.path() / "data/project.sqlite3");
      db.execute("UPDATE projects SET created_at='2001-01-01T00:00:00Z', updated_at='2001-01-01T00:00:00Z'");
    }
    pack_directory(seed.path(), file, TransportProfile::Blocks);
    session = FileSession::open(file, root / "state");
    owner.set_recent_location(file);
    owner.open(session->working());
  }
  std::string group() const {
    return ui::project_preference_group(owner.current()->manifest().project_id);
  }
  project::Manifest disk() const {
    return persistence::ProjectRepository{}.open(session->working()).manifest();
  }
  std::string database_stamp() const {
    persistence::SqliteDatabase db(session->working() / "data/project.sqlite3");
    return db.query_text("SELECT updated_at FROM projects");
  }
  void adopt(const MetadataPreparation &request) {
    if (request.receipt->project) owner.finish_save(*request.receipt->project);
  }
};
}
int main() {
  const auto root = fs::temp_directory_path() / ("inde-p5-metadata-" + project::new_uuid());
  try {
    fs::create_directories(root);
    const auto config = root / "config";
    setenv("XDG_CONFIG_HOME", config.c_str(), 1);
    const auto preferences = config / "inde/interface.ini";
    const auto lock_path = config / "inde/interface.ini.lock";

    // Requests own all values after both the caller's map and service disappear.
    {
      Fixture f(root / "detached");
      const auto expected = f.disk();
      const auto working = f.session->working();
      const auto group = f.group();
      need(ui::set_ui_preferences("unrelated", {{"unknown", "preservar"}}), "Cannot seed unrelated preferences");
      need(ui::set_ui_preferences(group, {{"extra", "conservar"}}), "Cannot seed an unknown project key");
      ui::UiPreferences values{{"workspace", "comic"}, {"context-v1", "captured-value"}};
      auto request = prepare_metadata(f.owner, group, values, true);
      values["workspace"] = "alterado-depois";
      f.owner.close();
      ConfirmationTask task([&](auto &control) { request.work(control); return 0; });
      need(!completed(task).error, "Detached metadata work failed");
      need(request.receipt->preferences_saved && request.receipt->project->persisted.has_value(), "Metadata receipts missing");
      const auto stored = persistence::ProjectRepository{}.open(working).manifest();
      need(stored.updated_at != expected.updated_at && f.database_stamp() == stored.updated_at,
           "Manifest JSON and SQLite did not receive the same stamp");
      need(ui::ui_preference(group, "workspace") == "comic" &&
           ui::ui_preference(group, "context-v1") == "captured-value", "Captured preference values were borrowed");
      need(ui::ui_preference(group, "extra") == "conservar" &&
           ui::ui_preference("unrelated", "unknown") == "preservar", "Metadata write removed unrelated preferences");
      const auto recents = persistence::RecentProjectsStore{}.load();
      need(!recents.empty() && recents.front() == f.file, "Recents points to a private workspace instead of the chosen file");
    }

    {
      Fixture f(root / "cancel-before");
      const auto original_file = bytes(f.file), original_manifest = f.disk().to_json();
      const auto group = f.group();
      auto request = prepare_metadata(f.owner, group, {{"workspace", "writing"}}, true);
      Gate gate;
      ConfirmationTask task([&](auto &control) {
        request.work(control);
        return f.session->save("Not reached", &control).sequence;
      }, [&](auto phase, auto &) { if (phase == OperationPhase::Metadata) gate.hold(); });
      gate.wait(); need(task.cancel(), "Metadata cancellation was refused"); gate.released.set_value();
      need(completed(task).cancelled, "Metadata cancellation was not reported");
      f.adopt(request);
      need(!request.receipt->preferences_attempted && !request.receipt->project->persisted,
           "Cancellation before work produced a durable receipt");
      need(f.disk().to_json() == original_manifest && bytes(f.file) == original_file &&
           ui::ui_preference(group, "workspace").empty(), "Cancellation before work changed saved data");
    }

    {
      Fixture f(root / "cancel-after");
      const auto original_file = bytes(f.file);
      const auto old = f.owner.current()->manifest().to_json();
      auto request = prepare_metadata(f.owner, f.group(), {{"workspace", "comic"}}, true);
      Gate gate;
      ConfirmationTask task([&](auto &control) {
        request.work(control);
        control.checkpoint(OperationPhase::Objects);
        return f.session->save("Not reached", &control).sequence;
      }, [&](auto phase, auto &) { if (phase == OperationPhase::Objects) gate.hold(); });
      gate.wait(); need(task.cancel(), "File cancellation after metadata was refused"); gate.released.set_value();
      need(completed(task).cancelled, "File cancellation after metadata was lost");
      need(f.owner.current()->manifest().to_json() == old, "Worker mutated the live service");
      f.adopt(request);
      need(f.owner.current()->manifest().to_json() == f.disk().to_json() &&
           f.disk().to_json() != old && bytes(f.file) == original_file,
           "Private metadata receipt was not adopted after file cancellation");
      const auto before_repeat = bytes(f.session->working() / "manifest.json");
      f.adopt(request);
      need(bytes(f.session->working() / "manifest.json") == before_repeat, "Collecting a receipt again wrote the manifest");
      ConfirmationTask retry([&](auto &control) { return f.session->save("Metadata retry", &control).sequence; });
      need(!completed(retry).error, "Retry failed to publish private metadata");
      f.session->finish();
      f.owner.close(); f.session.reset();
      auto saved = Store::open(f.file);
      unpack_directory(saved, saved.head().sequence, f.root / "reopened.inde");
      const auto manifest = persistence::ProjectRepository{}.open(f.root / "reopened.inde").manifest();
      persistence::SqliteDatabase db(f.root / "reopened.inde/data/project.sqlite3");
      need(db.query_text("SELECT updated_at FROM projects") == manifest.updated_at &&
           persistence::SchemaMigrator{}.current_version(db) == 37 &&
           db.query_integer("PRAGMA user_version") == 0, "Reopened metadata is inconsistent or schema changed");
    }

    // Force the real boundary between manifest.json and the SQLite receipt.
    {
      Fixture f(root / "partial-failure");
      const auto old = f.disk();
      const auto original_file = bytes(f.file);
      auto request = prepare_metadata(f.owner, f.group(), {}, true);
      persistence::SqliteDatabase db(f.session->working() / "data/project.sqlite3");
      persistence::SqliteTransaction reservation(db);
      ConfirmationTask task([&](auto &control) {
        request.work(control);
        return f.session->save("Not reached", &control).sequence;
      });
      const auto result = completed(task); // SQLite's bounded busy timeout expires.
      need(bool(result.error) && !result.cancelled && task.phase() == OperationPhase::Metadata,
           "Native metadata failure was not classified as preparation");
      need(request.receipt->project->persisted.has_value() && f.disk().updated_at != old.updated_at &&
           db.query_text("SELECT updated_at FROM projects") == old.updated_at,
           "Partial JSON/SQLite boundary was not exercised");
      f.adopt(request);
      need(f.owner.current()->manifest().to_json() == f.disk().to_json() && bytes(f.file) == original_file,
           "Partial native receipt lost its manifest or published the outer file");
      reservation.rollback();
      auto retry = prepare_metadata(f.owner, f.group(), {}, true);
      ConfirmationTask retry_task([&](auto &control) {
        retry.work(control);
        return f.session->save("Complete metadata retry", &control).sequence;
      });
      need(!completed(retry_task).error, "Retry did not repair the incomplete native metadata save");
      f.adopt(retry);
      need(f.database_stamp() == f.disk().updated_at, "Retry left JSON/SQLite stamps different");
    }

    {
      Fixture f(root / "preferences-locked");
      need(ui::set_ui_preferences(f.group(), {{"workspace", "old"}}), "Cannot seed a locked preference");
      const int lock = open(lock_path.c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0600);
      need(lock >= 0 && flock(lock, LOCK_EX | LOCK_NB) == 0, "Cannot reserve preference lock");
      auto request = prepare_metadata(f.owner, f.group(), {{"workspace", "new"}}, true);
      ConfirmationTask task([&](auto &control) {
        request.work(control);
        return f.session->save("Content despite preference lock", &control).sequence;
      });
      const auto result = completed(task);
      flock(lock, LOCK_UN); close(lock);
      need(!result.error && request.receipt->preferences_attempted && !request.receipt->preferences_saved,
           "An auxiliary preference failure blocked authoring save or lost its warning");
      f.adopt(request);
      need(ui::ui_preference(f.group(), "workspace") == "old" &&
           f.database_stamp() == f.disk().updated_at, "Preference lock changed existing values or native metadata");
    }

    {
      Fixture f(root / "context-only");
      const auto original_file = bytes(f.file), original_manifest = f.disk().to_json();
      auto request = prepare_metadata(f.owner, f.group(), {{"workspace", "planning"}}, false);
      ConfirmationTask task([&](auto &control) {
        request.work(control);
        return f.session->save("No native stamp", &control).sequence;
      });
      need(!completed(task).error && !request.receipt->project,
           "A non-stamping operation requested native metadata persistence");
      need(bytes(f.file) == original_file && f.disk().to_json() == original_manifest &&
           ui::ui_preference(f.group(), "workspace") == "planning", "Context-only preparation rewrote the project");
      auto request2 = f.owner.prepare_save();
      std::async(std::launch::async, request2.work).get();
      rejects(request2.work, "A captured native save request executed twice");
      auto damaged = *request2.receipt;
      damaged.persisted->project_id = project::new_uuid();
      rejects([&] { f.owner.finish_save(damaged); }, "Receipt with a different saved identity was adopted");
      const auto before = f.owner.current()->manifest().to_json();
      f.owner.open(f.root / "seed.inde"); // Same UUID, different native folder.
      need(f.owner.current()->manifest().project_id == request2.receipt->expected.project_id,
           "Same-identity copy fixture lost its project identity");
      rejects([&] { f.owner.finish_save(*request2.receipt); },
              "Receipt was adopted into a different path with the same project identity");
      Fixture other(root / "other-owner");
      f.owner.open(other.session->working());
      const auto other_manifest = f.owner.current()->manifest().to_json();
      rejects([&] { f.owner.finish_save(*request2.receipt); }, "Receipt was adopted into another current project");
      need(f.owner.current()->manifest().to_json() == other_manifest && before != other_manifest,
           "Refused receipt changed the active project");
    }

    // Read/write the same preference file from distinct threads. Unknown keys
    // survive each complete-file replacement; no shared parser state is used.
    {
      std::atomic<bool> done{}, valid{true};
      std::thread writer([&] {
        for (int i = 0; i < 30; ++i)
          if (!ui::set_ui_preferences("threaded", {{"value", std::to_string(i)}})) valid = false;
        done = true;
      });
      while (!done.load()) {
        const auto value = ui::ui_preference("unrelated", "unknown");
        if (value != "preservar") valid = false;
      }
      writer.join();
      need(valid.load() && ui::ui_preference("threaded", "value") == "29",
           "Concurrent preference access lost complete values or unrelated keys");
    }
    const auto broken = std::string("This preference file is deliberately malformed\n");
    { std::ofstream output(preferences); output << broken; }
    {
      application::ProjectService empty;
      auto request = prepare_metadata(empty, "malformed", {{"workspace", "writing"}}, false);
      ConfirmationTask task([&](auto &control) { request.work(control); return 0; });
      need(!completed(task).error && !request.receipt->preferences_saved && bytes(preferences) == broken,
           "An unreadable preference file was replaced or made the operation fatal");
    }
    fs::remove_all(root);
    std::cout << "P5-D5: " << checks << " native metadata checks passed\n";
    return 0;
  } catch (const std::exception &error) {
    std::cerr << error.what() << "\nPreserved synthetic root: " << root << '\n';
    return 1;
  }
}

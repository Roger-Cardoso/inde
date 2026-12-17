#include "project_file_open.hpp"
#include "project_file_task.hpp"
#include "project_file_transport.hpp"
#include "inde/application/project_service.hpp"
#include "inde/persistence/recent_projects_store.hpp"
#include "inde/persistence/schema_migrator.hpp"
#include "inde/persistence/sqlite_database.hpp"
#include <chrono>
#include <fstream>
#include <future>
#include <iostream>
#include <type_traits>
#include <unistd.h>
using namespace inde;
using namespace project_file;
using application::PreparedProjectOpen;
using application::ProjectService;
namespace fs = std::filesystem;
namespace {
int checks{};
void need(bool yes, const char *message) {
  if (!yes) throw std::runtime_error(message);
  ++checks;
}
template<class F> void rejects(F work, const char *message) {
  bool rejected = false;
  try { work(); } catch (const std::exception &) { rejected = true; }
  need(rejected, message);
}
ConfirmationResult completed(ConfirmationTask &task) { task.wait(); return task.result(); }
void success(ConfirmationTask &task) {
  const auto result = completed(task);
  if (result.error) std::rethrow_exception(result.error);
  need(!result.cancelled, "Unexpected cancellation");
}
std::string bytes(const fs::path &path) {
  std::ifstream input(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(input), {}};
}
struct Gate {
  std::promise<void> entered, released;
  std::future<void> arrival{entered.get_future()};
  std::shared_future<void> release{released.get_future().share()};
  void hold() {
    entered.set_value();
    if (release.wait_for(std::chrono::seconds(10)) != std::future_status::ready)
      throw std::runtime_error("Native preparation gate expired");
  }
  void wait() {
    need(arrival.wait_for(std::chrono::seconds(10)) == std::future_status::ready,
         "Worker did not reach native preparation");
  }
};
struct Fixture {
  fs::path root, seed, file;
  std::string work, parent, child, document, owner;
  std::unique_ptr<FileSession> session;
  explicit Fixture(const fs::path &path) : root(path), seed(path / "seed.inde"), file(path / "Project.inde") {
    fs::create_directories(root);
    ProjectService builder;
    builder.create(seed, "Abertura nativa sintética");
    owner = builder.current()->manifest().project_id;
    work = builder.start_work("Obra preparada", {}, "Universo sintético").id;
    parent = builder.create_structural_node(work, std::nullopt,
        project::StructuralNodeType::Volume, "Volume").id;
    child = builder.create_structural_node(work, parent,
        project::StructuralNodeType::Chapter, "Capítulo").id;
    auto doc = builder.writing().create_document("Documento preparado");
    document = doc.id;
    doc.content = "Conteúdo conservado na preparação.";
    doc = builder.writing().update_document(doc);
    builder.save(); builder.close();
    pack_directory(seed, file, TransportProfile::Blocks);
    session = FileSession::open(file, root / "state");
  }
  void cycle(const fs::path &working, bool invalid) const {
    persistence::SqliteDatabase db(working / "data/project.sqlite3");
    auto update = db.prepare("UPDATE editorial_nodes SET parent_id=? WHERE id=?");
    if (invalid) update.bind(1, child); else update.bind_null(1);
    update.bind(2, parent); update.run();
    need(db.query_integer("SELECT count(*) FROM pragma_foreign_key_check") == 0,
         "Cycle fixture violates a foreign key rather than the native tree contract");
  }
  PreparedProjectOpen prepare() {
    std::optional<PreparedProjectOpen> result;
    ConfirmationTask task([&](auto &control) {
      result.emplace(prepare_file_domain(*session, control)); return 0;
    });
    success(task);
    return std::move(result.value());
  }
};
std::size_t private_areas(const Fixture &f) {
  std::size_t count{};
  for (const auto &entry : fs::recursive_directory_iterator(f.root / "state"))
    if (entry.is_directory() && entry.path().filename().string().starts_with("work-")) ++count;
  return count;
}
}
int main() {
  static_assert(!std::is_copy_constructible_v<PreparedProjectOpen>);
  static_assert(!std::is_copy_assignable_v<PreparedProjectOpen>);
  static_assert(std::is_nothrow_move_constructible_v<PreparedProjectOpen>);
  const auto root = fs::temp_directory_path() / ("inde-p5-open-" + project::new_uuid());
  try {
    fs::create_directories(root);
    const auto config = root / "config";
    setenv("XDG_CONFIG_HOME", config.c_str(), 1);
    Fixture old(root / "former");
    ProjectService receiver;
    receiver.open(old.session->working());
    const auto old_id = receiver.current()->manifest().project_id;
    {
      Fixture f(root / "detached");
      auto prepared = f.prepare(); // The local loading service is already gone.
      need(receiver.current()->manifest().project_id == old_id &&
           receiver.catalog().works.front().id == old.work,
           "Preparing a candidate changed the active service");
      need(prepared.project().manifest().project_id == f.owner &&
           prepared.project().path() == f.session->working(), "Preparation lost its value binding");
      auto moved = std::move(prepared);
      rejects([&] { (void)prepared.project(); }, "A moved-from preparation remained readable");
      const auto preferences = persistence::RecentProjectsStore::default_path();
      const auto profile_before = bytes(preferences);
      const auto working = f.session->working(), hidden = f.root / "temporarily-away.inde";
      fs::rename(working, hidden);
      application::PlanningContext context; context.search = "Old filter";
      receiver.set_planning_context(context);
      // Repositories cannot open the original path. Adoption must be pure.
      receiver.adopt_open(std::move(moved));
      need(receiver.current()->path() == working && receiver.catalog().works.front().id == f.work,
           "Adoption reopened storage or lost the detached catalog");
      need(receiver.planning_context().search.empty() && bytes(preferences) == profile_before,
           "Adoption persisted preferences or retained the former planning context");
      rejects([&] { receiver.adopt_open(std::move(moved)); }, "A preparation was consumed twice");
      need(receiver.current()->manifest().project_id == f.owner, "Repeated adoption changed the receiver");
      fs::rename(hidden, working);
      need(receiver.structural_nodes_for_work(f.work).size() == 2,
           "Adoption lost the detached native structure");
      need(receiver.writing().document(f.document)->content == "Conteúdo conservado na preparação.",
           "An owning service reference still targets the discarded loader");
      const auto extra = receiver.writing().create_document("Depois da adoção").id;
      const auto extra_work = receiver.start_work("Outra obra", {}, "Outro universo").id;
      need(receiver.writing().document(extra).has_value() && receiver.catalog().works.back().id == extra_work,
           "Native service members do not share the receiving session after adoption");
      receiver.save();
      const auto recents = persistence::RecentProjectsStore{}.load();
      need(!recents.empty() && recents.front() == f.file,
           "Adopted service saved a private path in Recents");
      persistence::SqliteDatabase db(working / "data/project.sqlite3");
      need(persistence::SchemaMigrator{}.current_version(db) == 37 && db.query_integer("PRAGMA user_version") == 0,
           "Native opening changed the canonical schema contract");
    }
    receiver.open(old.session->working());
    {
      Fixture f(root / "invalid");
      f.cycle(f.session->working(), true);
      const auto outer = bytes(f.file);
      std::optional<PreparedProjectOpen> prepared;
      ConfirmationTask task([&](auto &control) {
        prepared.emplace(prepare_file_domain(*f.session, control)); return 0;
      });
      const auto result = completed(task);
      need(bool(result.error) && !result.cancelled && !prepared && task.phase() == OperationPhase::LoadingProject,
           "Invalid native structure passed preparation or lost its error phase");
      need(receiver.current()->manifest().project_id == old_id && bytes(f.file) == outer &&
           fs::exists(f.session->working()), "Failed opening replaced the former service or lost the recovery area");
    }
    {
      Fixture f(root / "reserved");
      persistence::SqliteDatabase db(f.session->working() / "data/project.sqlite3");
      persistence::SqliteTransaction reservation(db);
      std::optional<PreparedProjectOpen> prepared;
      ConfirmationTask task([&](auto &control) {
        prepared.emplace(prepare_file_domain(*f.session, control)); return 0;
      });
      const auto result = completed(task); // Exercise the real bounded SQLite busy timeout.
      need(bool(result.error) && !prepared && receiver.current()->manifest().project_id == old_id,
           "SQLite loading failure affected the former service");
      reservation.rollback();
      auto retry = f.prepare();
      need(retry.project().manifest().project_id == f.owner, "Retry after a SQLite reservation failed");
    }
    {
      Fixture f(root / "bindings");
      auto prepared = f.prepare();
      const auto copy_path = f.root / "Copy.inde";
      f.session->copy_to(copy_path);
      auto copy = FileSession::open(copy_path, f.root / "copy-state");
      need(copy->baseline().project_id == f.owner, "Copy no longer shares project identity");
      rejects([&] { validate_file_domain(*copy, prepared); }, "A same-UUID copy accepted another private workspace");
      rejects([&] { validate_file_domain(*old.session, prepared); }, "A different project accepted the prepared domain");
      validate_file_domain(*f.session, prepared);
      need(prepared.project().manifest().project_id == f.owner, "Failed value validation consumed the preparation");
      copy->finish();
    }
    {
      Fixture f(root / "open-boundary");
      f.session->finish(); f.session.reset();
      Gate gate;
      std::optional<PreparedProjectOpen> prepared;
      ConfirmationTask task([&](auto &control) {
        f.session = FileSession::open(f.file, f.root / "state", RecoveryChoice::Ask, &control);
        prepared.emplace(prepare_file_domain(*f.session, control)); return 0;
      }, [&](auto phase, auto &) { if (phase == OperationPhase::LoadingProject) gate.hold(); });
      gate.wait();
      need(!task.cancellable() && !task.cancel(), "Native loading reopened cancellation after workspace publication");
      need(receiver.current()->manifest().project_id == old_id, "Background file opening touched the former service");
      gate.released.set_value(); success(task);
      need(prepared.has_value(), "Opening did not return the prepared native session");
    }
    {
      Fixture f(root / "restore");
      auto initial = f.prepare(); receiver.adopt_open(std::move(initial));
      const auto good = f.session->save("Native initial state");
      f.cycle(f.session->working(), true);
      const auto bad = f.session->save("Transport-valid native cycle");
      f.cycle(f.session->working(), false);
      receiver.start_work("Obra posterior", {}, "Universo posterior"); receiver.save();
      const auto latest = f.session->save("Later valid native state");
      const auto working = f.session->working();
      const auto history_size = f.session->history().size();
      const auto outer = bytes(f.file);
      const auto areas = private_areas(f);
      std::optional<PreparedProjectOpen> prepared;
      ConfirmationTask invalid([&](auto &control) {
        return restore_file_domain(*f.session, bad.sequence, prepared, control).sequence;
      });
      const auto failed = completed(invalid);
      need(bool(failed.error) && !prepared && !failed.cancelled,
           "A revision with a native cycle was restored");
      need(f.session->baseline().sequence == latest.sequence && f.session->working() == working &&
           f.session->history().size() == history_size && bytes(f.file) == outer,
           "Native validation failure advanced the head, history or workspace");
      need(private_areas(f) > areas && receiver.catalog().works.size() == 2,
           "Failed restore deleted staged evidence or changed the live service");
      Gate gate;
      ConfirmationTask cancelled([&](auto &control) {
        return restore_file_domain(*f.session, good.sequence, prepared, control).sequence;
      }, [&](auto phase, auto &) { if (phase == OperationPhase::LoadingProject) gate.hold(); });
      gate.wait(); need(cancelled.cancel(), "Restore preparation refused cancellation before COMMIT");
      gate.released.set_value();
      need(completed(cancelled).cancelled && !prepared && bytes(f.file) == outer &&
           f.session->working() == working, "Cancelled native restore published a new head or workspace");
      Gate after_load;
      bool loaded = false;
      ConfirmationTask cancelled_after_load([&](auto &control) {
        return restore_file_domain(*f.session, good.sequence, prepared, control).sequence;
      }, [&](auto phase, auto &) {
        if (phase == OperationPhase::LoadingProject) loaded = true;
        if (loaded && phase == OperationPhase::Writing) after_load.hold();
      });
      after_load.wait();
      need(cancelled_after_load.cancel(), "Prepared native values incorrectly sealed restoration before publication");
      after_load.released.set_value();
      need(completed(cancelled_after_load).cancelled && loaded && !prepared && bytes(f.file) == outer &&
           f.session->working() == working && receiver.catalog().works.size() == 2,
           "Cancellation after native loading retained an adoptable candidate or published data");
      ConfirmationTask restore([&](auto &control) {
        return restore_file_domain(*f.session, good.sequence, prepared, control).sequence;
      });
      success(restore);
      need(prepared.has_value() && f.session->working() != working &&
           f.session->baseline().hash == good.hash && f.session->history().size() == history_size + 1,
           "Valid native restore did not prepare the new workspace and preserve history");
      need(receiver.catalog().works.size() == 2 && receiver.current()->path() == working,
           "Restore worker prematurely adopted the candidate into the UI-owned service");
      validate_file_domain(*f.session, *prepared);
      receiver.adopt_open(std::move(*prepared)); prepared.reset();
      need(receiver.current()->path() == f.session->working() && receiver.catalog().works.size() == 1 &&
           receiver.writing().document(f.document).has_value(), "Restored native domain was not adopted coherently");
      // Native initialization may legitimately update private native metadata.
      // Save that area before testing the existing exact-state no-op contract.
      const auto synchronized = f.session->save("Prepared native metadata");
      const auto before_noop = f.session->history().size();
      bool called = false;
      OperationControl no_op;
      f.session->restore(synchronized.sequence, &no_op, [&](const auto &) { called = true; });
      need(!called && !no_op.cancellable() && f.session->history().size() == before_noop,
           "Same-state restore reran native preparation or created history");
      ConfirmationTask noop_helper([&](auto &control) {
        return restore_file_domain(*f.session, synchronized.sequence, prepared, control).sequence;
      });
      success(noop_helper); need(!prepared, "No-op restore returned a domain requiring rebinding");
      auto doc = *receiver.writing().document(f.document); doc.content = "Depois da retomada";
      doc = receiver.writing().update_document(doc); receiver.save();
      f.session->save("Edit after native restore"); f.session->finish(); receiver.close();
      f.session.reset();
      f.session = FileSession::open(f.file, f.root / "state");
      auto reopened = f.prepare(); receiver.adopt_open(std::move(reopened));
      need(receiver.writing().document(f.document)->content == "Depois da retomada" &&
           receiver.catalog().works.size() == 1, "Editing and reopening after native restore lost data");
      receiver.close(); f.session->finish();
    }
    fs::remove_all(root);
    std::cout << "P5-D6: " << checks << " native opening checks passed\n";
    return 0;
  } catch (const std::exception &error) {
    std::cerr << error.what() << "\nPreserved synthetic root: " << root << '\n';
    return 1;
  }
}

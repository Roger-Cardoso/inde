#include "project_file_recovery.hpp"
#include "project_file_session.hpp"
#include "project_file_task.hpp"
#include "project_file_transport.hpp"
#include "inde/application/project_service.hpp"
#include "inde/persistence/document_recovery_store.hpp"
#include "inde/persistence/project_repository.hpp"
#include "inde/persistence/sqlite_database.hpp"
#include "inde/project/document_state.hpp"
#include <chrono>
#include <fstream>
#include <future>
#include <iostream>
#include <vector>
#include <unistd.h>
using namespace inde;
using namespace project_file;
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
std::string bytes(const fs::path &path) {
  std::ifstream input(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(input), {}};
}
ConfirmationResult completed(ConfirmationTask &task) { task.wait(); return task.result(); }
void run(RecoveryPreparation &prepared) {
  ConfirmationTask task([&](auto &control) { prepared.work(control); return 0; });
  const auto result = completed(task);
  if (result.error) std::rethrow_exception(result.error);
  need(!result.cancelled, "Unexpected native receipt cancellation");
}
struct Gate {
  std::promise<void> entered, released;
  std::future<void> arrival{entered.get_future()};
  std::shared_future<void> release{released.get_future().share()};
  void hold() {
    entered.set_value();
    if (release.wait_for(std::chrono::seconds(10)) != std::future_status::ready)
      throw std::runtime_error("Receipt observation gate expired");
  }
  void wait() {
    need(arrival.wait_for(std::chrono::seconds(10)) == std::future_status::ready,
         "Worker did not reach recovery receipt boundary");
  }
};
struct Fixture {
  fs::path root;
  application::ProjectService service;
  project::Project owner;
  project::Document doc;
  std::string session{project::new_uuid()};
  persistence::DocumentRecoveryStore store;
  explicit Fixture(const fs::path &path)
      : root(path), owner(service.create(path / "Source.inde", "Recibo sintético")),
        doc(service.writing().create_document("Documento conservado")) {
    doc.content = "Texto já salvo.";
    doc = service.writing().update_document(doc);
    seed();
  }
  void seed(std::uint64_t revision = 6, std::uint64_t durable = 2,
            bool future_draft = false) {
    auto text = doc;
    if (future_draft) text.content = "Rascunho posterior preservado.";
    store.checkpoint(owner, {owner.manifest().project_id, session, revision,
        durable, {text, 0, 0}, doc, "pending", {}, {}});
  }
  fs::path journal() const { return store.database_path(owner); }
  fs::path database() const { return owner.path() / "data/project.sqlite3"; }
  RecoveryPreparation prepare(std::uint64_t revision = 8) const {
    return prepare_recovery_receipt(owner, doc, session, 11, revision, 2);
  }
};
}
int main() {
  const auto root = fs::temp_directory_path() / ("inde-p5-recovery-receipt-" + project::new_uuid());
  try {
    fs::create_directories(root);
    setenv("XDG_CONFIG_HOME", (root / "config").c_str(), 1);
    {
      Fixture f(root / "detached");
      const auto main_before = bytes(f.database());
      auto prepared = f.prepare();
      f.doc.content = "O valor original do chamador foi substituído.";
      f.service.close(); // Neither the live service nor caller's document is borrowed.
      run(prepared);
      const auto saved = f.store.load(f.owner, f.session);
      need(prepared.receipt->status == RecoveryReceiptStatus::Acknowledged && saved &&
           saved->revision == 8 && saved->durable_revision == 8 && saved->status == "clean" &&
           saved->state.document.content == "Texto já salvo.", "Detached acknowledgment lost the captured values");
      need(bytes(f.database()) == main_before, "Receipt readback wrote the canonical main database");
      auto current = prepared.receipt->binding;
      std::string error = "Aviso anterior";
      const auto journal_before = bytes(f.journal());
      const auto hidden = f.root / "away.inde";
      fs::rename(f.owner.path(), hidden);
      need(receive_recovery_receipt(*prepared.receipt, current, error) && current.durable_revision == 8 && error.empty(),
           "Receiving a receipt performed I/O or failed to advance in-memory progress");
      need(!receive_recovery_receipt(*prepared.receipt, current, error), "A received revision was applied twice");
      fs::rename(hidden, f.owner.path());
      need(bytes(f.journal()) == journal_before, "Receipt reception rewrote the native journal");
      auto copy = prepared.work;
      OperationControl duplicate;
      rejects([&] { copy(duplicate); }, "A copied preparation executed a second native acknowledgment");
      std::vector<RecoveryBinding> stale(7, prepared.receipt->binding);
      stale[0].project_path = root / "same-uuid-copy.inde";
      stale[1].project_id = project::new_uuid();
      stale[2].document_id = project::new_uuid();
      stale[3].session_id = project::new_uuid();
      ++stale[4].epoch; ++stale[5].revision; ++stale[6].durable_revision;
      for (auto &binding : stale) {
        error = "Preservar"; const auto before = binding;
        need(!receive_recovery_receipt(*prepared.receipt, binding, error) && binding == before && error == "Preservar",
             "A stale project/document/session/epoch/revision binding accepted a receipt");
      }
    }
    {
      Fixture f(root / "same-text-different-layer");
      auto expected = f.doc;
      expected.formatting = {{project::DocumentTextStyle::Bold, 0, 5, {}}};
      auto prepared = prepare_recovery_receipt(f.owner, expected, f.session, 11, 8, 2);
      const auto before = bytes(f.journal()); run(prepared);
      need(prepared.receipt->status == RecoveryReceiptStatus::Different && bytes(f.journal()) == before,
           "Text equality incorrectly acknowledged different authorial layers");
      auto current = prepared.receipt->binding; std::string error = "Conservar aviso";
      need(receive_recovery_receipt(*prepared.receipt, current, error) && current.durable_revision == 2 &&
           error == "Conservar aviso", "Different native content advanced durable progress or cleared its warning");
      auto timestamp = f.doc; timestamp.updated_at = "2001-01-01T00:00:00Z";
      auto stamp = prepare_recovery_receipt(f.owner, timestamp, f.session, 11, 8, 2); run(stamp);
      need(stamp.receipt->status == RecoveryReceiptStatus::Different && bytes(f.journal()) == before,
           "Full-state readback ignored a changed native timestamp");
    }
    {
      Fixture f(root / "missing-document");
      auto prepared = f.prepare(); const auto before = bytes(f.journal());
      f.service.writing().delete_document(f.doc.id); run(prepared);
      need(prepared.receipt->status == RecoveryReceiptStatus::Different && bytes(f.journal()) == before,
           "A removed native document was acknowledged");
    }
    {
      Fixture f(root / "wrong-owner");
      auto owner = f.owner; owner.manifest().project_id = project::new_uuid();
      auto prepared = prepare_recovery_receipt(owner, f.doc, f.session, 11, 8, 2);
      const auto before = bytes(f.journal()); run(prepared);
      need(prepared.receipt->status == RecoveryReceiptStatus::Failed && !prepared.receipt->error.empty() &&
           bytes(f.journal()) == before, "Native identity mismatch altered recovery evidence");
    }
    {
      Fixture f(root / "missing-database");
      auto prepared = f.prepare(); const auto before = bytes(f.journal());
      const auto hidden = f.root / "main-away.sqlite3";
      fs::rename(f.database(), hidden); run(prepared);
      need(prepared.receipt->status == RecoveryReceiptStatus::Failed && !fs::exists(f.database()) &&
           bytes(f.journal()) == before, "Missing canonical storage was recreated or acknowledged");
      fs::rename(hidden, f.database());
    }
    {
      Fixture f(root / "cancel-before"); auto prepared = f.prepare();
      const auto before = bytes(f.journal()); Gate gate;
      ConfirmationTask task([&](auto &control) { prepared.work(control); return 0; },
          [&](auto phase, auto &) { if (phase == OperationPhase::Recovery) gate.hold(); });
      gate.wait(); need(task.cancel(), "Cancellation before the acknowledgment was refused");
      gate.released.set_value();
      need(completed(task).cancelled && prepared.receipt->status == RecoveryReceiptStatus::Unstarted &&
           bytes(f.journal()) == before, "Cancelled preparation wrote a journal or delivered a receipt");
      auto current = prepared.receipt->binding; std::string error = "Anterior";
      need(!receive_recovery_receipt(*prepared.receipt, current, error) && current.durable_revision == 2 && error == "Anterior",
           "An unexecuted receipt changed in-memory recovery progress");
    }
    {
      Fixture f(root / "cancel-after");
      const auto file = f.root / "Project.inde";
      pack_directory(f.owner.path(), file, TransportProfile::Blocks);
      auto session = FileSession::open(file, f.root / "state");
      const auto native = persistence::ProjectRepository{}.open(session->working());
      auto prepared = prepare_recovery_receipt(native, f.doc, f.session, 11, 8, 2);
      const auto outer = bytes(file); Gate gate;
      ConfirmationTask task([&](auto &control) {
        prepared.work(control); control.checkpoint(OperationPhase::Objects);
        return session->save("Not reached", &control).sequence;
      }, [&](auto phase, auto &) { if (phase == OperationPhase::Objects) gate.hold(); });
      gate.wait(); need(task.cancel(), "Cancellation after a private receipt was refused");
      gate.released.set_value();
      need(completed(task).cancelled && prepared.receipt->status == RecoveryReceiptStatus::Acknowledged && bytes(file) == outer,
           "Cancellation lost the private acknowledgment or published the outer file");
      auto current = prepared.receipt->binding; std::string error;
      need(receive_recovery_receipt(*prepared.receipt, current, error) && current.durable_revision == 8,
           "A durable receipt was not received after outer-file cancellation");
      ConfirmationTask retry([&](auto &control) { return session->save("Receipt retry", &control).sequence; });
      need(!completed(retry).error, "Retry could not publish the preserved native receipt");
      session->finish(); session.reset();
      auto store = Store::open(file); unpack_directory(store, store.head().sequence, f.root / "Reopened.inde");
      const auto reopened = persistence::ProjectRepository{}.open(f.root / "Reopened.inde");
      const auto saved = f.store.load(reopened, f.session);
      need(saved && saved->durable_revision == 8 && saved->status == "clean", "Published receipt did not survive reopening");
    }
    {
      Fixture f(root / "journal-reserved"); auto prepared = f.prepare();
      const auto before = bytes(f.journal());
      persistence::SqliteDatabase db(f.journal()); persistence::SqliteTransaction reservation(db);
      run(prepared); // Real bounded SQLite busy timeout inside the journal owner.
      need(prepared.receipt->status == RecoveryReceiptStatus::Failed && !prepared.receipt->error.empty() &&
           bytes(f.journal()) == before, "A journal reservation was ignored or destroyed existing evidence");
      auto current = prepared.receipt->binding; std::string error;
      need(receive_recovery_receipt(*prepared.receipt, current, error) && current.durable_revision == 2 && !error.empty(),
           "Auxiliary acknowledgment failure advanced durability or lost its warning");
      reservation.rollback(); auto retry = f.prepare(); run(retry);
      need(retry.receipt->status == RecoveryReceiptStatus::Acknowledged, "Retry after the journal reservation failed");
    }
    {
      Fixture f(root / "newer-evidence"); f.seed(9, 2, true);
      auto prepared = f.prepare(); run(prepared);
      const auto record = f.store.load(f.owner, f.session);
      need(record && record->revision == 9 && record->durable_revision == 8 && record->status == "pending" &&
           record->state.document.content == "Rascunho posterior preservado.", "Acknowledgment discarded a newer native recovery state");
    }
    {
      Fixture f(root / "closed-context");
      f.seed(7, 2, true);
      const auto record = f.store.load(f.owner, f.session);
      f.store.resolve(f.owner, f.session, record->checksum, "discarded");
      const auto before = bytes(f.journal()); auto prepared = f.prepare(); run(prepared);
      need(prepared.receipt->status == RecoveryReceiptStatus::Failed && bytes(f.journal()) == before,
           "A resolved recovery context was reopened or overwritten");
    }
    {
      Fixture f(root / "no-journal");
      // Only this synthetic fixture is removed to exercise the owner's no-op.
      fs::remove(f.journal()); auto prepared = f.prepare(); run(prepared);
      need(prepared.receipt->status == RecoveryReceiptStatus::Acknowledged && !fs::exists(f.journal()),
           "A no-op acknowledgment created a journal unnecessarily");
      rejects([&] { (void)prepare_recovery_receipt(f.owner, f.doc, {}, 11, 8, 2); }, "Empty recovery context was captured");
      rejects([&] { (void)prepare_recovery_receipt(f.owner, f.doc, f.session, 11, 2, 2); }, "A request without a newer revision was captured");
    }
    fs::remove_all(root);
    std::cout << "P5-D7: " << checks << " native recovery receipt checks passed\n";
    return 0;
  } catch (const std::exception &error) {
    std::cerr << error.what() << "\nPreserved synthetic root: " << root << '\n';
    return 1;
  }
}

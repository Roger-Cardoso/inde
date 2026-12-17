#include "project_file_recovery.hpp"
#include "inde/persistence/document_recovery_store.hpp"
#include "inde/persistence/project_database_repository.hpp"
#include "inde/persistence/sqlite_database.hpp"
#include "inde/persistence/sqlite_writing_repository.hpp"
#include "inde/project/document_state.hpp"
#include <atomic>
#include <stdexcept>
namespace inde::project_file {
RecoveryPreparation prepare_recovery_receipt(project::Project owner,
    project::Document saved, std::string session, std::uint64_t epoch,
    std::uint64_t revision, std::uint64_t durable_revision) {
  if (session.empty() || saved.id.empty() || revision <= durable_revision)
    throw std::invalid_argument("Contexto de confirmação de recuperação inválido");
  auto receipt = std::make_shared<RecoveryReceipt>();
  receipt->binding = {owner.path(), owner.manifest().project_id, saved.id,
                      std::move(session), epoch, revision, durable_revision};
  auto started = std::make_shared<std::atomic_bool>(false);
  return {receipt, [owner = std::move(owner), saved = std::move(saved), receipt,
                    started](OperationControl &control) {
    control.checkpoint(OperationPhase::Recovery);
    if (started->exchange(true))
      throw std::logic_error("Confirmação de recuperação já executada");
    try {
      const auto disk = [&] {
        const auto path = persistence::ProjectDatabaseRepository::database_path(owner.path());
        if (!std::filesystem::is_regular_file(path))
          throw std::runtime_error("Banco do Documento não encontrado; recuperação preservada");
        persistence::SqliteDatabase database(path);
        persistence::SqliteTransaction snapshot(database, persistence::SqliteTransaction::Mode::Deferred);
        if (database.query_text("SELECT id FROM projects") != owner.manifest().project_id)
          throw std::runtime_error("O banco pertence a outro Projeto; recuperação preservada");
        return persistence::SqliteWritingRepository::load_in_transaction(
            database, owner.manifest().project_id, saved.id);
      }();
      if (disk && project::same_document_state(*disk, saved)) {
        persistence::DocumentRecoveryStore{}.acknowledge(
            owner, receipt->binding.session_id, *disk, receipt->binding.revision);
        receipt->status = RecoveryReceiptStatus::Acknowledged;
      } else {
        receipt->status = RecoveryReceiptStatus::Different;
      }
    } catch (const std::exception &error) {
      // Main text is already durable. Preserve the journal and expose the
      // auxiliary failure, matching the former GTK-side best-effort protocol.
      receipt->error = error.what();
      receipt->status = RecoveryReceiptStatus::Failed;
    }
    // A durable private acknowledgment must be received even if publication
    // of the outer file is subsequently cancelled.
    control.check();
  }};
}
bool receive_recovery_receipt(const RecoveryReceipt &receipt,
                              RecoveryBinding &current, std::string &error) {
  if (receipt.status == RecoveryReceiptStatus::Unstarted || receipt.binding != current)
    return false;
  if (receipt.status == RecoveryReceiptStatus::Acknowledged) {
    current.durable_revision = receipt.binding.revision;
    error.clear();
  } else if (receipt.status == RecoveryReceiptStatus::Failed) {
    error = receipt.error;
  }
  return true;
}
} // namespace inde::project_file

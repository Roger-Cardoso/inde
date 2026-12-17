#pragma once
#include "inde/project/project.hpp"
#include "inde/project/writing.hpp"
#include "project_file_operation.hpp"
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
namespace inde::project_file {
struct RecoveryBinding {
  std::filesystem::path project_path;
  std::string project_id, document_id, session_id;
  std::uint64_t epoch{}, revision{}, durable_revision{};
  bool operator==(const RecoveryBinding &) const = default;
};
enum class RecoveryReceiptStatus { Unstarted, Different, Acknowledged, Failed };
struct RecoveryReceipt {
  RecoveryBinding binding;
  RecoveryReceiptStatus status{RecoveryReceiptStatus::Unstarted};
  std::string error;
};
struct RecoveryPreparation {
  std::shared_ptr<RecoveryReceipt> receipt;
  std::function<void(OperationControl &)> work;
};
// Capture values while native writers are drained and editing is paused.
// Execute once; join the task before observing or receiving its receipt.
RecoveryPreparation prepare_recovery_receipt(project::Project, project::Document,
    std::string session, std::uint64_t epoch, std::uint64_t revision,
    std::uint64_t durable_revision);
// In-memory reception only. A stale binding or an unexecuted request is ignored.
bool receive_recovery_receipt(const RecoveryReceipt &, RecoveryBinding &current,
                              std::string &error);
} // namespace inde::project_file

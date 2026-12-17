#include "inde/application/project_save.hpp"
#include "inde/application/project_service.hpp"
#include <atomic>
#include <stdexcept>

namespace inde::application {
PreparedProjectSave ProjectService::prepare_save() const {
  if (!session_.current())
    throw std::runtime_error("Nenhum projeto está aberto");
  const auto &current = *session_.current();
  auto receipt = std::make_shared<ProjectSaveReceipt>(
      ProjectSaveReceipt{current.path(), current.manifest(), {}});
  auto started = std::make_shared<std::atomic_bool>(false);
  // Everything that crosses the worker boundary is owned by value. No live
  // session, service, catalog or UI callback is borrowed.
  return {receipt,
          [copy = current, recent = recent_location_.value_or(current.path()),
           recents = recents_, receipt, started]() mutable {
            if (started->exchange(true))
              throw std::logic_error("Pedido de salvamento já executado; prepare uma nova tentativa");
            persistence::ProjectRepository{}.save(copy);
            receipt->persisted = copy.manifest();
            persistence::ProjectDatabaseRepository{}.synchronize_manifest(copy);
            recents.touch(recent); // Existing best-effort cache semantics.
          }};
}
void ProjectService::finish_save(const ProjectSaveReceipt &receipt) {
  if (!receipt.persisted)
    return;
  if (receipt.persisted->project_id != receipt.expected.project_id)
    throw std::runtime_error("O recibo de salvamento contém outra identidade de Projeto");
  auto *current = session_.current();
  if (!current || current->path() != receipt.path ||
      current->manifest().project_id != receipt.expected.project_id)
    throw std::runtime_error("O recibo de salvamento pertence a outro Projeto");
  const auto actual = current->manifest().to_json();
  const auto saved = receipt.persisted->to_json();
  if (actual == saved)
    return; // Completion can be collected once more without another write.
  if (actual != receipt.expected.to_json())
    throw std::runtime_error("O Projeto mudou durante a confirmação do manifesto");
  current->manifest() = *receipt.persisted;
}
} // namespace inde::application

#include "document_recovery_transport.hpp"
#include "project_file_recovery.hpp"
#include "inde/project/document_state.hpp"
#include "inde/ui/writing_workspace.hpp"
#include "object_native_ui.hpp"
#include "inde/ui/ui_preferences.hpp"
#include <stdexcept>
namespace inde::ui {
bool WritingWorkspace::poll_project_flush() {
  if (file_flush_stage_ == 0) {
    if (!objects_can_leave())
      throw std::runtime_error(
          "Aplique ou cancele a edição aberta antes de confirmar o projeto.");
    file_flush_stage_ = 1;
    g_object_set_data(G_OBJECT(gobj()), "inde-project-file-preparing", GINT_TO_POINTER(1));
    position_save_.disconnect();
    common_sheet_idle_.disconnect();
    recovery_debounce_.disconnect();
    recovery_periodic_.disconnect();
    flush_visibility_edits();
    composition_page_.flush();
    require_completed_composition();
    autosave_connection_.disconnect();
    if (!current_document_) {
      file_flush_stage_ = 3;
      return true;
    }
    queue_recovery(true);
    file_flush_stage_ = 1;
    return false;
  }
  if (file_flush_stage_ == 1) {
    if (recovery_worker_.busy())
      return false;
    receive_recovery_result();
    receive_save_result();
    queue_autosave();
    file_flush_stage_ = 2;
    return false;
  }
  if (file_flush_stage_ == 2) {
    if (save_worker_.busy() || recovery_worker_.busy())
      return false;
    receive_recovery_result();
    receive_save_result();
    if (!save_error_.empty())
      throw std::runtime_error(save_error_);
    if (edit_session_.dirty())
      throw std::runtime_error(
          "O Documento ainda possui alterações não salvas.");
    position_save_.disconnect();
    file_flush_stage_ = 3;
  }
  return true;
}
std::function<void(project_file::OperationControl &)> WritingWorkspace::prepare_project_recovery() {
  if (file_recovery_receipt_)
    throw std::logic_error("Confirmação de recuperação já reservada");
  if (!saved_document_ || !current_document_ || !service_.current() ||
      recovery_session_.empty() || saved_revision_ >= edit_revision_)
    return {};
  if (file_flush_stage_ != 3 || edit_session_.dirty())
    throw std::logic_error("A Escrita precisa terminar antes de confirmar a recuperação");
  auto prepared = project_file::prepare_recovery_receipt(
      *service_.current(), *saved_document_, recovery_session_, edit_epoch_,
      edit_revision_, saved_revision_);
  file_recovery_receipt_ = std::move(prepared.receipt);
  return std::move(prepared.work);
}
std::function<void()> WritingWorkspace::prepare_project_objects() {
  if (!service_.current())
    return {};
  const auto owner = *service_.current();
  UiPreferences position;
  if (current_document_ && !loading_editor_ &&
      page_stack_.get_visible_child_name() == "editor") {
    const auto view = capture_view();
    const ViewState value = ViewState::Object{
        {"document", current_document_->id}, {"cursor", view.at("cursor")},
        {"bound", view.at("bound")}, {"scroll", view.at("scroll")}, {"sheet",view.at("sheet")}};
    position.emplace("position-" + current_document_->id, serialize_view(value));
  }
  const auto group = project_preference_group(owner.manifest().project_id);
  std::function<void()> objects;
  if (object_editor_ && current_document_)
    objects = object_editor_->prepare_project_save(owner.path(),
                                                   capture_editor_state());
  return [owner, objects = std::move(objects), group,
          position = std::move(position)] {
    // The per-document position cache retains its existing best-effort policy.
    if (!position.empty())
      (void)set_ui_preferences(group, position);
    // A crash may occur after the main Document commit and before its journal
    // receipt. With no dirty text the native writers have nothing to submit.
    // Let the owning SQLite store perform normal hot-journal recovery before
    // transport; never remove auxiliary files or resolve records ourselves.
    persistence::prepare_document_recovery_transport(owner);
    if (objects)
      objects();
  };
}
void WritingWorkspace::finish_project_flush() {
  file_flush_stage_ = 0;
  g_object_set_data(G_OBJECT(gobj()), "inde-project-file-preparing", nullptr);
  auto receipt = std::move(file_recovery_receipt_);
  if (receipt && service_.current() && current_document_) {
    project_file::RecoveryBinding current{
        service_.current()->path(), service_.current()->manifest().project_id,
        current_document_->id, recovery_session_, edit_epoch_, edit_revision_, saved_revision_};
    if (project_file::receive_recovery_receipt(*receipt, current, recovery_error_)) {
      saved_revision_ = current.durable_revision;
      update_recovery_status();
    }
  }
  if (object_editor_)
    object_editor_->finish_project_save();
  schedule_common_sheet();
  if (edit_session_.dirty()) {
    schedule_autosave();
    schedule_recovery();
  }
}
} // namespace inde::ui

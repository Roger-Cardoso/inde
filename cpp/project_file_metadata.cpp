#include "project_file_metadata.hpp"
#include "inde/application/project_service.hpp"
namespace inde::project_file {
MetadataPreparation prepare_metadata(application::ProjectService &service,
                                     std::string group, ui::UiPreferences values,
                                     bool stamp) {
  auto receipt = std::make_shared<MetadataReceipt>();
  std::function<void()> project;
  if (stamp) {
    auto request = service.prepare_save();
    receipt->project = std::move(request.receipt);
    project = std::move(request.work);
  }
  return {receipt,
          [group = std::move(group), values = std::move(values),
           project = std::move(project), receipt](OperationControl &control) {
            control.checkpoint(OperationPhase::Metadata);
            if (!values.empty()) {
              receipt->preferences_attempted = true;
              receipt->preferences_saved = ui::set_ui_preferences(group, values);
            }
            control.check();
            if (project) {
              project();
              control.check();
            }
          }};
}
} // namespace inde::project_file

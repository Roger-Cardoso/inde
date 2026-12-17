#pragma once
#include "inde/application/project_save.hpp"
#include "inde/ui/ui_preferences.hpp"
#include "project_file_operation.hpp"
#include <functional>
#include <memory>
#include <string>
namespace inde::application { class ProjectService; }
namespace inde::project_file {
struct MetadataReceipt {
  std::shared_ptr<application::ProjectSaveReceipt> project;
  bool preferences_attempted{}, preferences_saved{true};
};
struct MetadataPreparation {
  std::shared_ptr<MetadataReceipt> receipt;
  std::function<void(OperationControl &)> work;
};
// Capture under the editor's pause. Execute once, then join the worker before
// reading the receipt or handing its manifest back to its service owner.
MetadataPreparation prepare_metadata(application::ProjectService &,
                                     std::string preference_group,
                                     ui::UiPreferences, bool stamp_manifest);
} // namespace inde::project_file

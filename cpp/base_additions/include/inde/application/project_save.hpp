#pragma once
#include "inde/project/manifest.hpp"
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>

namespace inde::application {
// Read only after the worker has been joined. A manifest may have reached its
// JSON owner even if the following SQLite synchronization failed.
struct ProjectSaveReceipt {
  std::filesystem::path path;
  project::Manifest expected;
  std::optional<project::Manifest> persisted;
};
struct PreparedProjectSave {
  std::shared_ptr<ProjectSaveReceipt> receipt;
  // All copies share one execution guard. A retry requires a fresh request.
  std::function<void()> work;
};
} // namespace inde::application

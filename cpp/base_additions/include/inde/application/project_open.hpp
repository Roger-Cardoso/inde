#pragma once
#include "inde/project/project.hpp"
#include <memory>
namespace inde::application {
class ProjectService;
// A move-only native session value. Preparation owns its repositories/service;
// adoption keeps the receiving service and all references to its session alive.
class PreparedProjectOpen {
public:
  PreparedProjectOpen(PreparedProjectOpen &&) noexcept;
  PreparedProjectOpen &operator=(PreparedProjectOpen &&) noexcept;
  ~PreparedProjectOpen();
  const project::Project &project() const;

private:
  friend class ProjectService;
  struct Impl;
  explicit PreparedProjectOpen(std::unique_ptr<Impl>);
  std::unique_ptr<Impl> impl_;
};
} // namespace inde::application

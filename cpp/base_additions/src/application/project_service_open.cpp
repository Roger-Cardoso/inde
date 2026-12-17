#include "inde/application/project_open.hpp"
#include "inde/application/project_service.hpp"
#include <stdexcept>
#include <type_traits>
namespace inde::application {
struct PreparedProjectOpen::Impl {
  ProjectSession session;
  std::optional<std::filesystem::path> recent_location;
};
PreparedProjectOpen::PreparedProjectOpen(std::unique_ptr<Impl> impl)
    : impl_(std::move(impl)) {}
PreparedProjectOpen::PreparedProjectOpen(PreparedProjectOpen &&) noexcept = default;
PreparedProjectOpen &PreparedProjectOpen::operator=(PreparedProjectOpen &&) noexcept = default;
PreparedProjectOpen::~PreparedProjectOpen() = default;
const project::Project &PreparedProjectOpen::project() const {
  if (!impl_ || !impl_->session.current())
    throw std::logic_error("A preparação do Projeto já foi recebida");
  return *impl_->session.current();
}
PreparedProjectOpen ProjectService::prepare_open(
    const std::filesystem::path &path,
    std::optional<std::filesystem::path> recent_location) {
  auto prepared = std::make_unique<PreparedProjectOpen::Impl>();
  // Reuse the complete owning open protocol, including validation, native
  // initialization and best-effort Recents. No service owned by GTK is lent.
  ProjectService loader;
  loader.set_recent_location(std::move(recent_location));
  loader.open(path);
  prepared->session = std::move(loader.session_);
  prepared->recent_location = std::move(loader.recent_location_);
  return PreparedProjectOpen(std::move(prepared));
}
const project::Project &ProjectService::adopt_open(PreparedProjectOpen &&prepared) {
  (void)prepared.project(); // Check consumption before touching the receiver.
  static_assert(std::is_nothrow_move_assignable_v<ProjectSession>);
  static_assert(std::is_nothrow_move_assignable_v<decltype(recent_location_)>);
  auto values = std::move(prepared.impl_);
  cartography_service_.clear_cache();
  clear_planning_context();
  // Existing service members keep referencing this same session_ object.
  // No repository, file, preference or recent-project I/O occurs here.
  session_ = std::move(values->session);
  recent_location_ = std::move(values->recent_location);
  return *session_.current();
}
} // namespace inde::application

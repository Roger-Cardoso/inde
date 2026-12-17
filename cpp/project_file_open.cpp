#include "project_file_open.hpp"
#include "inde/application/project_service.hpp"
#include "inde/project/manifest.hpp"
#include "project_file_transport.hpp"
namespace inde::project_file {
namespace {
application::PreparedProjectOpen prepare_native_domain(
    const std::filesystem::path &working, const std::filesystem::path &file,
    const std::string &owner, OperationControl &control) {
  control.checkpoint(OperationPhase::LoadingProject);
  auto domain = application::ProjectService::prepare_open(working, file);
  if (domain.project().path() != working ||
      domain.project().manifest().project_id != owner)
    throw Error("native_binding", "O carregamento preparado pertence a outra área de trabalho");
  control.check();
  return domain;
}
} // namespace
void validate_file_domain(const FileSession &session,
                          const application::PreparedProjectOpen &domain) {
  const auto &project = domain.project();
  if (project.path() != session.working() ||
      project.manifest().project_id != session.baseline().project_id)
    throw Error("native_binding", "O carregamento preparado pertence a outra área de trabalho");
}
application::PreparedProjectOpen prepare_file_domain(FileSession &session,
                                                     OperationControl &control) {
  return prepare_native_domain(session.working(), session.file(),
                               session.baseline().project_id, control);
}
void import_directory_file(const std::filesystem::path &source,
                           const std::filesystem::path &destination,
                           const std::filesystem::path &state_root,
                           OperationControl &control) {
  const auto origin = std::filesystem::canonical(source);
  const auto state = std::filesystem::weakly_canonical(std::filesystem::absolute(state_root));
  auto a = state.begin(); auto b = origin.begin();
  while (a != state.end() && b != origin.end() && *a == *b) { ++a; ++b; }
  if (b == origin.end())
    throw Error("state_inside_source", "A área de trabalho precisa ficar fora da pasta original.");
  const auto stage = state_root / ("import-" + project::new_uuid());
  std::filesystem::create_directories(stage);
  std::filesystem::permissions(stage, std::filesystem::perms::owner_all,
                                std::filesystem::perm_options::replace);
  pack_directory(source, destination, TransportProfile::Blocks, &control,
      [&](Store &store, const State &state) {
        const auto working = stage / "validation.inde";
        unpack_directory(store, state.sequence, working, &control, false);
        auto domain = prepare_native_domain(working, destination, state.project_id, control);
        (void)domain;
      });
}
State restore_file_domain(FileSession &session, std::int64_t sequence,
                          std::optional<application::PreparedProjectOpen> &domain,
                          OperationControl &control) {
  domain.reset();
  const auto owner = session.baseline().project_id;
  try {
    auto restored = session.restore(sequence, &control, [&](const auto &working) {
      domain.emplace(prepare_native_domain(working, session.file(), owner, control));
    });
    if (domain)
      validate_file_domain(session, *domain);
    return restored;
  } catch (...) {
    // A candidate that failed publication must not look ready for adoption.
    // Its isolated native area is retained by the session recovery policy.
    domain.reset();
    throw;
  }
}
} // namespace inde::project_file

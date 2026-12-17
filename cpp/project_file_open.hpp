#pragma once
#include "inde/application/project_open.hpp"
#include "project_file_session.hpp"
#include "project_file_operation.hpp"
namespace inde::project_file {
application::PreparedProjectOpen prepare_file_domain(FileSession &, OperationControl &);
// Import is always a new file: source bytes are only read by the transport.
// Domain initialization/validation runs on an isolated private copy first.
void import_directory_file(const std::filesystem::path &source,
                           const std::filesystem::path &destination,
                           const std::filesystem::path &state_root,
                           OperationControl &);
State restore_file_domain(FileSession &, std::int64_t,
                          std::optional<application::PreparedProjectOpen> &,
                          OperationControl &);
// Value checks only: the candidate must belong to this exact workspace and
// project, including when two transportable copies share a project UUID.
void validate_file_domain(const FileSession &, const application::PreparedProjectOpen &);
} // namespace inde::project_file

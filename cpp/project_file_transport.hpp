#pragma once
#include "project_file.hpp"
namespace inde::project_file {
enum class TransportProfile { WholeFile, Blocks };
TransportProfile directory_profile(const State &);
// Compatibility bridge: exact directory components, not a semantic migration of
// schema 37. Only a closed rollback-journal project is accepted in this cut.
State pack_directory(const std::filesystem::path &source,
                     const std::filesystem::path &new_file,
                     TransportProfile = TransportProfile::WholeFile,
                     OperationControl * = nullptr);
// The owning domain validates a private materialization before the target is
// published. Exceptions/cancellation preserve the source and existing target.
State pack_directory(const std::filesystem::path &, const std::filesystem::path &,
                     TransportProfile, OperationControl *,
                     const std::function<void(Store &, const State &)> &validate);
State update_directory(Store &, const State &expected,
                       const std::filesystem::path &source,
                       const std::filesystem::path &store_path,
                       const std::string &label, OperationControl * = nullptr);
void unpack_directory(Store &, std::int64_t sequence,
                      const std::filesystem::path &new_directory,
                      OperationControl * = nullptr,
                      bool seal_publication = true);
} // namespace inde::project_file

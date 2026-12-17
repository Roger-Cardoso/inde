#pragma once

#include <filesystem>
#include <string>

namespace inde::publication {
std::string generate_literary_site(const std::filesystem::path &snapshot,
                                  const std::filesystem::path &destination,
                                  const std::filesystem::path &resources,
                                  const std::string &expected_hash);
}

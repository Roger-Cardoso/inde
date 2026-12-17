#pragma once

#include <filesystem>
#include <string>

namespace inde::publication {
void package_comic(const std::filesystem::path &snapshot, const std::filesystem::path &destination,
                   const std::string &expected_hash);
}

#pragma once

#include <filesystem>
#include <string>

namespace inde::publication {
std::string pages_operation(const std::string &operation, const std::filesystem::path &output,
                            const std::string &repository, const std::string &branch,
                            const std::string &approved);
}

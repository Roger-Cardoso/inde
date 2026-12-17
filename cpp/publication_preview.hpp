#pragma once

#include <filesystem>

namespace inde::publication {
void serve_preview(const std::filesystem::path &output, const std::filesystem::path &control);
void reopen_preview(const std::filesystem::path &control);
inline std::filesystem::path web_bridge(const std::filesystem::path &resources) {
  const auto packaged = resources / "bin/inde_web_bridge";
  return std::filesystem::is_regular_file(packaged) ? packaged : resources / "build-nativo/inde_web_bridge";
}
}

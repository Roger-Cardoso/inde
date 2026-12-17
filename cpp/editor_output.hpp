#pragma once
#include "editor_design.hpp"
#include "inde/project/writing.hpp"
#include <cairo.h>
#include <filesystem>
#include <memory>
namespace inde::editor {
struct PaperOutput {
  PaperProfile profile;
  std::vector<std::shared_ptr<cairo_surface_t>> pages;
  std::vector<std::string> diagnostics;
  void write_pdf(const std::filesystem::path &) const;
};
PaperOutput prepare_paper(const project::Document &, const Value &composition,
                          const Design &);
std::string prepare_html(const project::Document &, const Value &composition,
                         const Design &);
std::string paragraph_html(const project::Document &, std::size_t first,
                           std::size_t last);
} // namespace inde::editor

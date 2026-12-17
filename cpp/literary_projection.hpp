#pragma once

#include "publication_service.hpp"
#include "comic_model.hpp"

namespace inde::publication::literary {
struct Chapter {
  std::string id, title, html;
  std::int64_t number{}, words{};
  A scenes;
};

struct Work {
  std::string id, title, synopsis, slug, folder, source_id;
  A aliases, characters, entities;
  std::vector<Chapter> chapters;
  std::vector<comic::Book> comics;
};

struct Selection {
  Site site;
  bool pages{};
  std::vector<Work> works;
  std::vector<std::string> diagnostics;
};

Selection project_selection(const V &payload);
std::string escape_html(std::string_view text);
}

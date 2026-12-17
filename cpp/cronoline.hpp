#pragma once

#include "inde/persistence/json.hpp"
#include <filesystem>
#include <string>
#include <vector>

namespace inde::cronoline {
using Fields = persistence::json::Value::Object;

struct Line {
  Fields fields;
  std::vector<Fields> points;
};
struct Track {
  Fields fields;
  std::vector<Line> lines;
};
struct Projection {
  Fields fields;
  std::vector<Track> tracks;
  std::vector<Fields> separators;
};
struct Attachment {
  std::filesystem::path path;
  std::string observed;
  Projection projection;
};
std::string text(const Fields &, const std::string &,
                 std::string fallback = {});
double number(const Fields &, const std::string &, double fallback = 0);
Projection import_projection(const std::filesystem::path &);
std::string encode(const Projection &);
std::vector<Fields> joined_points(const Line &, const Line &);
Attachment load(const std::filesystem::path &project, const std::string &plan);
void save(const Attachment &, const Projection &);
} // namespace inde::cronoline

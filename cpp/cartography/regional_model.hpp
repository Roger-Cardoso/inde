#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace inde::regional {
struct Point {
  std::int64_t x{}, y{};
  bool operator==(const Point &) const = default;
};
enum class Kind { City, River, Bridge, Ridge, Road, Territory };
enum class Theme { Physical, Political, Hydrography };
struct Feature {
  std::string id, map_id, entity_id, name;
  Kind kind{Kind::City};
  std::vector<std::vector<Point>> paths;
  std::string note;
  std::int64_t revision{};
};
struct Map {
  std::string id, name;
  std::int64_t width_m{120000}, height_m{84000}, revision{};
  std::vector<Feature> features;
};
std::string kind_name(Kind);
std::string theme_name(Theme);
std::string encode(const Feature &);
bool same_content(const Feature &, const Feature &);
void validate(const Map &, const Feature &);
class Repository {
public:
  explicit Repository(std::filesystem::path project)
      : project_(std::move(project)) {}
  std::vector<Map> maps() const;
  Map load(const std::string &id) const;
  void create(const Map &) const;
  Feature replace(const Map &, const Feature &expected,
                  const Feature &desired) const;

private:
  std::filesystem::path project_;
};
// Only creates a new, explicitly synthetic Project. Existing paths are refused.
std::filesystem::path prepare_demo(const std::filesystem::path &root);
} // namespace inde::regional

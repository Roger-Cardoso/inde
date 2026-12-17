#pragma once
#include "inde/persistence/json.hpp"
#include <map>
#include <set>
#include <string>
#include <vector>

namespace inde::editor {
using Value = persistence::json::Value;
using Properties = Value::Object;
struct Style {
  std::string id, name, parent;
  Properties properties;
};
struct PaperProfile {
  double width{595.276}, height{841.89}, left{54}, right{54}, top{54},
      bottom{54};
  std::string header, footer;
  bool numbers{true};
};
struct HtmlProfile {
  double width{900};
  std::string font{"serif"}, ink{"#20252b"}, background{"#ffffff"};
};
struct Design {
  std::map<std::string, Style> styles;
  std::map<std::string, Properties> objects;
  std::vector<double> vertical_guides, horizontal_guides;
  bool ruler{true}, guides{true}, snap{true};
  double grid{10};
  PaperProfile paper;
  HtmlProfile html;
};
// Typed, bounded presentation properties. Content and semantic ownership are
// never encoded here. Old composition snapshots omit this extension entirely.
const Properties &defaults();
void validate_properties(const Properties &);
void validate(const Design &, const std::set<std::string> &identities = {});
Properties resolve(const Design &, const std::string &identity);
Value encode(const Design &);
Design decode(const Value &);
double number(const Properties &, const std::string &);
std::string text(const Properties &, const std::string &);
bool flag(const Properties &, const std::string &);
std::string css(const Properties &, bool include_paragraph = true);
double snap_coordinate(double value, double grid,
                       const std::vector<double> &guides, double threshold,
                       bool enabled);
} // namespace inde::editor

#include "literary_projection.hpp"
namespace inde::publication::literary {
std::string escape_html(std::string_view text) {
  std::string result;
  for (const char c : text) {
    switch (c) {
    case '&':
      result += "&amp;";
      break;
    case '<':
      result += "&lt;";
      break;
    case '>':
      result += "&gt;";
      break;
    case '"':
      result += "&quot;";
      break;
    case '\'':
      result += "&#x27;";
      break;
    default:
      result += c;
    }
  }
  return result;
}

} // namespace inde::publication::literary

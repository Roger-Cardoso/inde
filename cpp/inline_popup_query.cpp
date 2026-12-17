#include "inline_popup_query.hpp"
#include <glib.h>
namespace inde::application {
std::optional<InlineQuery>
inline_popup_query(const std::string &text, std::size_t cursor,
                   const std::vector<project::DocumentInlineCommand> &models) {
  auto query = inline_query(text, cursor);
  if (!query)
    return {};
  const auto explicit_trigger = [&](const InlineQuery &q) {
    if (q.token.starts_with('@') || !inline_candidates(models, q).empty())
      return true;
    for (const auto &model : models)
      if (q.token.starts_with(model.prefix))
        return true;
    return false;
  };
  if (explicit_trigger(*query))
    return query;
  // Preserve a registered punctuation prefix before considering wrappers.
  while (!query->token.empty()) {
    if (std::string("(\"'“‘[{—–")
            .find(query->token.substr(
                0, g_utf8_next_char(query->token.c_str()) -
                       query->token.c_str())) == std::string::npos)
      break;
    query->token.erase(0, g_utf8_next_char(query->token.c_str()) -
                              query->token.c_str());
    ++query->start;
    if (explicit_trigger(*query))
      return query;
  }
  return {};
}
} // namespace inde::application

#pragma once
#include "inde/application/inline_commands.hpp"
namespace inde::application {
// Recognizes only explicit project/model triggers. Opening punctuation may
// precede a trigger, but an address or word containing @ is never a command.
std::optional<InlineQuery>
inline_popup_query(const std::string &, std::size_t cursor,
                   const std::vector<project::DocumentInlineCommand> &);
} // namespace inde::application

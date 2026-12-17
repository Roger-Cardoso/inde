#pragma once
#include "snapshot_model.hpp"
#include <functional>
namespace inde::publication::literary {
std::pair<std::string, std::string> render_objects(
    const V &, const std::function<std::string(std::size_t, std::size_t)> &);
std::string object_publication_css();
}

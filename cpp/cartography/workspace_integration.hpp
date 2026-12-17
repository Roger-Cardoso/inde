#pragma once

#include <functional>
#include <string>
#include "inde/ui/view_state.hpp"

namespace inde::application {
class ProjectService;
}
namespace inde::project {
struct RemovalUse;
}

namespace inde::ui {
class CartographyWorkspace;
ViewState capture_cartography_pages(CartographyWorkspace &);
bool cartography_navigation_ready(CartographyWorkspace &);
void restore_cartography_pages(CartographyWorkspace &,const ViewState &);
void show_cartography_page(CartographyWorkspace &,const std::string &);

void install_cartography_pages(CartographyWorkspace &host,
                               application::ProjectService &service,
                               std::function<void(const std::string &)> open_entity);
bool legacy_cartography_visible(CartographyWorkspace &host);
bool refresh_cartography_page(CartographyWorkspace &host);
void reset_cartography_pages(CartographyWorkspace &host);
bool reveal_cartography_entity(CartographyWorkspace &host,
                               const std::string &id);
bool reveal_cartography_use(CartographyWorkspace &host,
                            const project::RemovalUse &use);
}

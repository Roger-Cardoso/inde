#pragma once
#include <string>

namespace Gtk { class Window; }
namespace inde::application { class ProjectService; }
namespace inde::ui {
void show_attribute_growth(Gtk::Window &, application::ProjectService &, const std::string &entity = {});
}

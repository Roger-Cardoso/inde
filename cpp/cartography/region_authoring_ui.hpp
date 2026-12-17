#pragma once
#include "region_authoring.hpp"
#include <gtkmm.h>
#include <functional>
namespace inde::ui {
using RegionAccept=std::function<void(const carto::RegionPackage &,bool)>;
void show_new_region(Gtk::Window &, application::ProjectService &, RegionAccept);
void confirm_region(Gtk::Window &, application::ProjectService &, carto::RegionPackage,
                    RegionAccept, const std::string &title);
void choose_region_import(Gtk::Window &, Gtk::Widget &, application::ProjectService &, RegionAccept);
void choose_region_transfer(Gtk::Window &, Gtk::Widget &, carto::RegionPackage);
void show_new_region_feature(Gtk::Window &, application::ProjectService &, const carto::Region &,
                             carto::Coordinate center, double zoom,
                             std::function<void(carto::Feature)>);
}

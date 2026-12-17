#pragma once
#include <gtkmm.h>
#include <vector>

namespace inde::ui::layout {
// Keep the real controls and their callbacks. Only their layout changes;
// hidden contextual actions must not leave empty cells in the toolbar.
inline Gtk::FlowBox &wrap_toolbar(Gtk::Box &host, const std::string &name) {
  auto *flow=Gtk::make_managed<Gtk::FlowBox>();
  flow->set_name(name);flow->add_css_class("page-tools");
  flow->set_selection_mode(Gtk::SelectionMode::NONE);
  flow->set_min_children_per_line(1);flow->set_max_children_per_line(12);
  flow->set_column_spacing(6);flow->set_row_spacing(6);
  flow->set_hexpand(true);flow->set_valign(Gtk::Align::START);
  std::vector<Gtk::Widget *> children;
  for(auto *w=host.get_first_child();w;w=w->get_next_sibling())children.push_back(w);
  for(auto *w:children) {
    g_object_ref(w->gobj());host.remove(*w);w->set_valign(Gtk::Align::CENTER);
    flow->append(*w);g_object_unref(w->gobj());
    auto *cell=dynamic_cast<Gtk::FlowBoxChild *>(w->get_parent());
    cell->set_focusable(false);cell->set_visible(w->get_visible());
    w->property_visible().signal_changed().connect(sigc::track_obj([w,cell]{cell->set_visible(w->get_visible());},*cell));
  }
  host.set_orientation(Gtk::Orientation::VERTICAL);
  host.set_halign(Gtk::Align::FILL);host.set_hexpand(true);host.append(*flow);
  return *flow;
}
inline void bound_choice(Gtk::ComboBoxText &choice,int characters=24) {
  for(auto *cell:choice.get_cells())if(auto *text=dynamic_cast<Gtk::CellRendererText *>(cell)) {
    text->property_ellipsize()=Pango::EllipsizeMode::MIDDLE;
    text->property_width_chars()=characters;text->property_max_width_chars()=characters;
  }
}
inline void group(Gtk::Box &host,std::initializer_list<Gtk::Widget *> widgets) {
  auto *previous=(*widgets.begin())->get_prev_sibling();
  auto *row=Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL,6);
  for(auto *w:widgets){g_object_ref(w->gobj());host.remove(*w);row->append(*w);g_object_unref(w->gobj());}
  host.append(*row);
  if(previous)host.reorder_child_after(*row,*previous);else host.reorder_child_at_start(*row);
}
inline Gtk::ScrolledWindow &scroll_page(Gtk::Widget &page) {
  auto *scroll=Gtk::make_managed<Gtk::ScrolledWindow>();
  scroll->set_policy(Gtk::PolicyType::NEVER,Gtk::PolicyType::AUTOMATIC);
  scroll->set_min_content_height(160);scroll->set_vexpand(true);
  scroll->set_child(page);return *scroll;
}
}

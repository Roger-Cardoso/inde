#pragma once
#include "inde/ui/view_state.hpp"
#include <gtkmm.h>
#include <cmath>
#include <algorithm>
namespace inde::ui {
inline ViewState navigation_folds(const Gtk::Widget &root) {
  ViewState::Object result;
  std::function<void(GtkWidget *,const std::string &)> visit=[&](GtkWidget *widget,const std::string &path){
    if(GTK_IS_EXPANDER(widget)){const auto *label=gtk_expander_get_label(GTK_EXPANDER(widget));result[path+":"+(label?label:"")]=bool(gtk_expander_get_expanded(GTK_EXPANDER(widget)));}
    std::size_t i{};for(auto *child=gtk_widget_get_first_child(widget);child;child=gtk_widget_get_next_sibling(child))visit(child,path+"/"+std::to_string(i++));
  };visit(const_cast<GtkWidget *>(root.gobj()),"");return result;
}
inline void restore_navigation_folds(Gtk::Widget &root,const ViewState &value) {
  std::function<void(GtkWidget *,const std::string &)> visit=[&](GtkWidget *widget,const std::string &path){
    if(GTK_IS_EXPANDER(widget)){const auto *label=gtk_expander_get_label(GTK_EXPANDER(widget));const auto key=path+":"+(label?label:"");if(value.as_object().contains(key))gtk_expander_set_expanded(GTK_EXPANDER(widget),value.at(key).as_boolean());}
    std::size_t i{};for(auto *child=gtk_widget_get_first_child(widget);child;child=gtk_widget_get_next_sibling(child))visit(child,path+"/"+std::to_string(i++));
  };visit(root.gobj(),"");
}
inline double navigation_number(const ViewState &v,double lo,double hi) {
  const auto n=std::get_if<double>(&v.storage());
  const double number=n?*n:static_cast<double>(v.as_integer());
  if(!std::isfinite(number)||number<lo||number>hi)throw std::runtime_error("Valor de visualização inválido");
  return number;
}
inline void navigation_scroll(Gtk::Widget &owner,Gtk::ScrolledWindow &scroll,double value) {
  Glib::signal_timeout().connect(sigc::track_object([&scroll,value,attempts=30]() mutable {
    const auto a=scroll.get_vadjustment();
    if((!scroll.get_mapped()||a->get_upper()-a->get_page_size()<value)&&--attempts>0)return true;
    a->set_value(std::clamp(value,a->get_lower(),std::max(a->get_lower(),a->get_upper()-a->get_page_size())));return false;
  },owner),30);
}
} // namespace inde::ui

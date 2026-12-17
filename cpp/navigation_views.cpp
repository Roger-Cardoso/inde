#include "inde/ui/temporal_library_page.hpp"
#include "inde/ui/editorial_workspace.hpp"
#include "inde/ui/graphs_workspace.hpp"
#include "inde/ui/cartography_workspace.hpp"
#include "cartography/workspace_integration.hpp"
#include "navigation_view_helpers.hpp"
#include "inde/ui/overlay_dialog.hpp"
namespace inde::ui {
ViewState TemporalLibraryPage::capture_view() const {return ViewState::Object{{"mode",navigation_mode_},{"axis",navigation_axis_},{"scroll",scroll_state(scroll_.get_vadjustment()->get_value())}};}
void TemporalLibraryPage::restore_view(const ViewState &v) {
  if(!navigation_ready())return;
  const auto mode=v.at("mode").as_string(),axis=v.at("axis").as_string();
  if(mode=="usage")show_usage();else if(mode=="parallel")parallel_dates(axis);else if(mode=="references")references(axis);else refresh();
  navigation_scroll(*this,scroll_,view_scroll(v.at("scroll")));
}

ViewState EditorialWorkspace::capture_view() const {
  return ViewState::Object{{"search",catalog_search_.get_text().raw()},{"ip",view_id(selected_ip_id_)},{"work",view_id(selected_work_id_)},
    {"filters",filters_visible_},{"scroll",scroll_state(catalog_scroll_.get_vadjustment()->get_value())}};
}
void EditorialWorkspace::restore_view(const ViewState &v) {
  selected_ip_id_=view_id(v.at("ip"));selected_work_id_=view_id(v.at("work"));
  catalog_search_.set_text(v.at("search").as_string());refresh_catalog();
  filters_visible_=v.at("filters").as_boolean();set_overlay_revealer_open(filters_revealer_,filters_visible_);
  navigation_scroll(*this,catalog_scroll_,view_scroll(v.at("scroll")));
}
ViewState GraphsWorkspace::capture_view() const {
  return ViewState::Object{{"axis",axis_combo_.get_active_id().raw()},{"work",work_combo_.get_active_id().raw()},
    {"window",window_combo_.get_active_id().raw()},{"start",start_point_combo_.get_active_id().raw()},{"end",end_point_combo_.get_active_id().raw()},
    {"lens",lens_combo_.get_active_id().raw()},{"search",search_.get_text().raw()},
    {"events",events_filter_.get_active()},{"presences",presences_filter_.get_active()},
    {"zoom",timeline_.zoom()},{"x",scroll_state(timeline_scroll_.get_hadjustment()->get_value())},
    {"y",scroll_state(timeline_scroll_.get_vadjustment()->get_value())},
    {"inspector",inspector_visible_},{"entity",view_id(selected_source_entity_id_)},{"point",view_id(selected_source_point_id_)}};
}
void GraphsWorkspace::restore_view(const ViewState &v) {
  refreshing_context_=true;refreshing_axis_=true;
  axis_combo_.set_active_id(v.at("axis").as_string());refresh_axis_points();
  work_combo_.set_active_id(v.at("work").as_string());window_combo_.set_active_id(v.at("window").as_string());
  start_point_combo_.set_active_id(v.at("start").as_string());end_point_combo_.set_active_id(v.at("end").as_string());
  search_.set_text(v.at("search").as_string());events_filter_.set_active(v.at("events").as_boolean());presences_filter_.set_active(v.at("presences").as_boolean());
  refreshing_context_=false;refreshing_axis_=false;store_shared_context_from_controls();refresh_snapshot();
  lens_combo_.set_active_id(v.at("lens").as_string());update_zoom(navigation_number(v.at("zoom"),.01,1000));
  inspector_visible_=v.at("inspector").as_boolean();inspector_scroll_.set_visible(inspector_visible_);
  selected_source_entity_id_=view_id(v.at("entity"));selected_source_point_id_=view_id(v.at("point"));
  navigation_scroll(*this,timeline_scroll_,view_scroll(v.at("y")));
  const auto x=view_scroll(v.at("x"));Glib::signal_idle().connect_once(sigc::track_obj([this,x]{const auto a=timeline_scroll_.get_hadjustment();a->set_value(std::min(x,std::max(0.,a->get_upper()-a->get_page_size())));},*this));
}
ViewState CartographyWorkspace::capture_view() const {
  return ViewState::Object{{"pages",capture_cartography_pages(const_cast<CartographyWorkspace &>(*this))},
    {"planet",current_?current_->id:std::string{}},{"longitude",camera_.longitude},{"latitude",camera_.latitude},{"zoom",camera_.zoom},
    {"layer",layer_.get_active_id().raw()},{"rendering",rendering_.get_active_id().raw()},{"mode",mode_.get_active_id().raw()},
    {"selected",view_id(selected_local_)}};
}
void CartographyWorkspace::restore_view(const ViewState &v) {
  restore_cartography_pages(*this,v.at("pages"));
  if(!legacy_cartography_visible(*this))return;
  planets_combo_.set_active_id(v.at("planet").as_string());
  camera_.longitude=navigation_number(v.at("longitude"),-180,180);camera_.latitude=navigation_number(v.at("latitude"),-90,90);camera_.zoom=navigation_number(v.at("zoom"),.01,10000);
  layer_.set_active_id(v.at("layer").as_string());rendering_.set_active_id(v.at("rendering").as_string());mode_.set_active_id(v.at("mode").as_string());
  selected_local_=view_id(v.at("selected"));queue_scene();
}
void CartographyWorkspace::show_navigation_page(const std::string &id) {show_cartography_page(*this,id);}
} // namespace inde::ui

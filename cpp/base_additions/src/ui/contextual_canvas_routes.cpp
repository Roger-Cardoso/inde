#include "contextual_canvas.hpp"
#include <algorithm>
#include <cmath>
namespace inde::ui {
namespace {
double route_height(const application::ContextualVisualItem &v) {
  return static_cast<double>(
      std::max<std::int64_t>(1, v.height - (v.expanded ? 120 : 58)));
}
} // namespace
bool ContextualCanvas::begin_route_drag(
    const application::ContextualVisualItem &v) {
  const auto found = routes_.find(v.participation_id);
  if (found == routes_.end() || v.shape == "box")
    return false;
  double best = 10 / zoom_;
  for (const auto &node : found->second) {
    const auto x = static_cast<double>(v.x) + 16 +
                   static_cast<double>(v.width - 32) * node.x;
    const auto y = static_cast<double>(v.y) + 44 + route_height(v) * node.y;
    const auto distance = std::hypot(x - start_x_, y - start_y_);
    if (distance <= best) {
      best = distance;
      route_drag_child_ = node.participation_id;
    }
  }
  if (route_drag_child_.empty())
    return false;
  route_drag_visual_ = v.id;
  route_active_parent_ = v.participation_id;
  route_active_child_ = route_drag_child_;
  const auto context = route_contexts_.find(v.participation_id);
  if (context == route_contexts_.end()) {
    route_drag_child_.clear();
    return false;
  }
  route_drag_plan_ = context->second.first;
  route_drag_revision_ = context->second.second;
  set_cursor("grabbing");
  return true;
}
void ContextualCanvas::update_route_drag() {
  items_ = before_;
  routes_ = routes_before_;
  for (auto &v : items_)
    if (v.id == route_drag_visual_) {
      const auto nodes = routes_before_.find(v.participation_id);
      if (nodes == routes_before_.end())
        return;
      const auto point = std::find_if(
          nodes->second.begin(), nodes->second.end(), [&](const auto &p) {
            return p.participation_id == route_drag_child_;
          });
      if (point == nodes->second.end())
        return;
      v = application::contextual_drag_route_point(
          v, nodes->second, route_drag_child_,
          point->x + dx_ / static_cast<double>(v.width - 32),
          point->y + dy_ / route_height(v));
      for (auto &p : routes_[v.participation_id])
        if (const auto at = v.route_points.find(p.participation_id);
            at != v.route_points.end()) {
          p.x = static_cast<double>(at->second[0]) / 100000;
          p.y = v.shape == "straight"
                    ? .5
                    : static_cast<double>(at->second[1]) / 100000;
        }
      return;
    }
}
} // namespace inde::ui

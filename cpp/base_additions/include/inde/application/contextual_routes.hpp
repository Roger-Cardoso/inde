#pragma once
#include "inde/application/contextual_planning.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
namespace inde::application {
struct ContextualRoutePoint {
  std::string participation_id, title;
  double x{}, y{};
};
inline double contextual_route_profile(const ContextualVisualItem &parent,
                                       double x) {
  const auto k =
      std::min<std::size_t>(3, static_cast<std::size_t>(std::floor(x * 4)));
  const auto weight = x * 4 - static_cast<double>(k);
  return (static_cast<double>(parent.curve[k]) * (1 - weight) +
          static_cast<double>(parent.curve[k + 1]) * weight) /
         1000;
}
// IDs and reading rank come from direct children. The saved x slots are sorted
// into that reading order; heights remain attached to each child's identity.
inline std::vector<ContextualRoutePoint>
contextual_route_points(const ContextualSnapshot &children,
                        const ContextualVisualItem &parent) {
  auto ordered = children.participations;
  std::stable_sort(
      ordered.begin(), ordered.end(),
      [](const auto &a, const auto &b) { return a.position < b.position; });
  std::vector<ContextualRoutePoint> out;
  std::vector<double> slots;
  for (std::size_t i = 0; i < ordered.size(); ++i) {
    const auto rank =
        ordered.size() == 1
            ? .5
            : static_cast<double>(i) / static_cast<double>(ordered.size() - 1);
    const auto at = parent.route_points.find(ordered[i].id);
    const auto x = at == parent.route_points.end()
                       ? rank
                       : static_cast<double>(at->second[0]) / 100000;
    const auto y = at == parent.route_points.end()
                       ? contextual_route_profile(parent, rank)
                       : static_cast<double>(at->second[1]) / 100000;
    slots.push_back(x);
    out.push_back(
        {ordered[i].id,
         ordered[i].title.empty() ? ordered[i].description : ordered[i].title,
         x, parent.shape == "straight" ? .5 : y});
  }
  std::sort(slots.begin(), slots.end());
  for (std::size_t i = 0; i < out.size(); ++i) {
    const auto low = i == 0 ? 0 : out[i - 1].x + .00001;
    const auto high = 1 - static_cast<double>(out.size() - i - 1) * .00001;
    out[i].x = std::clamp(slots[i], low, high);
  }
  return out;
}
inline ContextualVisualItem
contextual_drag_route_point(const ContextualVisualItem &parent,
                            const std::vector<ContextualRoutePoint> &nodes,
                            const std::string &child, double x, double y) {
  if (!std::isfinite(x) || !std::isfinite(y) || parent.kind != "block" ||
      parent.shape == "box")
    throw std::runtime_error("Arrasto de marco inválido.");
  const auto at = std::find_if(nodes.begin(), nodes.end(), [&](const auto &p) {
    return p.participation_id == child;
  });
  if (at == nodes.end())
    throw std::runtime_error("Marco ausente do trecho.");
  const auto i = static_cast<std::size_t>(at - nodes.begin());
  const auto units = [](double v) {
    return std::llround(std::clamp(v, 0.0, 1.0) * 100000);
  };
  const auto low = i == 0 ? 0 : units(nodes[i - 1].x) + 1;
  const auto high = i + 1 == nodes.size() ? 100000 : units(nodes[i + 1].x) - 1;
  const auto px = std::clamp(units(x), low, high), py = units(y);
  if (px == units(at->x) && (parent.shape == "straight" || py == units(at->y)))
    return parent;
  auto out = parent;
  for (std::size_t n = 0; n < nodes.size(); ++n) {
    const auto &p = nodes[n];
    const auto old = parent.route_points.find(p.participation_id);
    const auto rank =
        nodes.size() == 1
            ? .5
            : static_cast<double>(n) / static_cast<double>(nodes.size() - 1);
    const auto stored_y = old == parent.route_points.end()
                              ? units(contextual_route_profile(parent, rank))
                              : old->second[1];
    out.route_points[p.participation_id] = {
        units(p.x), parent.shape == "straight" ? stored_y : units(p.y)};
  }
  auto &moved = out.route_points.at(child);
  moved[0] = px;
  if (parent.shape != "straight")
    moved[1] = py;
  return out;
}
} // namespace inde::application

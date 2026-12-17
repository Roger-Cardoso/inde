#pragma once

#include <algorithm>
#include <array>
#include <cmath>

namespace inde::carto {
template <class Point>
bool clip_segment_to_box(Point &a, Point &b, double x0, double y0, double x1, double y1) {
  const double dx = b.x - a.x, dy = b.y - a.y;
  double enter = 0, exit = 1;
  const std::array<double, 4> p{-dx, dx, -dy, dy},
      q{a.x - x0, x1 - a.x, a.y - y0, y1 - a.y};
  for (std::size_t i = 0; i < 4; ++i) {
    if (std::abs(p[i]) < 1e-18) {
      if (q[i] < 0) return false;
    } else {
      const double t = q[i] / p[i];
      if (p[i] < 0) enter = std::max(enter, t);
      else exit = std::min(exit, t);
      if (enter > exit) return false;
    }
  }
  b = {a.x + exit * dx, a.y + exit * dy};
  a = {a.x + enter * dx, a.y + enter * dy};
  return true;
}
}

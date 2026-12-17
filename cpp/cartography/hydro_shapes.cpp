#include "hydro_shapes.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numbers>
namespace inde::carto {
namespace {
void check(std::stop_token stop) {
  if (stop.stop_requested())
    throw std::runtime_error("Contornos hidrográficos cancelados.");
}
struct Edge {
  std::uint32_t first{}, second{}, start{}, end{};
  int direction{};
  bool used{};
};
constexpr std::array<int, 4> dx{1, 0, -1, 0}, dy{0, 1, 0, -1};
double projected_y(double row, int height, bool merc) {
  const double latitude = std::clamp(90 - row * 180 / height, -85., 85.);
  return merc ? .5 - std::asinh(std::tan(latitude * std::numbers::pi / 180)) /
                         (2 * std::numbers::pi)
              : .5 - latitude / 360;
}
template <class T> void bounds(T &shape, const Paths &paths) {
  shape.x0 = shape.y0 = 1e20;
  shape.x1 = shape.y1 = -1e20;
  for (const auto &path : paths)
    for (auto p : path) {
      shape.x0 = std::min(shape.x0, p.x);
      shape.x1 = std::max(shape.x1, p.x);
      shape.y0 = std::min(shape.y0, p.y);
      shape.y1 = std::max(shape.y1, p.y);
    }
}
} // namespace
WaterShapeGeometry water_shapes(const Hydrology &h, bool merc,
                                std::stop_token stop) {
  validate(h);
  check(stop);
  const int w = h.width, height = h.height;
  const auto count = h.cells.size();
  const auto vertex = [&](int x, int y) {
    return static_cast<std::uint32_t>(y * w + (x % w + w) % w);
  };
  std::vector<std::array<int, 4>> outgoing(static_cast<std::size_t>(w) *
                                               (height + 1),
                                           std::array<int, 4>{-1, -1, -1, -1});
  std::vector<Edge> edges;
  auto add = [&](std::uint32_t first, std::uint32_t second, int x, int y,
                 int direction, bool bidirectional) {
    const auto a = vertex(x, y),
               b = vertex(x + dx[direction], y + dy[direction]);
    const auto index = static_cast<int>(edges.size());
    edges.push_back({first, second, a, b, direction, false});
    outgoing[a][direction] = index;
    if (bidirectional)
      outgoing[b][(direction + 2) % 4] = index;
  };
  for (int y = 0; y < height; ++y) {
    check(stop);
    for (int x = 0; x < w; ++x) {
      const auto id = h.cells[static_cast<std::size_t>(y) * w + x].lake;
      if (!id)
        continue;
      auto lake = [&](int nx, int ny) {
        return ny < 0 || ny >= height
                   ? 0U
                   : h.cells[static_cast<std::size_t>(ny) * w +
                             (nx % w + w) % w]
                         .lake;
      };
      if (lake(x, y - 1) != id)
        add(id, 0, x, y, 0, false);
      if (lake(x + 1, y) != id)
        add(id, 0, x + 1, y, 1, false);
      if (lake(x, y + 1) != id)
        add(id, 0, x + 1, y + 1, 2, false);
      if (lake(x - 1, y) != id)
        add(id, 0, x, y + 1, 3, false);
    }
  }
  WaterShapeGeometry result;
  result.fallback_lakes.resize(h.lakes.size() + 1);
  std::vector<Paths> rings(h.lakes.size() + 1);
  for (std::size_t start = 0; start < edges.size(); ++start) {
    if (edges[start].used)
      continue;
    check(stop);
    const auto id = edges[start].first;
    int current = static_cast<int>(start),
        x = static_cast<int>(edges[start].start %
                             static_cast<std::uint32_t>(w)),
        y = static_cast<int>(edges[start].start /
                             static_cast<std::uint32_t>(w));
    const int firstx = x, firsty = y;
    std::vector<Point> ring;
    bool complete = false;
    for (std::size_t n = 0; n <= edges.size(); ++n) {
      auto &edge = edges[static_cast<std::size_t>(current)];
      if (edge.used)
        break;
      edge.used = true;
      ring.push_back(
          {x / static_cast<double>(w), projected_y(y, height, merc)});
      x += dx[edge.direction];
      y += dy[edge.direction];
      if (edge.end == edges[start].start) {
        complete = true;
        break;
      }
      int next = -1;
      for (int turn : std::array<int, 4>{1, 0, 3, 2}) {
        const int direction = (edge.direction + turn) % 4,
                  index = outgoing[edge.end][direction];
        if (index >= 0 && !edges[static_cast<std::size_t>(index)].used &&
            edges[static_cast<std::size_t>(index)].first == id) {
          next = index;
          break;
        }
      }
      if (next < 0)
        break;
      current = next;
    }
    if (!complete || x != firstx || y != firsty)
      result.fallback_lakes[id] = true;
    else if (ring.size() >= 4)
      rings[id].push_back(std::move(ring));
  }
  for (std::size_t id = 1; id < rings.size(); ++id) {
    check(stop);
    if (rings[id].empty() || result.fallback_lakes[id]) {
      result.fallback_lakes[id] = true;
      continue;
    }
    auto lake = std::make_shared<WaterLakeShape>();
    lake->id = static_cast<std::uint32_t>(id);
    lake->rings = std::move(rings[id]);
    double largest = -1, reference = 0;
    for (const auto &ring : lake->rings) {
      double area = 0, minx = 1e20, maxx = -1e20;
      for (std::size_t i = 0; i < ring.size(); ++i) {
        const auto a = ring[i], b = ring[(i + 1) % ring.size()];
        area += a.x * b.y - b.x * a.y;
        minx = std::min(minx, a.x);
        maxx = std::max(maxx, a.x);
      }
      if (std::abs(area) > largest) {
        largest = std::abs(area);
        reference = (minx + maxx) * .5;
      }
    }
    for (auto &ring : lake->rings) {
      double minx = 1e20, maxx = -1e20;
      for (auto p : ring) {
        minx = std::min(minx, p.x);
        maxx = std::max(maxx, p.x);
      }
      const double shift = std::round(reference - (minx + maxx) * .5);
      for (auto &p : ring)
        p.x += shift;
      lake->vertices += ring.size();
    }
    bounds(*lake, lake->rings);
    lake->bytes = sizeof(WaterLakeShape) +
                  lake->rings.capacity() * sizeof(std::vector<Point>) + 64;
    for (const auto &ring : lake->rings)
      lake->bytes += ring.capacity() * sizeof(Point);
    result.bytes += lake->bytes;
    result.lakes.push_back(std::move(lake));
  }
  // Shared divides are traced once per pair of downstream basins, preserving
  // junctions.
  edges.clear();
  std::fill(outgoing.begin(), outgoing.end(),
            std::array<int, 4>{-1, -1, -1, -1});
  std::vector<double> areas(count + 1);
  for (const auto &cell : h.cells)
    if (cell.basin && cell.surface_m > 0)
      areas[cell.basin] =
          std::max(areas[cell.basin], static_cast<double>(cell.area_km2));
  const double minimum = std::max(20000., h.options.stream_area_km2 * .5);
  for (int y = 0; y < height; ++y) {
    check(stop);
    for (int x = 0; x < w; ++x) {
      const auto &a = h.cells[static_cast<std::size_t>(y) * w + x];
      if (a.surface_m <= 0 || a.lake || !a.basin)
        continue;
      auto boundary = [&](int nx, int ny, int vx, int vy, int dir) {
        const auto &b = h.cells[static_cast<std::size_t>(ny) * w + nx];
        if (b.surface_m <= 0 || b.lake || !b.basin || a.basin == b.basin ||
            std::max(areas[a.basin], areas[b.basin]) < minimum)
          return;
        add(std::min(a.basin, b.basin), std::max(a.basin, b.basin), vx, vy, dir,
            true);
      };
      boundary((x + 1) % w, y, x + 1, y, 1);
      if (y + 1 < height)
        boundary(x, y + 1, x, y + 1, 0);
    }
  }
  auto degree = [&](std::uint32_t v, const Edge &pair) {
    int n = 0;
    for (int index : outgoing[v])
      if (index >= 0) {
        const auto &e = edges[static_cast<std::size_t>(index)];
        if (e.first == pair.first && e.second == pair.second)
          ++n;
      }
    return n;
  };
  auto trace = [&](std::size_t initial, std::uint32_t start) {
    const auto first = edges[initial].first, second = edges[initial].second;
    int x = static_cast<int>(start % static_cast<std::uint32_t>(w)),
        y = static_cast<int>(start / static_cast<std::uint32_t>(w));
    std::uint32_t current_vertex = start;
    std::size_t current = initial;
    auto divide = std::make_shared<WaterDivideShape>();
    divide->first = first;
    divide->second = second;
    divide->area_km2 = std::max(areas[first], areas[second]);
    divide->points.push_back(
        {x / static_cast<double>(w), projected_y(y, height, merc)});
    for (std::size_t n = 0; n <= edges.size(); ++n) {
      auto &e = edges[current];
      if (e.used)
        break;
      e.used = true;
      const bool forward = e.start == current_vertex;
      const int direction = forward ? e.direction : (e.direction + 2) % 4;
      x += dx[direction];
      y += dy[direction];
      current_vertex = forward ? e.end : e.start;
      divide->points.push_back(
          {x / static_cast<double>(w), projected_y(y, height, merc)});
      if (current_vertex == start || degree(current_vertex, e) != 2)
        break;
      int next = -1;
      for (int index : outgoing[current_vertex])
        if (index >= 0) {
          const auto &candidate = edges[static_cast<std::size_t>(index)];
          if (!candidate.used && candidate.first == first &&
              candidate.second == second) {
            next = index;
            break;
          }
        }
      if (next < 0)
        break;
      current = static_cast<std::size_t>(next);
    }
    if (divide->points.size() > 1) {
      bounds(*divide, Paths{divide->points});
      divide->bytes = sizeof(WaterDivideShape) +
                      divide->points.capacity() * sizeof(Point) + 64;
      result.bytes += divide->bytes;
      result.divides.push_back(std::move(divide));
    }
  };
  for (std::size_t i = 0; i < edges.size(); ++i) {
    if (!(i % 4096))
      check(stop);
    if (edges[i].used)
      continue;
    if (degree(edges[i].start, edges[i]) != 2)
      trace(i, edges[i].start);
    else if (degree(edges[i].end, edges[i]) != 2)
      trace(i, edges[i].end);
  }
  for (std::size_t i = 0; i < edges.size(); ++i)
    if (!edges[i].used) {
      check(stop);
      trace(i, edges[i].start);
    }
  if (result.bytes > 24 * 1024 * 1024)
    throw std::runtime_error("Contornos de água excedem 24 MiB.");
  return result;
}
void water_curve(const Cairo::RefPtr<Cairo::Context> &cr,
                 const std::vector<Point> &points, bool closed, double shift,
                 bool merc) {
  if (points.empty())
    return;
  auto at = [&](std::size_t i) {
    auto p = points[i];
    p.x += shift;
    return p;
  };
  auto midpoint = [merc](Point a, Point b) {
    if (!merc)
      return Point{(a.x + b.x) * .5, (a.y + b.y) * .5};
    const auto latitude = [](double y) {
      return std::atan(std::sinh(std::numbers::pi * (1 - 2 * y))) * 180 /
             std::numbers::pi;
    };
    const double lat = (latitude(a.y) + latitude(b.y)) * .5;
    return Point{(a.x + b.x) * .5,
                 .5 - std::asinh(std::tan(lat * std::numbers::pi / 180)) /
                          (2 * std::numbers::pi)};
  };
  auto quadratic = [&](Point from, Point control, Point end) {
    cr->curve_to(from.x + (control.x - from.x) * 2 / 3,
                 from.y + (control.y - from.y) * 2 / 3,
                 end.x + (control.x - end.x) * 2 / 3,
                 end.y + (control.y - end.y) * 2 / 3, end.x, end.y);
  };
  if (closed) {
    auto current = midpoint(at(points.size() - 1), at(0));
    cr->move_to(current.x, current.y);
    for (std::size_t i = 0; i < points.size(); ++i) {
      const auto end = midpoint(at(i), at((i + 1) % points.size()));
      quadratic(current, at(i), end);
      current = end;
    }
    cr->close_path();
  } else {
    auto current = at(0);
    cr->move_to(current.x, current.y);
    for (std::size_t i = 1; i + 1 < points.size(); ++i) {
      const auto end = midpoint(at(i), at(i + 1));
      quadratic(current, at(i), end);
      current = end;
    }
    const auto end = at(points.size() - 1);
    cr->line_to(end.x, end.y);
  }
}
} // namespace inde::carto

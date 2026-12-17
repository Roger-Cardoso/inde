#pragma once
#include "regional_model.hpp"
#include <cairomm/context.h>
#include <optional>

namespace inde::regional {
struct XY {
  double x{}, y{};
};
struct Camera {
  double x{}, y{}, zoom{1};
};
struct Viewport {
  double x{}, y{}, width{}, height{};
};
struct Transform {
  double scale{}, ox{}, oy{};
  XY screen(Point p) const;
  Point world(XY p) const;
};
Transform transform(const Map &, Camera, Viewport);
bool is_area(Kind);
bool is_point(Kind);
void paint_map(const Cairo::RefPtr<Cairo::Context> &, const Map &, Theme,
               Camera, Viewport, const std::string &selected = {},
               bool vertices = false);
void paint_page(const Cairo::RefPtr<Cairo::Context> &, const Map &, Theme);
void export_map(const Map &, Theme, const std::filesystem::path &);
std::string legend_text(Theme);
double path_length(const Feature &);
std::string xml_escape(const std::string &);
} // namespace inde::regional

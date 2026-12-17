#pragma once
#include <algorithm>
#include <cmath>
#include <gdkmm/rgba.h>
namespace inde::ui {
// A display-only substitution. Callers retain the original authored value.
inline Gdk::RGBA readable_ink(const Gdk::RGBA &ink, const Gdk::RGBA &paper) {
  const auto luminance = [](const Gdk::RGBA &c) {
    const auto linear = [](double v) {
      return v <= .04045 ? v / 12.92 : std::pow((v + .055) / 1.055, 2.4);
    };
    return .2126 * linear(c.get_red()) + .7152 * linear(c.get_green()) +
           .0722 * linear(c.get_blue());
  };
  Gdk::RGBA effective;
  const auto a = ink.get_alpha();
  effective.set_rgba(ink.get_red() * a + paper.get_red() * (1 - a),
                     ink.get_green() * a + paper.get_green() * (1 - a),
                     ink.get_blue() * a + paper.get_blue() * (1 - a), 1);
  const double background = luminance(paper), foreground = luminance(effective);
  if ((std::max(background, foreground) + .05) /
          (std::min(background, foreground) + .05) >=
      4.5)
    return ink;
  return Gdk::RGBA(background > .179 ? "#000000" : "#ffffff");
}
} // namespace inde::ui

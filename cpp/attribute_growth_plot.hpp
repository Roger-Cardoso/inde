#pragma once

#include <array>
#include <cairomm/context.h>
#include <span>

namespace inde::attribute_growth {
void paint_curve(const Cairo::RefPtr<Cairo::Context> &, int width, int height,
                 std::span<const double> samples, const std::array<double, 3> &foreground);
}

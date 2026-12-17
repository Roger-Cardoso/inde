#include "attribute_growth_plot.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <locale>
#include <numeric>
#include <sstream>
#include <vector>

namespace inde::attribute_growth {
namespace {
std::string tick_text(double value, int digits) {
  std::ostringstream stream;
  stream.imbue(std::locale::classic());
  stream << std::fixed << std::setprecision(digits) << value;
  auto text = stream.str();
  std::ranges::replace(text, '.', ',');
  return text;
}
}

void paint_curve(const Cairo::RefPtr<Cairo::Context> &cr, int width, int height,
                 std::span<const double> samples, const std::array<double, 3> &foreground) {
  if (samples.size() < 2 || width < 100 || height < 70)
    return;
  const auto [minimum, maximum] = std::ranges::minmax_element(samples);
  const auto span = *maximum - *minimum;
  const bool flat = span == 0;
  const int decimals = flat ? 2 : static_cast<int>(std::clamp(
      std::ceil(std::log10(3.0) - std::log10(span)) + 1, 2.0, 12.0));
  const double right = width - 12.0, top = 13, bottom = height - 22.0;
  const auto y_for = [&](double value) {
    if (flat) return std::midpoint(top, bottom);
    return bottom - (value - *minimum) / span * (bottom - top);
  };

  cr->save();
  cr->set_font_size(10);
  std::vector<std::pair<double, std::string>> ticks;
  double left = 24;
  const int tick_count = flat ? 1 : 4;
  for (int tick = 0; tick < tick_count; ++tick) {
    const auto value = std::lerp(*minimum, *maximum, tick / 3.0);
    auto label = tick_text(value, decimals);
    Cairo::TextExtents extents{};
    cr->get_text_extents(label, extents);
    left = std::max(left, extents.x_advance + 10);
    ticks.emplace_back(y_for(value), std::move(label));
  }
  if (right - left < 30) {
    cr->restore();
    return;
  }
  const auto ink = [&](double alpha) {
    cr->set_source_rgba(foreground[0], foreground[1], foreground[2], alpha);
  };
  cr->set_line_width(1);
  for (const auto &[y, label] : ticks) {
    ink(0.23);
    cr->move_to(left, y);
    cr->line_to(right, y);
    cr->stroke();
    ink(0.9);
    cr->move_to(2, y + 3);
    cr->show_text(label);
  }
  ink(0.9);
  cr->move_to(left, height - 5.0);
  cr->show_text("0 h");
  const auto end = std::to_string(samples.size() - 1) + " h";
  Cairo::TextExtents extents{};
  cr->get_text_extents(end, extents);
  cr->move_to(std::max(left + 22, right - extents.x_advance), height - 5.0);
  cr->show_text(end);

  if (foreground[0] + foreground[1] + foreground[2] > 1.5)
    cr->set_source_rgb(0.48, 0.71, 0.99);
  else
    cr->set_source_rgb(0.18, 0.42, 0.74);
  cr->set_line_width(2);
  const auto step = std::max<std::size_t>(1, samples.size() / static_cast<std::size_t>(right - left));
  const auto x_for = [&](std::size_t hour) {
    return left + static_cast<double>(hour) / static_cast<double>(samples.size() - 1) * (right - left);
  };
  cr->move_to(left, y_for(samples.front()));
  for (std::size_t start = 1; start < samples.size(); start += step) {
    const auto stop = std::min(start + step, samples.size());
    const auto [low, high] = std::minmax_element(samples.begin() + static_cast<std::ptrdiff_t>(start),
                                              samples.begin() + static_cast<std::ptrdiff_t>(stop));
    for (const auto &sample : {std::min(low, high), std::max(low, high)})
      cr->line_to(x_for(static_cast<std::size_t>(sample - samples.begin())), y_for(*sample));
  }
  cr->line_to(right, y_for(samples.back()));
  cr->stroke();
  cr->restore();
}
}

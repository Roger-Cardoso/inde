#include "editor_contrast.hpp"
#include <array>
#include <iostream>
#include <stdexcept>
using namespace inde::ui;
double luminance(const Gdk::RGBA &c) {
  auto linear = [](double n) {
    return n <= .04045 ? n / 12.92 : std::pow((n + .055) / 1.055, 2.4);
  };
  return .2126 * linear(c.get_red()) + .7152 * linear(c.get_green()) +
         .0722 * linear(c.get_blue());
}
double contrast(const Gdk::RGBA &ink, const Gdk::RGBA &paper) {
  Gdk::RGBA visible;
  const auto a = ink.get_alpha();
  visible.set_rgba(ink.get_red() * a + paper.get_red() * (1 - a),
                   ink.get_green() * a + paper.get_green() * (1 - a),
                   ink.get_blue() * a + paper.get_blue() * (1 - a), 1);
  auto p = luminance(paper), i = luminance(visible);
  return (std::max(p, i) + .05) / (std::min(p, i) + .05);
}
int main() try {
  std::size_t checks = 0;
  for (int r = 0; r <= 8; ++r)
    for (int g = 0; g <= 8; ++g)
      for (int b = 0; b <= 8; ++b) {
        Gdk::RGBA paper;
        paper.set_rgba(float(r) / 8, float(g) / 8, float(b) / 8, 1);
        for (const auto *value :
             {"#000000", "#ffffff", "#18212e", "#e7edf5", "#80a030", "#205abe",
              "#ff9ba5", "rgba(0,0,0,0)", "rgba(255,255,255,0.2)"}) {
          const Gdk::RGBA original(value);
          const auto before = original.to_string();
          const auto shown = readable_ink(original, paper);
          if (contrast(shown, paper) < 4.499)
            throw std::runtime_error("Insufficient display contrast");
          if (original.to_string() != before)
            throw std::runtime_error("Authored color changed");
          if (contrast(original, paper) >= 4.5 && shown != original)
            throw std::runtime_error("Readable color replaced");
          ++checks;
        }
      }
  std::cout << checks
            << " display contrast cases OK; authored values preserved\n";
  return 0;
} catch (const std::exception &e) {
  std::cerr << e.what() << '\n';
  return 1;
}

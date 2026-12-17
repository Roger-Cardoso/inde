#pragma once

#include <vector>

namespace inde::attribute_growth {
struct Regime {
  int hour{};
  double weekly_hours{}, disuse{};
};
struct Parameters {
  int hours{1000};
  double weekly_hours{10}, initial{100}, maximum{500}, inclination{0.005},
      intensity{1.2}, talent{0.1}, proficiency{0.05};
};
std::vector<double> simulate(const Parameters &, std::vector<Regime>);
}

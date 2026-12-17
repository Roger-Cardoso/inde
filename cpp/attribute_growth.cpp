#include "attribute_growth.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

namespace inde::attribute_growth {
std::vector<double> simulate(const Parameters &p, std::vector<Regime> regimes) {
  const std::array nonnegative{p.weekly_hours, p.initial, p.maximum,
                               p.inclination, p.intensity, p.proficiency};
  if (p.hours < 1 || p.hours > 200000 ||
      std::ranges::any_of(nonnegative, [](double v) { return !std::isfinite(v) || v < 0; }) ||
      p.weekly_hours > 168 || p.initial > p.maximum ||
      !std::isfinite(p.talent) || p.talent < -1)
    throw std::runtime_error("Confira o horizonte, a carga semanal e os limites do atributo.");

  std::ranges::sort(regimes, {}, &Regime::hour);
  int previous = 0;
  for (const auto &regime : regimes) {
    if (regime.hour <= previous || regime.hour > p.hours ||
        !std::isfinite(regime.weekly_hours) || regime.weekly_hours < 0 ||
        regime.weekly_hours > 168 || !std::isfinite(regime.disuse) || regime.disuse < 0)
      throw std::runtime_error("Use uma hora distinta dentro do horizonte para cada regime.");
    previous = regime.hour;
  }

  std::vector<double> result(static_cast<std::size_t>(p.hours) + 1, p.initial);
  if (p.initial == p.maximum)
    return result;
  double current = p.initial;
  double load = p.weekly_hours;
  double disuse = 0;
  auto next = regimes.begin();
  for (int hour = 1; hour <= p.hours; ++hour) {
    if (next != regimes.end() && next->hour == hour) {
      load = next->weekly_hours;
      disuse = next->disuse;
      ++next;
    }
    const auto talent = std::max(0.0, 1 + p.talent * (1 - current / p.maximum));
    const auto proficiency = 1 + p.proficiency * hour / p.hours;
    const auto inclination = p.inclination * (hour >= 0.4 * p.hours ? 1.5 : 1.0);
    const auto growth = std::min(p.maximum - current,
        (p.maximum - current) * inclination * p.intensity * (load / 168) * talent * proficiency);
    const auto decline = load < p.weekly_hours
        ? std::min(current - p.initial, disuse * (1 - load / p.weekly_hours) * talent) : 0.0;
    current = std::clamp(current + (growth - decline), p.initial, p.maximum);
    if (!std::isfinite(current))
      throw std::runtime_error("O cálculo excedeu a faixa numérica. Reduza os parâmetros.");
    result[static_cast<std::size_t>(hour)] = current;
  }
  return result;
}
}

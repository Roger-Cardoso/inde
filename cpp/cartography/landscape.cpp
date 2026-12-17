#include "landscape.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>
namespace inde::carto {
namespace {
double ramp(double a, double b, double x) {
  const double t = std::clamp((x-a)/(b-a), 0., 1.);
  return t*t*(3-2*t);
}
std::uint32_t hash(int x, int y) {
  auto h = static_cast<std::uint32_t>(x)*0x9e3779b9U ^
           static_cast<std::uint32_t>(y)*0x85ebca6bU;
  h ^= h >> 16; h *= 0x7feb352dU; h ^= h >> 15;
  return h;
}
}
std::array<double, 3> landscape_colour(const BiomeAppearance &a, double u,
    double v, double pixels, double radius_m, double sample_pixels) {
  u -= std::floor(u);
  const int nx = std::max(4, static_cast<int>(std::round(
      2*std::numbers::pi*radius_m/(1000*a.scale_km))));
  const int ny = std::max(2, nx/2);
  const double gx = u*nx, gy = std::clamp(v, 0., 1.)*ny;
  const int ix = static_cast<int>(std::floor(gx)),
            iy = static_cast<int>(std::floor(gy));
  const auto h = hash(ix, iy);
  const double px = gx-ix-.5 + (static_cast<double>(h&255)/255-.5)*.3,
               py = gy-iy-.5 + (static_cast<double>((h>>8)&255)/255-.5)*.3;
  const double visibility = ramp(4, 14, pixels/nx/sample_pixels);
  const double aa = std::clamp(nx/pixels*sample_pixels, .008, .25);
  double distance = std::hypot(px, py)-.24;
  if (a.formation == "conifer")
    distance = std::max(std::abs(px)*.9 + py*.45-.18, -py-.30);
  else if (a.formation == "grass")
    distance = std::max(std::abs(px+py*.3)-.025, std::abs(py)-.20);
  else if (a.formation == "crystal")
    distance = std::abs(px)*.8+std::abs(py)*.65-.22;
  else if (a.formation == "wetland")
    distance = std::max(std::abs(py-.07*std::sin(px*15))-.025,
                        std::abs(px)-.32);
  else if (a.formation == "bare")
    distance = std::hypot(px, py)-.035;
  const bool occupied = static_cast<double>((h>>16)&65535)/65535 < a.density;
  const double symbol = occupied ? (1-ramp(-aa, aa, distance))*visibility : 0;
  // Periodic world-space modulation remains continuous across the dateline.
  const double broad = std::sin(u*std::numbers::pi*12)*
                       std::cos(v*std::numbers::pi*10);
  const double shade = broad*a.variation*.22;
  const double cover = std::clamp(a.density*.52+symbol*.30, 0., .9);
  std::array<double, 3> rgb{};
  for (std::size_t c=0; c<3; ++c) {
    const auto shift = static_cast<unsigned>((2-c)*8);
    const double ground = ((a.ground>>shift)&255)/255.,
                 vegetation = ((a.vegetation>>shift)&255)/255.;
    rgb[c] = std::clamp(ground+(vegetation-ground)*cover+shade-symbol*.035,0.,1.);
  }
  return rgb;
}
} // namespace inde::carto

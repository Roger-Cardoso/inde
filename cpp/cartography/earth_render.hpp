#pragma once

#include "earth_archive.hpp"
#include <cairomm/context.h>

namespace inde::carto {
struct EarthViewport {
  EarthPoint center;
  double scale{}, width{}, height{};
  int zoom{};

  EarthBox bounds(double halo = 0) const;
  EarthPoint pixel(EarthPoint p, int wrap) const;
  EarthPoint world(double x, double y) const;
};
EarthViewport earth_viewport(double latitude, double longitude, double zoom, int width, int height);

struct EarthDisplay {
  unsigned layers{};
  int biome{};
  bool adm2{true};
};

void paint_earth(const Cairo::RefPtr<Cairo::Context> &, const EarthViewport &,
                 const EarthFrame &, const EarthDisplay &);
const EarthFeature *pick_earth(const EarthViewport &, const EarthFrame &,
                               const EarthDisplay &, double x, double y);
}

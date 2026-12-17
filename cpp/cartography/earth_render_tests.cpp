#include "earth_render.hpp"
#include <cairomm/surface.h>
#include <cstring>
#include <iostream>
#include <stdexcept>

namespace {
using namespace inde::carto;

void require(bool condition, const char *message) {
  if (!condition) throw std::runtime_error(message);
}

std::uint32_t pixel(const Cairo::RefPtr<Cairo::ImageSurface> &image, int x, int y) {
  image->flush();
  std::uint32_t color{};
  std::memcpy(&color, image->get_data() + y * image->get_stride() + x * 4, sizeof(color));
  return color & 0xffffff;
}

void large_paths() {
  const auto camera = earth_viewport(0, 0, 19, 80, 80);
  const auto a = camera.world(-30000000, -30000000);
  const auto b = camera.world(60000000, 60000000);
  const EarthBox bounds{a.x, a.y, b.x, b.y};
  auto block = std::make_shared<EarthBlock>();
  block->push_back({bounds, EarthStyle::Land, 0, 0, {}, {}, {{a, {b.x, a.y}, b, {a.x, b.y}, a}}});
  block->push_back({bounds, EarthStyle::River, 10, 4, "Rio", {}, {{a, b}}});
  const auto hydro = theme_bit(MapTheme::Hydro);
  const EarthFrame frame{{block}, hydro};
  const auto image = Cairo::ImageSurface::create(Cairo::Surface::Format::ARGB32, 80, 80);
  const auto cr = Cairo::Context::create(image);
  paint_earth(cr, camera, frame, {hydro, 0, true});
  require(pixel(image, 10, 55) == 0xfdf9f1, "Polígono distante perdeu o preenchimento.");
  require(pixel(image, 40, 40) != 0xfdf9f1, "Traçado distante desapareceu no zoom 19.");
  const auto *river = pick_earth(camera, frame, {hydro, 0, true}, 40, 40);
  require(river && river->name == "Rio", "Traçado visível deixou de ser consultável.");
  paint_earth(cr, camera, frame, {});
  require(pixel(image, 40, 40) == 0xfdf9f1 && !pick_earth(camera, frame, {}, 40, 40),
          "Camada oculta ainda é desenhada ou consultada.");
}

void visible_labels() {
  const auto camera = earth_viewport(0, 0, 12, 280, 100);
  const auto point = [&](double x, double y) {
    const auto p = camera.world(x, y);
    return EarthBox{p.x, p.y, p.x, p.y};
  };
  auto block = std::make_shared<EarthBlock>();
  block->push_back({point(120, 50), EarthStyle::Place, 4, 0, "Livramento de Nossa Senhora", {}, {}});
  block->push_back({point(135, 50), EarthStyle::Place, 9, 0, "Localidade sobreposta", {}, {}});
  const EarthDisplay places{theme_bit(MapTheme::Places), 0, true};
  const EarthFrame frame{{block}, places.layers};
  const auto *label = pick_earth(camera, frame, places, 155, 50);
  require(label && label->value == 4, "Clique no texto selecionou localidade suprimida.");
  require(!pick_earth(camera, frame, {}, 155, 50), "Localidades ocultas ainda respondem ao clique.");
}
}

int main() {
  try {
    large_paths();
    visible_labels();
    return 0;
  } catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

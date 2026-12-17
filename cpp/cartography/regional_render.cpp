#include "regional_render.hpp"
#include "inde/project/manifest.hpp"
#include <algorithm>
#include <cairomm/surface.h>
#include <cmath>
#include <fstream>
#include <glib.h>
#include <iomanip>
#include <numbers>
#include <sstream>
#include <stdexcept>

namespace inde::regional {
namespace {
using CR = Cairo::RefPtr<Cairo::Context>;
struct Color {
  double r, g, b;
};
void ink(const CR &cr, Color c, double alpha = 1) {
  cr->set_source_rgba(c.r, c.g, c.b, alpha);
}
constexpr Color paper{.96, .94, .87}, foreground{.15, .20, .24},
    water{.08, .39, .52}, purple{.48, .25, .51};
std::string number(double v, int digits = 1) {
  std::ostringstream s;
  s.imbue(std::locale::classic());
  s << std::fixed << std::setprecision(digits) << v;
  return s.str();
}
std::string fit(const CR &cr, std::string s, double width) {
  const auto too_wide = [&](const std::string &v) {
    cairo_text_extents_t e{};
    cairo_text_extents(cr->cobj(), v.c_str(), &e);
    return e.x_advance > width;
  };
  if (!too_wide(s))
    return s;
  while (!s.empty() && too_wide(s + "…")) {
    const auto *p = g_utf8_find_prev_char(s.data(), s.data() + s.size());
    s.resize(p ? static_cast<std::size_t>(p - s.data()) : 0);
  }
  return s + "…";
}
void text(const CR &cr, double x, double y, const std::string &s,
          double size = 13, double max_width = 10000) {
  cr->set_font_size(size);
  cr->move_to(x, y);
  ink(cr, foreground);
  cr->show_text(fit(cr, s, max_width));
}
void outline(const CR &cr, const Feature &f, Transform t) {
  cr->begin_new_path();
  for (const auto &path : f.paths) {
    bool first = true;
    for (auto p : path) {
      const auto v = t.screen(p);
      if (first) {
        cr->move_to(v.x, v.y);
        first = false;
      } else
        cr->line_to(v.x, v.y);
    }
    if (is_area(f.kind))
      cr->close_path();
  }
}
void hatches(const CR &cr, const Feature &f, Transform t, bool territory) {
  cr->save();
  outline(cr, f, t);
  cr->clip();
  ink(cr, territory ? purple : Color{.43, .36, .25}, territory ? .30 : .28);
  cr->set_line_width(1);
  const auto a = t.screen({0, 0}), b = t.screen({2000000, 2000000});
  const double left = std::max(-2000., a.x), right = std::min(4000., b.x),
               top = std::max(-2000., b.y), bottom = std::min(4000., a.y);
  if (right > left && bottom > top)
    for (double x = left - (bottom - top); x < right;
         x += territory ? 14. : 22.) {
      cr->move_to(x, top);
      cr->line_to(x + bottom - top, bottom);
    }
  cr->stroke();
  cr->restore();
}
int order(Kind k) {
  return k == Kind::Ridge       ? 0
         : k == Kind::Territory ? 1
         : k == Kind::River     ? 2
         : k == Kind::Road      ? 3
         : k == Kind::Bridge    ? 4
                                : 5;
}
void feature(const CR &cr, const Feature &f, Theme theme, Transform t) {
  const bool hydro = theme == Theme::Hydrography,
             political = theme == Theme::Political;
  cr->save();
  cr->set_line_join(Cairo::Context::LineJoin::ROUND);
  cr->set_line_cap(Cairo::Context::LineCap::ROUND);
  outline(cr, f, t);
  if (is_area(f.kind)) {
    const bool territory = f.kind == Kind::Territory;
    ink(cr, territory ? purple : Color{.57, .49, .33},
        territory ? (political ? .17 : .025) : (hydro ? .045 : .17));
    cr->fill_preserve();
    ink(cr, territory ? purple : Color{.43, .37, .27},
        territory ? (political ? .9 : .25) : .48);
    cr->set_line_width(territory && political ? 2 : 1);
    if (territory)
      cr->set_dash(std::vector<double>{7, 5}, 0);
    cr->stroke();
    cr->unset_dash();
    if ((territory && political) || (!territory && !hydro))
      hatches(cr, f, t, territory);
  } else if (f.kind == Kind::River) {
    ink(cr, {.89, .96, .94});
    cr->set_line_width(hydro ? 9 : 7);
    cr->stroke_preserve();
    ink(cr, water);
    cr->set_line_width(hydro ? 5 : 3.2);
    cr->stroke();
    if (hydro)
      for (const auto &path : f.paths)
        for (std::size_t i = 1; i < path.size(); i += 2) {
          auto a = t.screen(path[i - 1]), b = t.screen(path[i]);
          const double angle = std::atan2(b.y - a.y, b.x - a.x),
                       x = (a.x + b.x) / 2, y = (a.y + b.y) / 2;
          cr->move_to(x - 7 * std::cos(angle - .6),
                      y - 7 * std::sin(angle - .6));
          cr->line_to(x, y);
          cr->line_to(x - 7 * std::cos(angle + .6),
                      y - 7 * std::sin(angle + .6));
          cr->set_line_width(2);
          cr->stroke();
        }
  } else if (f.kind == Kind::Road) {
    ink(cr, {.99, .98, .92});
    cr->set_line_width(hydro ? 4 : 7);
    cr->stroke_preserve();
    ink(cr, hydro ? Color{.56, .55, .48} : Color{.65, .39, .16});
    cr->set_line_width(hydro ? 1.3 : 2.8);
    cr->stroke();
  } else {
    auto p = t.screen(f.paths.front().front());
    if (f.kind == Kind::City) {
      ink(cr, {1, .99, .94});
      cr->arc(p.x, p.y, 8, 0, 2 * std::numbers::pi);
      cr->fill_preserve();
      ink(cr, foreground);
      cr->set_line_width(2.4);
      cr->stroke();
      cr->arc(p.x, p.y, 3, 0, 2 * std::numbers::pi);
      cr->fill();
    } else {
      ink(cr, {.99, .98, .93});
      cr->rectangle(p.x - 12, p.y - 6, 24, 12);
      cr->fill();
      ink(cr, {.38, .25, .16});
      cr->set_line_width(2.6);
      for (double dy : {-5., 5.}) {
        cr->move_to(p.x - 12, p.y + dy);
        cr->line_to(p.x + 12, p.y + dy);
      }
      cr->stroke();
      for (double dx : {-10., 10.}) {
        cr->move_to(p.x + dx, p.y - 8);
        cr->line_to(p.x + dx, p.y + 8);
      }
      cr->stroke();
    }
  }
  cr->restore();
}
Point label_anchor(const Feature &f) {
  if (is_point(f.kind))
    return f.paths.front().front();
  if (f.kind == Kind::River)
    return f.paths.front().at(1);
  if (f.kind == Kind::Road)
    return f.paths.front().at(1);
  std::int64_t x{}, y{};
  for (auto p : f.paths.front()) {
    x += p.x;
    y += p.y;
  }
  const auto n = static_cast<std::int64_t>(f.paths.front().size());
  return {x / n, y / n};
}
} // namespace
bool is_area(Kind k) { return k == Kind::Ridge || k == Kind::Territory; }
bool is_point(Kind k) { return k == Kind::City || k == Kind::Bridge; }
XY Transform::screen(Point p) const {
  return {ox + static_cast<double>(p.x) * scale,
          oy - static_cast<double>(p.y) * scale};
}
Point Transform::world(XY p) const {
  return {std::llround((p.x - ox) / scale), std::llround((oy - p.y) / scale)};
}
Transform transform(const Map &m, Camera c, Viewport v) {
  if (v.width < 1 || v.height < 1 || !std::isfinite(c.zoom) || c.zoom < 1 ||
      c.zoom > 16 || !std::isfinite(c.x) || !std::isfinite(c.y))
    throw std::runtime_error("Vista regional inválida.");
  const double scale = std::min(v.width / static_cast<double>(m.width_m),
                                v.height / static_cast<double>(m.height_m)) *
                       c.zoom;
  return {scale, v.x + v.width / 2 - c.x * scale,
          v.y + v.height / 2 + c.y * scale};
}
double path_length(const Feature &f) {
  double n{};
  for (const auto &p : f.paths)
    for (std::size_t i = 1; i < p.size(); ++i)
      n += std::hypot(static_cast<double>(p[i].x - p[i - 1].x),
                      static_cast<double>(p[i].y - p[i - 1].y));
  return n;
}
std::string legend_text(Theme t) {
  return theme_name(t) +
         "\n● Cidade   ═ Ponte\nAzul: curso e sentido declarados do rio\nOcre: "
         "estrada declarada\nHachuras castanhas: área ilustrativa de "
         "serra\nHachuras violetas: reivindicações sobrepostas\nControle e "
         "administração não declarados.\n\nCoordenadas locais em metros.\nSem "
         "vínculo planetário ou corte temporal.";
}
void paint_map(const CR &cr, const Map &m, Theme theme, Camera camera,
               Viewport v, const std::string &selected, bool vertices) {
  const auto t = transform(m, camera, v);
  cr->save();
  cr->rectangle(v.x, v.y, v.width, v.height);
  cr->clip();
  ink(cr, paper);
  cr->paint();
  cr->save();
  const auto a = t.screen({0, m.height_m}), b = t.screen({m.width_m, 0});
  cr->rectangle(a.x, a.y, b.x - a.x, b.y - a.y);
  ink(cr, {.91, .90, .82});
  cr->fill();
  ink(cr, {.98, .97, .91});
  cr->rectangle(a.x, a.y, b.x - a.x, b.y - a.y);
  cr->fill();
  cr->rectangle(a.x, a.y, b.x - a.x, b.y - a.y);
  cr->clip();
  ink(cr, {.50, .53, .48}, .14);
  cr->set_line_width(.7);
  for (std::int64_t x = 0; x <= m.width_m; x += 10000) {
    const auto p = t.screen({x, 0}), q = t.screen({x, m.height_m});
    cr->move_to(p.x, p.y);
    cr->line_to(q.x, q.y);
  }
  for (std::int64_t y = 0; y <= m.height_m; y += 10000) {
    const auto p = t.screen({0, y}), q = t.screen({m.width_m, y});
    cr->move_to(p.x, p.y);
    cr->line_to(q.x, q.y);
  }
  cr->stroke();
  std::vector<const Feature *> features;
  for (const auto &f : m.features)
    features.push_back(&f);
  std::stable_sort(features.begin(), features.end(), [](auto *x, auto *y) {
    return order(x->kind) < order(y->kind);
  });
  for (auto *f : features)
    feature(cr, *f, theme, t);
  for (auto *f : features) {
    if (f->kind == Kind::Territory && theme != Theme::Political)
      continue;
    if (f->kind == Kind::Ridge && theme == Theme::Hydrography)
      continue;
    auto p = t.screen(label_anchor(*f));
    p.x += is_point(f->kind) ? 12 : 0;
    p.y += f->kind == Kind::Bridge ? 26 : -12;
    const double size = f->kind == Kind::City ? 15 : 12;
    cr->set_font_size(size);
    cr->move_to(p.x, p.y);
    cr->text_path(fit(cr, f->name, 240));
    ink(cr, {.99, .98, .93}, .96);
    cr->set_line_width(4);
    cr->stroke_preserve();
    ink(cr, foreground);
    cr->fill();
  }
  for (auto *f : features)
    if (f->id == selected) {
      outline(cr, *f, t);
      ink(cr, {.83, .27, .14});
      cr->set_line_width(2);
      cr->set_dash(std::vector<double>{4, 4}, 0);
      cr->stroke();
      cr->unset_dash();
      for (const auto &path : f->paths)
        for (auto xy : path)
          if (vertices || is_point(f->kind)) {
            auto p = t.screen(xy);
            cr->arc(p.x, p.y, vertices ? 5 : 10, 0, 2 * std::numbers::pi);
            ink(cr, {1, 1, 1});
            cr->fill_preserve();
            ink(cr, {.83, .27, .14});
            cr->set_line_width(2);
            cr->stroke();
          }
    }
  cr->restore();
  const double desired = 125 / t.scale,
               base = std::pow(10., std::floor(std::log10(desired))),
               rounded = (desired / base >= 5   ? 5
                          : desired / base >= 2 ? 2
                                                : 1) *
                         base;
  const double sx = v.x + 22, sy = v.y + v.height - 30;
  ink(cr, {.99, .98, .93}, .95);
  cr->rectangle(sx - 10, sy - 22, rounded * t.scale + 85, 43);
  cr->fill();
  ink(cr, foreground);
  cr->set_line_width(2);
  cr->move_to(sx, sy);
  cr->line_to(sx + rounded * t.scale, sy);
  cr->move_to(sx, sy - 5);
  cr->line_to(sx, sy + 5);
  cr->move_to(sx + rounded * t.scale, sy - 5);
  cr->line_to(sx + rounded * t.scale, sy + 5);
  cr->stroke();
  text(cr, sx, sy - 9,
       number(rounded / 1000, rounded < 1000 ? 2 : 0) + " km · escala local",
       11);
  cr->restore();
}
void paint_page(const CR &cr, const Map &m, Theme theme) {
  ink(cr, {1, 1, 1});
  cr->paint();
  text(cr, 50, 48, "INDE  /  ATLAS REGIONAL", 13);
  text(cr, 50, 94, m.name, 32, 1240);
  text(cr, 51, 121, theme_name(theme) + " · mapa autoral · referencial local",
       15);
  const Viewport v{50, 150, 960, 740};
  paint_map(cr, m, theme,
            {static_cast<double>(m.width_m) / 2,
             static_cast<double>(m.height_m) / 2, 1},
            v);
  ink(cr, {.72, .73, .68});
  cr->set_line_width(1);
  cr->rectangle(v.x, v.y, v.width, v.height);
  cr->stroke();
  text(cr, 1040, 177, "LEGENDA E ELEMENTOS", 13);
  auto features = m.features;
  std::stable_sort(features.begin(), features.end(),
                   [](const auto &a, const auto &b) {
                     return static_cast<int>(a.kind) < static_cast<int>(b.kind);
                   });
  double y = 215;
  for (const auto &f : features) {
    Feature symbol = f;
    if (is_point(f.kind))
      symbol.paths = {{{0, 0}}};
    else if (is_area(f.kind))
      symbol.paths = {{{-9, -4}, {9, -4}, {9, 4}, {-9, 4}}};
    else
      symbol.paths = {{{-10, 0}, {10, 0}}};
    feature(cr, symbol, theme, {1, 1048, y - 4});
    text(cr, 1070, y, kind_name(f.kind), 11, 280);
    text(cr, 1040, y + 23, f.name, 14, 310);
    if (f.kind == Kind::River)
      text(cr, 1040, y + 43,
           theme == Theme::Hydrography ? "Setas: sentido autoral do curso"
                                       : "Curso declarado pelo autor",
           11, 310);
    if (f.kind == Kind::Territory) {
      std::istringstream words(f.note);
      std::string word, line;
      double row = y + 43;
      cr->set_font_size(11);
      while (words >> word) {
        const auto next = line.empty() ? word : line + " " + word;
        if (fit(cr, next, 300) != next && !line.empty()) {
          text(cr, 1040, row, line, 11, 310);
          row += 16;
          line = word;
        } else
          line = next;
      }
      if (!line.empty())
        text(cr, 1040, row, line, 11, 310);
    }
    if (f.kind == Kind::Ridge)
      text(cr, 1040, y + 43, "Hachuras ilustrativas, sem cotas", 11, 310);
    y += f.kind == Kind::Territory ? 120 : 76;
  }
  ink(cr, foreground);
  cr->set_line_width(1.8);
  cr->move_to(1047, 766);
  cr->line_to(1047, 746);
  cr->line_to(1042, 752);
  cr->move_to(1047, 746);
  cr->line_to(1052, 752);
  cr->stroke();
  text(cr, 1065, 765, "Eixo Y do referencial local", 12, 285);
  text(cr, 1040, 795, "Sem vínculo planetário neste corte.", 11, 310);
  text(cr, 1040, 818, "Sem inferência de soberania,", 11, 310);
  text(cr, 1040, 838, "acesso ou tempo de viagem.", 11, 310);
  text(cr, 50, 930,
       "Referencial de " + number(static_cast<double>(m.width_m) / 1000, 0) +
           " × " + number(static_cast<double>(m.height_m) / 1000, 0) +
           " km · revisão " + std::to_string(m.revision) +
           " · dados declarados pelo autor",
       12, 1300);
  text(cr, 50, 956,
       "Exportação do mapa inteiro na leitura escolhida. A apresentação "
       "preserva as identidades do Projeto.",
       11, 1300);
}
std::string xml_escape(const std::string &s) {
  std::string r;
  for (unsigned char c : s) {
    if (c < 32 && c != '\n' && c != '\t')
      continue;
    switch (c) {
    case '&':
      r += "&amp;";
      break;
    case '<':
      r += "&lt;";
      break;
    case '>':
      r += "&gt;";
      break;
    case '\"':
      r += "&quot;";
      break;
    case '\'':
      r += "&apos;";
      break;
    default:
      r += static_cast<char>(c);
    }
  }
  return r;
}
void export_map(const Map &m, Theme theme, const std::filesystem::path &path) {
  if (m.features.empty())
    throw std::runtime_error("Mapa sem elementos para exportar.");
  if (m.features.size() > 6)
    throw std::runtime_error("A prancha desta demonstração aceita até seis "
                             "elementos; nada foi exportado parcialmente.");
  for (const auto &f : m.features)
    validate(m, f);
  const auto ext = path.extension().string();
  if (ext != ".svg" && ext != ".png" && ext != ".pdf")
    throw std::runtime_error("Escolha SVG, PNG ou PDF.");
  const auto temporary = path.parent_path() / (path.filename().string() +
                                               ".part-" + project::new_uuid());
  try {
    if (ext == ".png") {
      auto s = Cairo::ImageSurface::create(Cairo::Surface::Format::ARGB32, 2800,
                                           1980);
      auto cr = Cairo::Context::create(s);
      cr->scale(2, 2);
      paint_page(cr, m, theme);
      s->write_to_png(temporary.string());
      s->finish();
    } else {
      Cairo::RefPtr<Cairo::Surface> s;
      const double scale = ext == ".pdf" ? 841.89 / 1400. : 1;
      if (ext == ".pdf")
        s = Cairo::PdfSurface::create(temporary.string(), 1400 * scale,
                                      990 * scale);
      else
        s = Cairo::SvgSurface::create(temporary.string(), 1400, 990);
      auto cr = Cairo::Context::create(s);
      cr->scale(scale, scale);
      paint_page(cr, m, theme);
      cr->show_page();
      s->finish();
      if (ext == ".svg") {
        std::ifstream in(temporary);
        std::string body((std::istreambuf_iterator<char>(in)), {});
        in.close();
        const auto start = body.find("<svg"), end = body.find('>', start);
        if (start == std::string::npos || end == std::string::npos)
          throw std::runtime_error("SVG gerado inválido.");
        std::string metadata =
            "\n<title>" + xml_escape(m.name) + " — " +
            xml_escape(theme_name(theme)) +
            "</title><desc>Mapa inteiro em coordenadas locais, metros. " +
            xml_escape(legend_text(theme)) +
            "</desc>\n<metadata><inde-map xmlns=\"urn:inde:regional-map:1\" "
            "id=\"" +
            xml_escape(m.id) + "\" revision=\"" + std::to_string(m.revision) +
            "\" frame=\"local-metres\">";
        for (const auto &f : m.features)
          metadata += "<feature id=\"" + xml_escape(f.id) + "\" entity=\"" +
                      xml_escape(f.entity_id) + "\" name=\"" +
                      xml_escape(f.name) + "\" kind=\"" +
                      xml_escape(kind_name(f.kind)) + "\"/>";
        metadata += "</inde-map></metadata>\n";
        body.insert(end + 1, metadata);
        std::ofstream out(temporary, std::ios::trunc);
        out << body;
        if (!out)
          throw std::runtime_error(
              "Não foi possível escrever metadados do SVG.");
      }
    }
    std::filesystem::rename(temporary, path);
  } catch (...) {
    std::error_code error;
    std::filesystem::remove(temporary, error);
    throw;
  }
}
} // namespace inde::regional

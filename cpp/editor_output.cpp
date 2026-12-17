#include "editor_output.hpp"
#include "literary_projection.hpp"
#include "object_math_native.hpp"
#include "object_publication.hpp"
#include <algorithm>
#include <cairo-pdf.h>
#include <cmath>
#include <fstream>
#include <glibmm/ustring.h>
#include <pango/pangocairo.h>
#include <set>
namespace inde::editor {
namespace {
using V = Value;
using publication::literary::escape_html;
void need(bool ok, const char *message) {
  if (!ok)
    throw std::runtime_error(message);
}
std::string slice(const std::string &text, std::size_t a, std::size_t b) {
  Glib::ustring u(text);
  need(a <= b && b <= u.size(), "Intervalo de saída inválido.");
  return u.substr(a, b - a).raw();
}
std::string dec(double v) { return persistence::json::serialize(V(v)); }
void color(cairo_t *cr, const std::string &s, double opacity = 1) {
  if (s == "transparent") {
    cairo_set_source_rgba(cr, 0, 0, 0, 0);
    return;
  }
  auto n = [&](std::size_t p) {
    return std::stoi(s.substr(p, 2), nullptr, 16) / 255.;
  };
  cairo_set_source_rgba(cr, n(1), n(3), n(5),
                        (s.size() == 9 ? n(7) : 1) * opacity);
}
struct Layout {
  PangoLayout *value{};
  explicit Layout(cairo_t *cr) : value(pango_cairo_create_layout(cr)) {
    pango_cairo_context_set_resolution(pango_layout_get_context(value), 72);
  }
  ~Layout() { g_object_unref(value); }
};
struct Painter {
  PaperOutput out;
  const Design &design;
  cairo_t *cr{};
  double y{};
  int page{};
  Painter(const Design &d) : design(d) {
    out.profile = d.paper;
    next();
  }
  ~Painter() {
    if (cr)
      cairo_destroy(cr);
  }
  double width() const {
    return design.paper.width - design.paper.left - design.paper.right;
  }
  double bottom() const { return design.paper.height - design.paper.bottom; }
  void simple(const std::string &text, double x, double at, double size,
              double width) {
    Layout layout(cr);
    auto *font =
        pango_font_description_from_string(("Serif " + dec(size)).c_str());
    pango_layout_set_font_description(layout.value, font);
    pango_font_description_free(font);
    pango_layout_set_width(layout.value, static_cast<int>(width * PANGO_SCALE));
    pango_layout_set_text(layout.value, text.data(),
                          static_cast<int>(text.size()));
    cairo_set_source_rgb(cr, .15, .15, .15);
    cairo_move_to(cr, x, at);
    pango_cairo_show_layout(cr, layout.value);
  }
  void next() {
    if (cr) {
      cairo_destroy(cr);
      cr = nullptr;
    }
    need(out.pages.size() < 2000, "A saída excedeu 2.000 páginas.");
    cairo_rectangle_t box{0, 0, design.paper.width, design.paper.height};
    auto *surface =
        cairo_recording_surface_create(CAIRO_CONTENT_COLOR_ALPHA, &box);
    need(cairo_surface_status(surface) == CAIRO_STATUS_SUCCESS,
         "Falha ao compor a página.");
    out.pages.emplace_back(surface, cairo_surface_destroy);
    cr = cairo_create(surface);
    ++page;
    y = design.paper.top;
    cairo_set_source_rgb(cr, 1, 1, 1);
    cairo_paint(cr);
    simple(design.paper.header, design.paper.left,
           std::max(5., design.paper.top - 28), 9, width());
    auto footer = design.paper.footer;
    if (design.paper.numbers) {
      if (!footer.empty())
        footer += " · ";
      footer += std::to_string(page);
    }
    simple(footer, design.paper.left,
           design.paper.height - design.paper.bottom + 18, 9, width());
  }
  void paragraph(const std::string &text, const Properties &p,
                 std::size_t source_first = 0,
                 const project::Document *doc = nullptr, double x = -1,
                 double available = -1, bool advance = true) {
    if (x < 0)
      x = design.paper.left;
    if (available < 0)
      available = width();
    if (flag(p, "page_before") && y > design.paper.top)
      next();
    y += number(p, "p_before") * .75;
    const double left = number(p, "p_indent_left") * .75,
                 right = number(p, "p_indent_right") * .75;
    Layout layout(cr);
    const auto family = editor::text(p, "font_family").empty()
                            ? "Serif"
                            : editor::text(p, "font_family");
    const auto size = number(p, "font_size") > 0 ? number(p, "font_size") : 12;
    auto *font =
        pango_font_description_from_string((family + " " + dec(size)).c_str());
    if (flag(p, "bold"))
      pango_font_description_set_weight(font, PANGO_WEIGHT_BOLD);
    if (flag(p, "italic"))
      pango_font_description_set_style(font, PANGO_STYLE_ITALIC);
    pango_layout_set_font_description(layout.value, font);
    pango_font_description_free(font);
    pango_layout_set_width(
        layout.value,
        std::max(PANGO_SCALE,
                 static_cast<int>((available - left - right) * PANGO_SCALE)));
    pango_layout_set_indent(
        layout.value,
        static_cast<int>(number(p, "p_first_line") * .75 * PANGO_SCALE));
    pango_layout_set_wrap(layout.value, PANGO_WRAP_WORD_CHAR);
    pango_layout_set_text(layout.value, text.data(),
                          static_cast<int>(text.size()));
    const auto align = editor::text(p, "p_align");
    pango_layout_set_alignment(layout.value,
                               align == "right"    ? PANGO_ALIGN_RIGHT
                               : align == "center" ? PANGO_ALIGN_CENTER
                                                   : PANGO_ALIGN_LEFT);
    pango_layout_set_justify(layout.value, align == "justify");
    PangoTabArray *tabs = pango_tab_array_new(1, true);
    pango_tab_array_set_tab(tabs, 0, PANGO_TAB_LEFT,
                            static_cast<int>(number(p, "p_tab") * .75));
    pango_layout_set_tabs(layout.value, tabs);
    pango_tab_array_free(tabs);
    if (doc) {
      auto *attrs = pango_attr_list_new();
      const Glib::ustring u(text);
      for (const auto &span : doc->formatting) {
        const auto a = std::max(source_first, span.start_offset),
                   b = std::min(source_first + u.size(), span.end_offset);
        if (a >= b)
          continue;
        PangoAttribute *attr = nullptr;
        using S = project::DocumentTextStyle;
        if (span.style == S::Bold)
          attr = pango_attr_weight_new(PANGO_WEIGHT_BOLD);
        else if (span.style == S::Italic)
          attr = pango_attr_style_new(PANGO_STYLE_ITALIC);
        else if (span.style == S::Underline)
          attr = pango_attr_underline_new(PANGO_UNDERLINE_SINGLE);
        else if (span.style == S::Strikethrough)
          attr = pango_attr_strikethrough_new(true);
        else if (span.style == S::FontFamily)
          attr = pango_attr_family_new(span.value.c_str());
        else if (span.style == S::FontSize) {
          try {
            attr = pango_attr_size_new(
                static_cast<int>(std::stod(span.value) * PANGO_SCALE));
          } catch (...) {
          }
        }
        if (attr) {
          attr->start_index =
              static_cast<guint>(u.substr(0, a - source_first).bytes());
          attr->end_index =
              static_cast<guint>(u.substr(0, b - source_first).bytes());
          pango_attr_list_insert(attrs, attr);
        }
      }
      pango_layout_set_attributes(layout.value, attrs);
      pango_attr_list_unref(attrs);
    }
    const std::string ink = editor::text(p, "ink") == "transparent"
                                ? "#20252b"
                                : editor::text(p, "ink");
    color(cr, ink);
    const int count = pango_layout_get_line_count(layout.value);
    const double linefactor = number(p, "p_line");
    std::vector<double> heights, origins, ascents;
    auto *iterator = pango_layout_get_iter(layout.value);
    double total = 0;
    for (int i = 0; i < count; ++i) {
      PangoRectangle logical{};
      pango_layout_iter_get_line_extents(iterator, nullptr, &logical);
      origins.push_back(logical.x / static_cast<double>(PANGO_SCALE));
      ascents.push_back((pango_layout_iter_get_baseline(iterator) - logical.y) /
                        static_cast<double>(PANGO_SCALE));
      if (i + 1 < count)
        pango_layout_iter_next_line(iterator);
      const double h =
          std::max(size, logical.height / static_cast<double>(PANGO_SCALE)) *
          linefactor;
      heights.push_back(h);
      total += h;
    }
    pango_layout_iter_free(iterator);
    if ((flag(p, "keep_lines") || flag(p, "keep_next")) &&
        total <= bottom() - design.paper.top &&
        y + total + (flag(p, "keep_next") ? size * 2 : 0) > bottom() &&
        y > design.paper.top)
      next();
    for (int i = 0; i < count; ++i) {
      const double h = heights[static_cast<std::size_t>(i)];
      const bool widow = flag(p, "widow_orphan") && count - i >= 2 &&
                         y + h * 2 > bottom() && y > design.paper.top;
      if (y + h > bottom() || widow) {
        next();
        color(cr, editor::text(p, "ink") == "transparent"
                      ? "#20252b"
                      : editor::text(p, "ink"));
      }
      auto *line = pango_layout_get_line_readonly(layout.value, i);
      PangoRectangle logical{};
      pango_layout_line_get_extents(line, nullptr, &logical);
      if (editor::text(p, "fill") != "transparent") {
        color(cr, editor::text(p, "fill"), number(p, "opacity"));
        cairo_rectangle(cr, x, y, available, h);
        cairo_fill(cr);
        color(cr, editor::text(p, "ink") == "transparent"
                      ? "#20252b"
                      : editor::text(p, "ink"));
      }
      cairo_move_to(cr, x + left + origins[static_cast<std::size_t>(i)],
                    y + ascents[static_cast<std::size_t>(i)]);
      pango_cairo_show_layout_line(cr, line);
      if (advance)
        y += h;
    }
    if (advance)
      y += number(p, "p_after") * .75 + 4;
  }
#include "editor_output_table.inc"
  void image(const std::vector<unsigned char> &data, const Properties &p) {
    struct Input {
      const std::vector<unsigned char> &data;
      std::size_t offset{};
    } input{data};
    auto read = [](void *context, unsigned char *dest,
                   unsigned length) -> cairo_status_t {
      auto &i = *static_cast<Input *>(context);
      if (i.offset + length > i.data.size())
        return CAIRO_STATUS_READ_ERROR;
      std::copy_n(i.data.data() + i.offset, length, dest);
      i.offset += length;
      return CAIRO_STATUS_SUCCESS;
    };
    auto *surface = cairo_image_surface_create_from_png_stream(read, &input);
    need(cairo_surface_status(surface) == CAIRO_STATUS_SUCCESS,
         "A figura da saída está inválida.");
    const double sw = cairo_image_surface_get_width(surface),
                 sh = cairo_image_surface_get_height(surface);
    const double left = number(p, "crop_left") / 100.,
                 top = number(p, "crop_top") / 100.,
                 cw = sw * (1 - left - number(p, "crop_right") / 100.),
                 ch = sh * (1 - top - number(p, "crop_bottom") / 100.);
    const double requested = number(p, "width") > 0
                                 ? number(p, "width") * .75
                                 : std::min(width(), cw * .75);
    double w = std::min(width(), requested), h = w * ch / cw;
    if (h > bottom() - design.paper.top) {
      w *= (bottom() - design.paper.top) / h;
      h = bottom() - design.paper.top;
    }
    if (y + h > bottom() && y > design.paper.top)
      next();
    cairo_save(cr);
    cairo_translate(cr, design.paper.left, y);
    cairo_rectangle(cr, 0, 0, w, h);
    cairo_clip(cr);
    cairo_scale(cr, w / cw, h / ch);
    cairo_set_source_surface(cr, surface, -sw * left, -sh * top);
    cairo_paint_with_alpha(cr, number(p, "opacity"));
    cairo_restore(cr);
    cairo_surface_destroy(surface);
    y += h + 8;
  }
};
} // namespace
std::string paragraph_html(const project::Document &doc, std::size_t first,
                           std::size_t last) {
  const Glib::ustring u(doc.content);
  need(first <= last && last <= u.size(), "Intervalo HTML inválido.");
  std::set<std::size_t> cuts{first, last};
  for (const auto &s : doc.formatting)
    if (s.start_offset < last && s.end_offset > first) {
      cuts.insert(std::max(first, s.start_offset));
      cuts.insert(std::min(last, s.end_offset));
    }
  std::string out = "<p>";
  for (auto it = cuts.begin(); it != cuts.end();) {
    const auto a = *it++;
    if (it == cuts.end())
      break;
    const auto b = *it;
    std::string before, after;
    for (const auto &s : doc.formatting)
      if (s.start_offset <= a && s.end_offset >= b) {
        std::string tag;
        using S = project::DocumentTextStyle;
        if (s.style == S::Bold)
          tag = "strong";
        if (s.style == S::Italic)
          tag = "em";
        if (s.style == S::Underline)
          tag = "u";
        if (s.style == S::Strikethrough)
          tag = "s";
        if (!tag.empty()) {
          before += "<" + tag + ">";
          after = "</" + tag + ">" + after;
        }
      }
    out += before + escape_html(u.substr(a, b - a).raw()) + after;
  }
  return out + "</p>";
}
std::string prepare_html(const project::Document &doc, const Value &composition,
                         const Design &design) {
  validate(design);
  const auto rendered = publication::literary::render_objects(
      composition, [&](std::size_t first, std::size_t last) {
        return paragraph_html(doc, first, last);
      });
  return "<!doctype html><html lang=\"pt-BR\"><meta charset=\"utf-8\"><meta "
         "name=\"viewport\" "
         "content=\"width=device-width,initial-scale=1\"><title>" +
         escape_html(doc.title) + "</title><style>" +
         publication::literary::object_publication_css() +
         "body{margin:0;padding:2rem;color:" + design.html.ink +
         ";background:" + design.html.background +
         ";font-family:" + design.html.font +
         "}main{max-width:" + dec(design.html.width) +
         "px;margin:auto}p{margin:0}img{max-width:100%;height:auto}</"
         "style><main>" +
         rendered.first + "</main></html>";
}
PaperOutput prepare_paper(const project::Document &doc,
                          const Value &composition, const Design &design) {
  validate(design);
  Painter painter(design);
  std::map<std::string, const V *> blocks;
  for (const auto &b : composition.at("blocks").as_array())
    need(blocks.emplace(b.at("id").as_string(), &b).second,
         "Objeto repetido na saída.");
  for (const auto &identity : composition.at("visual_order").as_array()) {
    const auto id = identity.as_string();
    need(blocks.contains(id), "Objeto ausente na saída.");
    const auto &b = *blocks.at(id);
    auto p = resolve(design, id);
    if (!flag(p, "include_output"))
      continue;
    const auto kind = b.at("kind").as_string();
    if (flag(p, "page_before") && painter.y > design.paper.top)
      painter.next();
    if (editor::text(p, "mode") != "flow" || number(p, "rotation") != 0)
      painter.out.diagnostics.push_back(
          "Objeto " + id +
          ": a impressão usa sequência linear; a posição livre permanece na "
          "folha autoral.");
    if (kind == "text") {
      const auto a = static_cast<std::size_t>(b.at("start").as_integer()),
                 z = static_cast<std::size_t>(b.at("end").as_integer());
      painter.paragraph(slice(doc.content, a, z), p, a, &doc);
    } else if (kind == "result")
      painter.paragraph(b.at("text").as_string(), p);
    else if (kind == "image") {
      gsize size{};
      auto *data = g_base64_decode(b.at("data").as_string().c_str(), &size);
      std::vector<unsigned char> bytes(data, data + size);
      g_free(data);
      painter.image(bytes, p);
      if (!b.at("caption").as_string().empty())
        painter.paragraph(b.at("caption").as_string(), p);
    } else if (kind == "equation") {
      const auto bytes = ui::publication_math_png(
          b.at("source").as_string(), b.at("mode").as_string() == "inline");
      painter.image(bytes, p);
      if (!b.at("label").as_string().empty())
        painter.paragraph(b.at("label").as_string(), p);
    } else if (kind == "table") {
      painter.table(b, p);
    } else
      throw std::runtime_error("Objeto sem representação de impressão.");
  }
  return std::move(painter.out);
}
void PaperOutput::write_pdf(const std::filesystem::path &path) const {
  need(!pages.empty(), "Não há páginas para exportar.");
  const auto temporary = path.string() + ".inde-tmp-" + project::new_uuid();
  try {
    auto *surface = cairo_pdf_surface_create(temporary.c_str(), profile.width,
                                             profile.height);
    auto *cr = cairo_create(surface);
    for (const auto &page : pages) {
      cairo_set_source_surface(cr, page.get(), 0, 0);
      cairo_paint(cr);
      cairo_show_page(cr);
    }
    const auto status = cairo_status(cr);
    cairo_destroy(cr);
    cairo_surface_finish(surface);
    const auto saved = cairo_surface_status(surface);
    cairo_surface_destroy(surface);
    need(status == CAIRO_STATUS_SUCCESS && saved == CAIRO_STATUS_SUCCESS,
         "Não foi possível gravar o PDF.");
    std::filesystem::rename(temporary, path);
  } catch (...) {
    std::error_code error;
    std::filesystem::remove(temporary, error);
    throw;
  }
}
} // namespace inde::editor

#include "editor_design.hpp"
#include <algorithm>
#include <cmath>
#include <glib.h>
#include <iomanip>
#include <locale>
#include <regex>
#include <sstream>
#include <stdexcept>

namespace inde::editor {
namespace {
void need(bool value, const std::string &message) {
  if (!value)
    throw std::runtime_error(message);
}
bool color(const std::string &v) {
  return v == "transparent" ||
         std::regex_match(v, std::regex("#[0-9a-fA-F]{6}([0-9a-fA-F]{2})?"));
}
std::string decimal(double v) {
  std::ostringstream s;
  s.imbue(std::locale::classic());
  s << std::setprecision(12) << v;
  return s.str();
}
std::string rgba(const std::string &c, double alpha) {
  if (c == "transparent")
    return c;
  auto channel = [&](std::size_t p) {
    return std::stoi(c.substr(p, 2), nullptr, 16);
  };
  const auto a = c.size() == 9 ? static_cast<double>(channel(7)) / 255. : 1.;
  return "rgba(" + std::to_string(channel(1)) + "," +
         std::to_string(channel(3)) + "," + std::to_string(channel(5)) + "," +
         decimal(alpha * a) + ")";
}
std::string font(const std::string &v) {
  std::string out = "\"";
  for (char c : v) {
    if (c == '\\' || c == '\"')
      out += '\\';
    out += c;
  }
  return out + '\"';
}
} // namespace
const Properties &defaults() {
  static const Properties p{{"mode", "flow"},
                            {"wrap", "top_bottom"},
                            {"reference", "container"},
                            {"x", 0},
                            {"y", 0},
                            {"width", 0},
                            {"height", 0},
                            {"rotation", 0},
                            {"z", 0},
                            {"proportional", true},
                            {"locked", false},
                            {"flip_x", false},
                            {"flip_y", false},
                            {"opacity", 1.0},
                            {"fill", "transparent"},
                            {"stroke", "transparent"},
                            {"stroke_width", 0},
                            {"radius", 0},
                            {"padding", 0},
                            {"border_style", "solid"},
                            {"shadow_color", "#000000"},
                            {"shadow_opacity", 0.0},
                            {"shadow_x", 3},
                            {"shadow_y", 3},
                            {"shadow_blur", 6},
                            {"glow_color", "#88aaff"},
                            {"glow_size", 0},
                            {"reflection", 0.0},
                            {"reflection_gap", 4},
                            {"crop_left", 0},
                            {"crop_top", 0},
                            {"crop_right", 0},
                            {"crop_bottom", 0},
                            {"p_before", 0},
                            {"p_after", 0},
                            {"p_indent_left", 0},
                            {"p_indent_right", 0},
                            {"p_first_line", 0},
                            {"p_line", 1.0},
                            {"p_tab", 48},
                            {"p_align", "inherit"},
                            {"keep_next", false},
                            {"keep_lines", false},
                            {"page_before", false},
                            {"widow_orphan", true},
                            {"font_family", ""},
                            {"font_size", 0},
                            {"ink", "transparent"},
                            {"text_shadow", false},
                            {"bold", false},
                            {"italic", false},
                            {"style", ""},
                            {"group", ""},
                            {"include_output", true}};
  return p;
}
double number(const Properties &p, const std::string &k) {
  const auto &v = p.at(k);
  if (auto n = std::get_if<std::int64_t>(&v.storage()))
    return static_cast<double>(*n);
  return std::get<double>(v.storage());
}
std::string text(const Properties &p, const std::string &k) {
  return p.at(k).as_string();
}
bool flag(const Properties &p, const std::string &k) {
  return p.at(k).as_boolean();
}
void validate_properties(const Properties &p) {
  need(p.size() <= defaults().size(),
       "Propriedades de apresentação em excesso.");
  const std::map<std::string, std::pair<double, double>> ranges{
      {"x", {-100000, 100000}},      {"y", {-100000, 100000}},
      {"width", {0, 100000}},        {"height", {0, 100000}},
      {"rotation", {-360, 360}},     {"z", {-10000, 10000}},
      {"opacity", {0, 1}},           {"stroke_width", {0, 32}},
      {"radius", {0, 1000}},         {"padding", {0, 500}},
      {"shadow_opacity", {0, 1}},    {"shadow_x", {-500, 500}},
      {"shadow_y", {-500, 500}},     {"shadow_blur", {0, 100}},
      {"glow_size", {0, 100}},       {"reflection", {0, 1}},
      {"reflection_gap", {0, 100}},  {"crop_left", {0, 95}},
      {"crop_top", {0, 95}},         {"crop_right", {0, 95}},
      {"crop_bottom", {0, 95}},      {"p_before", {0, 1000}},
      {"p_after", {0, 1000}},        {"p_indent_left", {0, 1000}},
      {"p_indent_right", {0, 1000}}, {"p_first_line", {-1000, 1000}},
      {"p_line", {0.5, 5}},          {"p_tab", {1, 1000}},
      {"font_size", {0, 160}}};
  const std::map<std::string, std::set<std::string>> choices{
      {"mode", {"flow", "anchor", "free"}},
      {"wrap", {"top_bottom", "square", "front", "behind"}},
      {"reference", {"container", "anchor"}},
      {"border_style", {"solid", "dashed", "dotted", "double"}},
      {"p_align", {"inherit", "left", "center", "right", "justify"}}};
  for (const auto &[k, v] : p) {
    need(defaults().contains(k), "Propriedade desconhecida: " + k);
    if (ranges.contains(k)) {
      const auto n = number(p, k);
      const auto [lo, hi] = ranges.at(k);
      need(std::isfinite(n) && n >= lo && n <= hi,
           "Medida fora dos limites: " + k);
    } else if (choices.contains(k))
      need(choices.at(k).contains(v.as_string()),
           "Opção de apresentação inválida: " + k);
    else if (std::holds_alternative<bool>(defaults().at(k).storage()))
      static_cast<void>(v.as_boolean());
    else {
      const auto s = v.as_string();
      need(
          s.size() <= 160 &&
              g_utf8_validate(s.data(), static_cast<gssize>(s.size()), nullptr),
          "Texto de apresentação inválido.");
      need(s.find_first_of("\r\n\t") == std::string::npos,
           "Texto de apresentação deve ocupar uma linha.");
      if (k == "fill" || k == "stroke" || k == "ink" || k == "shadow_color" ||
          k == "glow_color")
        need(color(s), "Cor deve ser #RRGGBB, #RRGGBBAA ou transparent.");
    }
  }
}
Properties resolve(const Design &d, const std::string &id) {
  auto out = defaults();
  std::vector<const Style *> chain;
  const auto object = d.objects.find(id);
  std::string key;
  if (object != d.objects.end() && object->second.contains("style"))
    key = object->second.at("style").as_string();
  std::set<std::string> seen;
  while (!key.empty()) {
    need(seen.insert(key).second, "Herança circular de estilos.");
    const auto at = d.styles.find(key);
    need(at != d.styles.end(), "Estilo não encontrado: " + key);
    chain.push_back(&at->second);
    key = at->second.parent;
  }
  for (auto at = chain.rbegin(); at != chain.rend(); ++at)
    for (const auto &[k, v] : (*at)->properties)
      out[k] = v;
  if (object != d.objects.end())
    for (const auto &[k, v] : object->second)
      out[k] = v;
  need(number(out, "crop_left") + number(out, "crop_right") < 99 &&
           number(out, "crop_top") + number(out, "crop_bottom") < 99,
       "O recorte eliminaria toda a imagem.");
  return out;
}
void validate(const Design &d, const std::set<std::string> &ids) {
  need(d.styles.size() <= 256 && d.objects.size() <= 11000,
       "Limite de apresentações excedido.");
  for (const auto &[id, s] : d.styles) {
    need(!id.empty() && id == s.id && id.size() <= 128 && !s.name.empty() &&
             s.name.size() <= 160,
         "Identidade de estilo inválida.");
    validate_properties(s.properties);
    need(!s.properties.contains("style") && !s.properties.contains("group"),
         "Estilo não pode escolher outro estilo ou grupo.");
    std::set<std::string> seen;
    auto key = id;
    while (!key.empty()) {
      need(seen.insert(key).second, "Herança circular de estilos.");
      const auto at = d.styles.find(key);
      need(at != d.styles.end(), "Estilo pai não encontrado.");
      key = at->second.parent;
    }
  }
  for (const auto &[id, p] : d.objects) {
    need(!id.empty() && id.size() <= 512 && (ids.empty() || ids.contains(id)),
         "Apresentação de objeto inexistente.");
    validate_properties(p);
    static_cast<void>(resolve(d, id));
  }
  const auto &paper = d.paper;
  for (const auto n : {paper.width, paper.height, paper.left, paper.right,
                       paper.top, paper.bottom})
    need(std::isfinite(n) && n >= 0 && n <= 4000, "Medida de página inválida.");
  need(paper.width >= 144 && paper.height >= 144 &&
           paper.left + paper.right <= paper.width - 72 &&
           paper.top + paper.bottom <= paper.height - 72,
       "As margens precisam deixar espaço para o conteúdo.");
  for (const auto *s : {&paper.header, &paper.footer})
    need(s->size() <= 256 &&
             g_utf8_validate(s->data(), static_cast<gssize>(s->size()),
                             nullptr) &&
             s->find_first_of("\r\n") == std::string::npos,
         "Cabeçalho ou rodapé inválido.");
  need(std::isfinite(d.html.width) && d.html.width >= 240 &&
           d.html.width <= 4000 &&
           (d.html.font == "serif" || d.html.font == "sans-serif" ||
            d.html.font == "monospace") &&
           color(d.html.ink) && color(d.html.background),
       "Perfil HTML inválido.");
  need(std::isfinite(d.grid) && d.grid >= 1 && d.grid <= 1000,
       "Passo da grade inválido.");
  for (const auto *guides : {&d.vertical_guides, &d.horizontal_guides}) {
    need(guides->size() <= 256, "Guias em excesso.");
    for (auto g : *guides)
      need(std::isfinite(g) && std::abs(g) <= 100000,
           "Posição de guia inválida.");
  }
}
Value encode(const Design &d) {
  validate(d);
  Properties objects, styles;
  Value::Array x, y;
  for (const auto &[id, p] : d.objects)
    objects.emplace(id, p);
  for (const auto &[id, s] : d.styles)
    styles.emplace(id, Properties{{"name", s.name},
                                  {"parent", s.parent},
                                  {"properties", s.properties}});
  for (auto g : d.vertical_guides)
    x.emplace_back(g);
  for (auto g : d.horizontal_guides)
    y.emplace_back(g);
  return Properties{{"version", 1},
                    {"objects", objects},
                    {"styles", styles},
                    {"vertical_guides", x},
                    {"horizontal_guides", y},
                    {"ruler", d.ruler},
                    {"guides", d.guides},
                    {"snap", d.snap},
                    {"grid", d.grid},
                    {"paper", Properties{{"width", d.paper.width},
                                         {"height", d.paper.height},
                                         {"left", d.paper.left},
                                         {"right", d.paper.right},
                                         {"top", d.paper.top},
                                         {"bottom", d.paper.bottom},
                                         {"header", d.paper.header},
                                         {"footer", d.paper.footer},
                                         {"numbers", d.paper.numbers}}},
                    {"html", Properties{{"width", d.html.width},
                                        {"font", d.html.font},
                                        {"ink", d.html.ink},
                                        {"background", d.html.background}}}};
}
Design decode(const Value &v) {
  need((v.as_object().size() == 9 || v.as_object().size() == 11) &&
           v.at("version").as_integer() == 1,
       "Formato de apresentação não reconhecido.");
  Design d;
  const std::set<std::string> fields{"version",
                                     "objects",
                                     "styles",
                                     "vertical_guides",
                                     "horizontal_guides",
                                     "ruler",
                                     "guides",
                                     "snap",
                                     "grid",
                                     "paper",
                                     "html"};
  for (const auto &[key, value] : v.as_object()) {
    (void)value;
    need(fields.contains(key), "Campo de apresentação desconhecido.");
  }
  need(v.as_object().contains("paper") == v.as_object().contains("html"),
       "Os perfis de saída estão incompletos.");
  for (const auto &[id, p] : v.at("objects").as_object())
    d.objects.emplace(id, p.as_object());
  for (const auto &[id, s] : v.at("styles").as_object()) {
    need(s.as_object().size() == 3, "Estilo inválido.");
    d.styles.emplace(id, Style{id, s.at("name").as_string(),
                               s.at("parent").as_string(),
                               s.at("properties").as_object()});
  }
  for (const auto &g : v.at("vertical_guides").as_array())
    d.vertical_guides.push_back(number(Properties{{"v", g}}, "v"));
  for (const auto &g : v.at("horizontal_guides").as_array())
    d.horizontal_guides.push_back(number(Properties{{"v", g}}, "v"));
  if (v.as_object().contains("paper")) {
    const auto &p = v.at("paper").as_object();
    need(p.size() == 9, "Perfil de página inválido.");
    d.paper = {number(p, "width"),
               number(p, "height"),
               number(p, "left"),
               number(p, "right"),
               number(p, "top"),
               number(p, "bottom"),
               p.at("header").as_string(),
               p.at("footer").as_string(),
               p.at("numbers").as_boolean()};
    const auto &h = v.at("html").as_object();
    need(h.size() == 4, "Perfil HTML inválido.");
    d.html = {number(h, "width"), h.at("font").as_string(),
              h.at("ink").as_string(), h.at("background").as_string()};
  }
  d.ruler = v.at("ruler").as_boolean();
  d.guides = v.at("guides").as_boolean();
  d.snap = v.at("snap").as_boolean();
  d.grid = number(v.as_object(), "grid");
  validate(d);
  return d;
}
std::string css(const Properties &p, bool paragraph) {
  validate_properties(p);
  auto n = [&](const char *k) { return decimal(number(p, k)); };
  std::string out =
      "background-color:" + text(p, "fill") + ";border:" + n("stroke_width") +
      "px " + text(p, "border_style") + " " + text(p, "stroke") +
      ";border-radius:" + n("radius") + "px;padding:" + n("padding") +
      "px;opacity:" + n("opacity") + ";";
  std::vector<std::string> shadows;
  if (number(p, "shadow_opacity") > 0)
    shadows.push_back(
        n("shadow_x") + "px " + n("shadow_y") + "px " + n("shadow_blur") +
        "px " + rgba(text(p, "shadow_color"), number(p, "shadow_opacity")));
  if (number(p, "glow_size") > 0)
    shadows.push_back("0 0 " + n("glow_size") + "px " + text(p, "glow_color"));
  if (!shadows.empty()) {
    out += "box-shadow:";
    for (std::size_t i = 0; i < shadows.size(); ++i) {
      if (i)
        out += ",";
      out += shadows[i];
    }
    out += ";";
  }
  if (flag(p, "text_shadow") && !shadows.empty())
    out += "text-shadow:" + shadows.front() + ";";
  if (text(p, "ink") != "transparent")
    out += std::string("color:") + text(p, "ink") + ";";
  if (!text(p, "font_family").empty())
    out += "font-family:" + font(text(p, "font_family")) + ";";
  if (number(p, "font_size") > 0)
    out += "font-size:" + n("font_size") + "pt;";
  if (flag(p, "bold"))
    out += "font-weight:bold;";
  if (flag(p, "italic"))
    out += "font-style:italic;";
  if (paragraph)
    out += "margin-top:" + n("p_before") + "px;margin-bottom:" + n("p_after") +
           "px;";
  return out;
}
double snap_coordinate(double value, double grid,
                       const std::vector<double> &guides, double threshold,
                       bool enabled) {
  if (!enabled)
    return value;
  need(std::isfinite(value) && std::isfinite(grid) && grid > 0 &&
           std::isfinite(threshold) && threshold >= 0,
       "Medida de encaixe inválida.");
  double best = value, distance = threshold;
  auto try_value = [&](double p) {
    const auto delta = std::abs(p - value);
    if (delta <= distance) {
      best = p;
      distance = delta;
    }
  };
  try_value(std::round(value / grid) * grid);
  for (auto p : guides)
    try_value(p);
  return best;
}
} // namespace inde::editor

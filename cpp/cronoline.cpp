#include "cronoline.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <glib.h>
#include <memory>
#include <stdexcept>
#include <utility>

namespace inde::cronoline {
namespace {
namespace fs = std::filesystem;
namespace json = persistence::json;
using Array = json::Value::Array;
constexpr auto limit = 2 * 1024 * 1024;
constexpr std::array hex{'0', '1', '2', '3', '4', '5', '6', '7',
                         '8', '9', 'a', 'b', 'c', 'd', 'e', 'f'};

std::string read(const fs::path &path) {
  if (!fs::is_regular_file(path) || fs::file_size(path) > limit)
    throw std::runtime_error(
        "Arquivo de projeção indisponível ou acima de 2 MiB.");
  std::ifstream input(path, std::ios::binary);
  std::string data(static_cast<std::size_t>(fs::file_size(path)), '\0');
  if (!input.read(data.data(), static_cast<std::streamsize>(data.size())) ||
      input.peek() != std::char_traits<char>::eof())
    throw std::runtime_error("O arquivo mudou durante a leitura.");
  return data;
}

std::string read_attachment(const fs::path &path) {
  if (fs::is_symlink(path) || fs::is_symlink(path.parent_path()) ||
      fs::is_symlink(path.parent_path().parent_path()))
    throw std::runtime_error(
        "A projeção do projeto contém um vínculo simbólico.");
  return fs::exists(path) ? read(path) : std::string{};
}

Projection decode(std::string_view sopa) {
  if (sopa.starts_with("\xef\xbb\xbf"))
    sopa.remove_prefix(3);
  glong units{};
  std::unique_ptr<gunichar2, decltype(&g_free)> input(
      g_utf8_to_utf16(sopa.data(), static_cast<glong>(sopa.size()), nullptr,
                      &units, nullptr),
      &g_free);
  if (!input)
    throw std::runtime_error("Arquivo .sopa inválido.");
  for (glong i = 0; i < units; ++i)
    input.get()[i] = static_cast<gunichar2>(input.get()[i] - 5000);
  glong bytes{};
  std::unique_ptr<char, decltype(&g_free)> decoded(
      g_utf16_to_utf8(input.get(), units, nullptr, &bytes, nullptr), &g_free);
  if (!decoded)
    throw std::runtime_error("Texto da projeção inválido.");

  auto root = json::parse(std::string_view(decoded.get(),
                                           static_cast<std::size_t>(bytes)))
                  .as_object();
  Projection p;
  std::size_t total_points = 0;
  for (const auto &track : root.at("tracks").as_array()) {
    Track t{track.as_object(), {}};
    for (const auto &line : t.fields.at("lines").as_array()) {
      Line l{line.as_object(), {}};
      for (const auto &point : l.fields.at("points").as_array()) {
        const auto &coordinates = point.as_object();
        if (!coordinates.contains("x") ||
            std::abs(number(coordinates, "x")) > 1e8 ||
            std::abs(number(coordinates, "y")) > 1e8 || ++total_points > 30000)
          throw std::runtime_error(
              "A projeção excede os limites de pontos ou coordenadas.");
        l.points.push_back(coordinates);
      }
      l.fields.erase("points");
      t.lines.push_back(std::move(l));
    }
    t.fields.erase("lines");
    p.tracks.push_back(std::move(t));
  }
  if (const auto separators = root.find("separators");
      separators != root.end()) {
    for (const auto &separator : separators->second.as_array()) {
      const auto &position = separator.as_object();
      if (!position.contains("x") || std::abs(number(position, "x")) > 1e8)
        throw std::runtime_error("Divisor com posição inválida.");
      p.separators.push_back(position);
    }
  }
  root.erase("tracks");
  root.erase("separators");
  p.fields = std::move(root);
  return p;
}
} // namespace

std::string text(const Fields &fields, const std::string &key,
                 std::string fallback) {
  const auto at = fields.find(key);
  if (at != fields.end())
    if (const auto *value = std::get_if<std::string>(&at->second.storage()))
      return *value;
  return fallback;
}

double number(const Fields &fields, const std::string &key, double fallback) {
  const auto at = fields.find(key);
  if (at == fields.end())
    return fallback;
  const auto &value = at->second.storage();
  if (const auto *floating = std::get_if<double>(&value);
      floating && std::isfinite(*floating))
    return *floating;
  if (const auto *integer = std::get_if<std::int64_t>(&value))
    return static_cast<double>(*integer);
  throw std::runtime_error("Coordenada inválida na projeção: " + key);
}

Projection import_projection(const fs::path &source) {
  if (source.extension() != ".sopa")
    throw std::runtime_error("Escolha um arquivo .sopa.");
  return decode(read(source));
}

std::string encode(const Projection &projection) {
  auto root = projection.fields;
  Array tracks, separators;
  for (const auto &track : projection.tracks) {
    auto t = track.fields;
    Array lines;
    for (const auto &line : track.lines) {
      auto l = line.fields;
      Array points;
      for (const auto &point : line.points)
        points.emplace_back(point);
      l["points"] = std::move(points);
      lines.emplace_back(std::move(l));
    }
    t["lines"] = std::move(lines);
    tracks.emplace_back(std::move(t));
  }
  for (const auto &separator : projection.separators)
    separators.emplace_back(separator);
  root["tracks"] = std::move(tracks);
  root["separators"] = std::move(separators);
  const auto source = json::serialize(root, false);
  glong units{};
  std::unique_ptr<gunichar2, decltype(&g_free)> input(
      g_utf8_to_utf16(source.data(), static_cast<glong>(source.size()), nullptr,
                      &units, nullptr),
      &g_free);
  if (!input)
    throw std::runtime_error(
        "A projeção contém texto que não pode ser exportado.");
  std::vector<gunichar2> encoded;
  const auto append = [&](char value) {
    encoded.push_back(
        static_cast<gunichar2>(static_cast<unsigned char>(value) + 5000));
  };
  for (glong i = 0; i < units; ++i) {
    const auto value = input.get()[i];
    if (value < 128) {
      append(static_cast<char>(value));
    } else {
      append('\\');
      append('u');
      for (const auto shift : {12, 8, 4, 0})
        append(hex[(value >> shift) & 15]);
    }
  }
  glong bytes{};
  std::unique_ptr<char, decltype(&g_free)> result(
      g_utf16_to_utf8(encoded.data(), static_cast<glong>(encoded.size()),
                      nullptr, &bytes, nullptr),
      &g_free);
  if (!result || bytes > limit)
    throw std::runtime_error("A projeção ultrapassa o limite de 2 MiB.");
  return {result.get(), static_cast<std::size_t>(bytes)};
}

std::vector<Fields> joined_points(const Line &a, const Line &b) {
  if (a.points.empty() || b.points.empty())
    throw std::runtime_error("Traçado sem extremos para unir.");
  const bool forward = std::abs(number(a.points.back(), "x") -
                                number(b.points.front(), "x")) <= .1;
  const bool backward = std::abs(number(b.points.back(), "x") -
                                 number(a.points.front(), "x")) <= .1;
  if (!forward && !backward)
    throw std::runtime_error(
        "Aproxime os extremos dos traçados antes de unir.");
  auto out = forward ? a.points : b.points;
  const auto &tail = forward ? b.points : a.points;
  auto &last = out.back();
  const auto &point = tail.front();
  const auto left = text(last, "inde_participation_id"),
             right = text(point, "inde_participation_id");
  if (!left.empty() && !right.empty() && left != right)
    throw std::runtime_error("Os extremos estão ligados a trechos diferentes. "
                             "Revise os vínculos antes de unir.");
  if (left.empty() && !right.empty())
    last["inde_participation_id"] = right;
  for (const auto &[key, value] : point)
    if (!last.contains(key))
      last.emplace(key, value);
  for (const auto *key : {"cp2", "label"})
    if (point.contains(key))
      last[key] = point.at(key);
  out.insert(out.end(), tail.begin() + 1, tail.end());
  return out;
}

Attachment load(const fs::path &project, const std::string &plan) {
  if (plan.size() != 36 ||
      plan.find_first_not_of("0123456789abcdef-") != std::string::npos)
    throw std::runtime_error("Identidade da projeção inválida.");
  const auto path = project / "data/cronoline" / (plan + ".sopa");
  auto original = read_attachment(path);
  auto projection = original.empty() ? Projection{} : decode(original);
  return {path, std::move(original), std::move(projection)};
}

void save(const Attachment &attachment, const Projection &projection) {
  const auto data = encode(projection);
  if (read_attachment(attachment.path) != attachment.observed)
    throw std::runtime_error("A projeção mudou em outra sessão. Exporte o "
                             "rascunho ou reabra a projeção.");
  fs::create_directories(attachment.path.parent_path());
  const auto flags = static_cast<GFileSetContentsFlags>(
      G_FILE_SET_CONTENTS_CONSISTENT | G_FILE_SET_CONTENTS_DURABLE);
  GError *error{};
  if (!g_file_set_contents_full(attachment.path.c_str(), data.data(),
                                static_cast<gssize>(data.size()), flags, 0600,
                                &error)) {
    const std::string message = error->message;
    g_clear_error(&error);
    throw std::runtime_error(message);
  }
}
} // namespace inde::cronoline

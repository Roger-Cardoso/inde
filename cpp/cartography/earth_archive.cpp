#include "earth_archive.hpp"

#include "inde/persistence/json.hpp"
#include <algorithm>
#include <cmath>
#include <charconv>
#include <fstream>
#include <glib.h>
#include <locale>
#include <map>
#include <numbers>
#include <set>
#include <sstream>
#include <zlib.h>

namespace inde::carto {
namespace {
namespace fs = std::filesystem;
namespace json = persistence::json;
using V = json::Value;
using Array = V::Array;
constexpr auto circle = 2 * std::numbers::pi;
constexpr double poles = 85.0511287798066;

// Package indexes are pinned by the INDE catalog. Every block is verified before decoding.
std::string read(const fs::path &path, std::uintmax_t limit) {
  if (!fs::is_regular_file(path) || fs::file_size(path) > limit)
    throw std::runtime_error("Arquivo ausente ou acima do limite: " + path.filename().string());
  std::string bytes(static_cast<std::size_t>(fs::file_size(path)), '\0');
  std::ifstream input(path, std::ios::binary);
  if (!input.read(bytes.data(), static_cast<std::streamsize>(bytes.size())) ||
      input.peek() != std::char_traits<char>::eof())
    throw std::runtime_error("O arquivo mudou durante a leitura: " + path.filename().string());
  return bytes;
}
std::string hash(std::string_view input) {
  const auto checksum = std::unique_ptr<char, decltype(&g_free)>(g_compute_checksum_for_data(
      G_CHECKSUM_SHA256, reinterpret_cast<const guchar *>(input.data()), input.size()), &g_free);
  return checksum.get();
}
double number(const V &value) {
  if (const auto *i = std::get_if<std::int64_t>(&value.storage()))
    return static_cast<double>(*i);
  return std::get<double>(value.storage());
}
const std::string &text(const V &value, std::string_view key) { return value.at(key).as_string(); }
std::string maybe_text(const V &value, const char *key) {
  const auto &object = value.as_object();
  const auto field = object.find(key);
  return field != object.end() && std::holds_alternative<std::string>(field->second.storage())
      ? field->second.as_string() : std::string{};
}
EarthBox projected(const V &value) {
  const auto &b = value.as_array();
  const auto northwest = earth_project(number(b.at(3)), number(b.at(0)));
  const auto southeast = earth_project(number(b.at(1)), number(b.at(2)));
  return {northwest.x, northwest.y, southeast.x, southeast.y};
}
EarthBox scaled_box(const V &value, double factor) {
  const auto &b = value.as_array();
  return {number(b.at(0)) / factor, number(b.at(1)) / factor,
          number(b.at(2)) / factor, number(b.at(3)) / factor};
}
bool visible(const EarthBox &bounds, const EarthBox &viewport) {
  for (int wrap = static_cast<int>(std::floor(viewport.left));
       wrap <= static_cast<int>(std::floor(viewport.right)); ++wrap)
    if (bounds.intersects({viewport.left - wrap, viewport.top, viewport.right - wrap, viewport.bottom}))
      return true;
  return false;
}
std::string_view unwrap(std::string_view script, std::string_view assignment) {
  if (!script.starts_with(assignment))
    throw std::runtime_error("Envelope cartográfico incompatível.");
  script.remove_prefix(assignment.size());
  while (!script.empty() && (script.back() == ';' || g_ascii_isspace(script.back())))
    script.remove_suffix(1);
  return script;
}
std::string inflate_json(std::string_view script, const std::string &assignment) {
  const auto encoded = json::parse(unwrap(script, assignment)).as_string();
  gsize length{};
  const auto bytes = std::unique_ptr<guchar, decltype(&g_free)>(g_base64_decode(encoded.c_str(), &length), &g_free);
  z_stream stream{};
  if (inflateInit2(&stream, 15 + 16) != Z_OK)
    throw std::runtime_error("Falha ao iniciar a descompressão do acervo.");
  struct Finish { z_stream &stream; ~Finish() { inflateEnd(&stream); } } finish{stream};
  stream.next_in = bytes.get();
  stream.avail_in = static_cast<uInt>(length);
  std::string result;
  std::array<unsigned char, 65536> buffer{};
  for (;;) {
    stream.next_out = buffer.data();
    stream.avail_out = static_cast<uInt>(buffer.size());
    const auto status = inflate(&stream, Z_NO_FLUSH);
    result.append(reinterpret_cast<const char *>(buffer.data()), buffer.size() - stream.avail_out);
    if (result.size() > 64 * 1024 * 1024 || (status != Z_OK && status != Z_STREAM_END))
      throw std::runtime_error("Bloco cartográfico comprimido inválido.");
    if (status == Z_STREAM_END)
      return result;
  }
}

struct Package {
  fs::path root;
  V::Object checksums;
  V metadata;

  std::string checked(const std::string &name) const {
    const auto checksum = checksums.find(name);
    if (checksum == checksums.end())
      throw std::runtime_error("Arquivo fora do índice verificado: " + name);
    const auto disk = fs::canonical(root / name);
    if (disk != root / name)
      throw std::runtime_error("Vínculo externo no acervo: " + name);
    auto bytes = read(disk, 48 * 1024 * 1024);
    if (hash(bytes) != checksum->second.as_string())
      throw std::runtime_error("Hash divergente: " + name);
    return bytes;
  }
};

std::vector<EarthPoint> deltas(const V &value, double scale) {
  const auto &flat = value.as_array();
  if (flat.size() < 4 || flat.size() % 2)
    throw std::runtime_error("Linha cartográfica inválida.");
  std::vector<EarthPoint> path;
  path.reserve(flat.size() / 2);
  double x{}, y{};
  for (std::size_t i = 0; i < flat.size(); i += 2) {
    x += number(flat[i]);
    y += number(flat[i + 1]);
    path.push_back({x / scale, y / scale});
  }
  return path;
}
void load_labels(const Array &labels, EarthStyle type, EarthBlock &result) {
  for (const auto &label : labels) {
    const auto &row = label.as_array();
    const auto p = EarthPoint{number(row.at(1)), number(row.at(0))};
    result.push_back({{p.x, p.y, p.x, p.y}, type, static_cast<int>(row.at(3).as_integer()),
                      0, row.at(2).as_string(), {}, {}});
  }
}
void load_base(const V &data, EarthBlock &draw, EarthBlock &labels) {
  for (const auto &layer : data.as_array()) {
    const auto &id = text(layer, "id");
    if (id == "country_labels")
      load_labels(layer.at("labels").as_array(), EarthStyle::Country, labels);
    if (id == "city_labels")
      for (const auto &[level, cells] : layer.at("indexedLabels").as_object())
        for (const auto &[cell, bucket] : cells.as_object())
          load_labels(bucket.as_array(), EarthStyle::Place, labels);
    if (id != "country_borders" && id != "lakes")
      continue;
    for (const auto &shape : layer.at("paths").as_array()) {
      const auto &record = shape.as_array();
      EarthFeature feature{scaled_box(record.at(1), 1),
                           id == "lakes" ? EarthStyle::Lake : EarthStyle::Land, 0, 0, {}, {}, {}};
      auto encoded = record.at(0).as_string();
      std::replace(encoded.begin(), encoded.end(), ',', ' ');
      std::istringstream input(encoded);
      input.imbue(std::locale::classic());
      std::string token;
      while (input >> token) {
        if (token == "Z")
          continue;
        if (token == "M") {
          feature.paths.emplace_back();
          continue;
        }
        double x{}, y{};
        const auto result = std::from_chars(token.data(), token.data() + token.size(), x);
        if (result.ec != std::errc{} || result.ptr != token.data() + token.size() || !(input >> y))
          throw std::runtime_error("Contorno da base cartográfica inválido.");
        feature.paths.back().push_back({x / 800, y / 800});
      }
      draw.push_back(std::move(feature));
    }
  }
}

std::vector<std::vector<EarthPoint>> arcs(const V &data) {
  const auto &source = data.at("arcs").as_array();
  const auto &transform = data.at("transform");
  std::vector<std::vector<EarthPoint>> output;
  output.reserve(source.size());
  for (const auto &arc : source) {
    const auto &vertices = arc.as_array();
    auto &path = output.emplace_back();
    if (transform.is_null()) {
      path.reserve(vertices.size() / 2);
      for (std::size_t i = 0; i < vertices.size(); i += 2)
        path.push_back(earth_project(number(vertices.at(i + 1)), number(vertices[i])));
      continue;
    }
    const auto &scale = transform.at("scale").as_array(), &translate = transform.at("translate").as_array();
    double x{}, y{};
    for (const auto &vertex : vertices) {
      const auto &p = vertex.as_array();
      x += number(p.at(0));
      y += number(p.at(1));
      path.push_back(earth_project(y * number(scale.at(1)) + number(translate.at(1)),
                                   x * number(scale.at(0)) + number(translate.at(0))));
    }
  }
  return output;
}

EarthBlock topology(const V &data, const V &meta, bool biomes,
                    std::vector<std::vector<EarthPoint>> paths) {
  EarthBlock output;
  const auto &features = data.at("features").as_array();
  if (!biomes) {
    const auto &bounds = data.at("arcBounds").as_array();
    const auto &owners = data.at("owners").as_array();
    const auto style = text(meta, "level") == "ADM1" ? EarthStyle::Adm1 : EarthStyle::Adm2;
    for (std::size_t i = 0; i < paths.size(); ++i) {
      std::string label;
      for (const auto &owner : owners.at(i).as_array()) {
        if (!label.empty()) label += " ↔ ";
        label += text(features.at(static_cast<std::size_t>(owner.as_integer())), "name");
      }
      label += std::string(" · ") + text(meta, "iso") + " " + text(meta, "level");
      const auto year = maybe_text(meta, "year");
      if (!year.empty()) label += " · " + year;
      output.push_back({projected(bounds.at(i)), style, 0, 0, std::move(label), {}, {std::move(paths[i])}});
    }
    return output;
  }
  const auto polygon = [&](const V &value, EarthFeature &item) {
    for (const auto &ring : value.as_array()) {
      auto &line = item.paths.emplace_back();
      for (const auto &entry : ring.as_array()) {
        const auto ref = entry.as_integer();
        const auto &path = paths.at(static_cast<std::size_t>(ref < 0 ? ~ref : ref));
        if (ref < 0)
          line.insert(line.end(), path.rbegin(), path.rend());
        else
          line.insert(line.end(), path.begin(), path.end());
      }
    }
  };
  for (const auto &record : features) {
    const auto name = text(record, "name") + " — " +
        (maybe_text(record, "biomeNamePt").empty() ? text(record, "biomeName") : text(record, "biomeNamePt"));
    EarthFeature item{projected(record.at("bounds")), EarthStyle::Biome,
                      static_cast<int>(record.at("biome").as_integer()), 0, name, text(record, "color"), {}};
    const auto &shape = record.at("arcs");
    if (text(record, "type") == "Polygon")
      polygon(shape, item);
    else
      for (const auto &part : shape.as_array())
        polygon(part, item);
    output.push_back(std::move(item));
  }
  std::stable_partition(output.begin(), output.end(), [](const EarthFeature &feature) { return feature.value == 0; });
  const auto &bounds = data.at("arcBounds").as_array();
  for (std::size_t i = 0; i < paths.size(); ++i)
    output.push_back({projected(bounds.at(i)), EarthStyle::Ecoregion, 0, 0, {}, {}, {std::move(paths[i])}});
  return output;
}

EarthBlock biome_world(std::string bytes, const V &meta) {
  // The pinned biome package stores a single world with flat numeric arcs.
  // Parse each arc in turn to keep the JSON tree proportional to one arc.
  constexpr std::string_view marker = "\"arcs\":[";
  const auto start = bytes.find(marker);
  if (start == bytes.npos)
    throw std::runtime_error("Topologia mundial de biomas sem arcos.");
  auto cursor = start + marker.size();
  std::vector<std::vector<EarthPoint>> paths;
  while (cursor < bytes.size() && bytes[cursor] == '[') {
    const auto stop = bytes.find(']', cursor);
    if (stop == bytes.npos)
      throw std::runtime_error("Arco de bioma incompleto.");
    const auto row = json::parse(std::string_view(bytes).substr(cursor, stop + 1 - cursor));
    const auto &points = row.as_array();
    if (points.size() < 4 || points.size() % 2 != 0)
      throw std::runtime_error("Coordenadas de bioma inválidas.");
    auto &path = paths.emplace_back();
    path.reserve(points.size() / 2);
    for (std::size_t i = 0; i < points.size(); i += 2)
      path.push_back(earth_project(number(points[i + 1]), number(points[i])));
    cursor = stop + 1;
    if (cursor < bytes.size() && bytes[cursor] == ',')
      ++cursor;
  }
  if (cursor >= bytes.size() || bytes[cursor] != ']' || paths.empty())
    throw std::runtime_error("Índice de arcos de biomas inválido.");
  const auto contents = json::parse(bytes.substr(0, start + marker.size()) + bytes.substr(cursor));
  if (!contents.at("flatArcs").as_boolean() || contents.at("arcBounds").as_array().size() != paths.size())
    throw std::runtime_error("Índice de arcos de biomas inconsistente.");
  return topology(contents, meta, true, std::move(paths));
}

EarthBlock contours(const V &data, EarthStyle style) {
  EarthBlock output;
  for (const auto &entry : data.as_array()) {
    const auto &row = entry.as_array();
    const auto level = static_cast<int>(row.at(0).as_integer());
    output.push_back({scaled_box(row.at(1), 1e6), style, level,
                      0, "Curva de nível · " + std::to_string(level) + " m", {}, {deltas(row.at(2), 1e6)}});
  }
  return output;
}

std::size_t end_of_hydro_record(std::string_view bytes, std::size_t start) {
  if (start >= bytes.size() || bytes[start] != '[')
    throw std::runtime_error("Registro hidrográfico fora do formato.");
  std::size_t depth{};
  bool quoted{};
  for (auto i = start; i < bytes.size(); ++i) {
    const char c = bytes[i];
    if (quoted && c == '\\') {
      ++i;
      continue;
    }
    if (c == '"') quoted = !quoted;
    if (quoted) continue;
    if (c == '[') ++depth;
    if (c == ']' && --depth == 0) return i + 1;
  }
  throw std::runtime_error("Registro hidrográfico incompleto.");
}

EarthBlock hydro(std::string_view bytes, double scale) {
  while (!bytes.empty() && g_ascii_isspace(bytes.front())) bytes.remove_prefix(1);
  while (!bytes.empty() && g_ascii_isspace(bytes.back())) bytes.remove_suffix(1);
  if (!bytes.starts_with('[') || !bytes.ends_with(']'))
    throw std::runtime_error("Lista de hidrografia inválida.");
  bytes.remove_prefix(1);
  bytes.remove_suffix(1);
  EarthBlock output;
  while (!bytes.empty()) {
    while (!bytes.empty() && g_ascii_isspace(bytes.front())) bytes.remove_prefix(1);
    if (bytes.empty()) break;
    const auto end = end_of_hydro_record(bytes, 0);
    const auto entry = json::parse(bytes.substr(0, end));
    const auto &row = entry.as_array();
    const auto id = row.at(1).as_integer();
    const auto style = row.at(0).as_integer() == 1 ? EarthStyle::HydroLake : EarthStyle::River;
    auto label = row.at(6).as_string();
    if (label.empty()) label = style == EarthStyle::HydroLake ? "Lago" : "Rio";
    label += std::string(" · ") + std::to_string(id);
    if (style == EarthStyle::River && !row.at(7).is_null() && row.at(7).as_integer() > 0)
      label += std::string(" · jusante ") + std::to_string(row.at(7).as_integer());
    EarthFeature result{scaled_box(row.at(4), scale), style, static_cast<int>(row.at(3).as_integer()),
                        id, std::move(label), {}, {}};
    for (const auto &part : row.at(5).as_array())
      result.paths.push_back(deltas(part, scale));
    output.push_back(std::move(result));
    bytes.remove_prefix(end);
    while (!bytes.empty() && g_ascii_isspace(bytes.front())) bytes.remove_prefix(1);
    if (bytes.empty()) break;
    if (bytes.front() != ',') throw std::runtime_error("Separador de hidrografia inválido.");
    bytes.remove_prefix(1);
  }
  return output;
}
}

bool EarthBox::intersects(const EarthBox &other) const {
  return left <= other.right && right >= other.left && top <= other.bottom && bottom >= other.top;
}
bool EarthBox::contains(EarthPoint point) const {
  return point.x >= left && point.x <= right && point.y >= top && point.y <= bottom;
}
EarthPoint earth_project(double latitude, double longitude) {
  const auto lat = std::clamp(latitude, -poles, poles) * std::numbers::pi / 180;
  return {(longitude + 180) / 360, 0.5 - std::asinh(std::tan(lat)) / circle};
}
EarthPoint earth_unproject(EarthPoint point) {
  return {point.x * 360 - 180, std::atan(std::sinh((0.5 - point.y) * circle)) * 180 / std::numbers::pi};
}

struct EarthArchive::Data {
  struct Cached { std::shared_ptr<const EarthBlock> block; std::size_t bytes{}, used{}; };
  std::map<std::string, Package, std::less<>> packages;
  std::map<std::string, Cached, std::less<>> cache;
  std::shared_ptr<const EarthBlock> background, labels;
  V::Object regional_places;
  std::size_t clock{}, cache_bytes{};

  std::shared_ptr<const EarthBlock> block(const std::string &package, const std::string &file, auto decode) {
    const auto key = package + "/" + file;
    if (const auto found = cache.find(key); found != cache.end()) {
      found->second.used = ++clock;
      return found->second.block;
    }
    const auto bytes = packages.at(package).checked(file);
    auto loaded = std::make_shared<const EarthBlock>(decode(bytes));
    std::size_t size = loaded->capacity() * sizeof(EarthFeature);
    for (const auto &feature : *loaded) {
      size += feature.name.capacity() + feature.paths.capacity() * sizeof(std::vector<EarthPoint>);
      for (const auto &path : feature.paths) size += path.capacity() * sizeof(EarthPoint);
    }
    cache.emplace(key, Cached{loaded, size, ++clock});
    cache_bytes += size;
    while (cache_bytes > 96 * 1024 * 1024 && cache.size() > 1) {
      const auto oldest = std::min_element(cache.begin(), cache.end(),
          [](const auto &lhs, const auto &rhs) { return lhs.second.used < rhs.second.used; });
      cache_bytes -= oldest->second.bytes;
      cache.erase(oldest);
    }
    return loaded;
  }
};

EarthArchive::EarthArchive(fs::path root, const fs::path &catalog) : data_(std::make_unique<Data>()) {
  const auto c = json::parse(read(catalog, 1024 * 1024));
  if (text(c, "format") != "inde.local-cartographic-references.v1")
    throw std::runtime_error("Catálogo cartográfico incompatível.");
  for (const auto &entry : c.at("packages").as_array()) {
    const auto &name = text(entry, "id");
    if (!name.starts_with("tiny-world-") || fs::path(name).filename() != name)
      throw std::runtime_error("Identidade inválida no catálogo cartográfico.");
    auto source = fs::canonical(root / name);
    const auto checksums = read(source / "SHA256SUMS.json", 1024 * 1024);
    if (hash(checksums) != text(entry, "manifest_sha256"))
      throw std::runtime_error("Versão do acervo diferente da cadastrada: " + name);
    Package package{std::move(source), json::parse(checksums).as_object(), {}};
    if (name != "tiny-world-expanded")
      package.metadata = json::parse(package.checked("dist/manifest.json"));
    data_->packages.emplace(name, std::move(package));
  }
  if (data_->packages.size() != 6)
    throw std::runtime_error("A instalação do INDE está incompleta: faltam bases cartográficas internas.");

  const auto script = data_->packages.at("tiny-world-expanded").checked("dist/regional/tiny-world-regional.js");
  const auto payload = [&](std::string_view marker) {
    const auto start = script.find(marker);
    if (start == script.npos) throw std::runtime_error("Índice regional de localidades ausente.");
    const auto begin = start + marker.size();
    const auto stop = script.find('\n', begin);
    return json::parse(unwrap(std::string_view(script).substr(begin, stop - begin), ""));
  };
  auto geography = std::make_shared<EarthBlock>();
  auto labels = std::make_shared<EarthBlock>();
  load_base(payload("let places = "), *geography, *labels);
  data_->background = std::move(geography);
  data_->labels = std::move(labels);
  data_->regional_places = payload("const regionManifest = ").as_object();
}

EarthArchive::~EarthArchive() = default;

EarthFrame EarthArchive::load(const EarthRequest &request, std::stop_token stop) {
  EarthFrame result{{data_->background, data_->labels}, request.layers};
  const auto active = [&](MapTheme id) { return (request.layers & theme_bit(id)) != 0; };
  if (active(MapTheme::Biomes)) {
    const auto &package = data_->packages.at("tiny-world-biomes");
    result.blocks.push_back(data_->block("tiny-world-biomes", "dist/world.js", [&](const auto &bytes) {
      return biome_world(inflate_json(bytes, "globalThis.TinyBiomesCompressed[\"world\"]="),
                         package.metadata.at("blocks").at("world"));
    }));
  }
  for (const auto style : {EarthStyle::Relief, EarthStyle::Depth}) {
    const bool relief = style == EarthStyle::Relief;
    if (!active(relief ? MapTheme::Relief : MapTheme::Depths)) continue;
    const std::string name = relief ? "tiny-world-relief" : "tiny-world-depths";
    const std::string lod = request.zoom < 5 ? "overview" : relief && request.zoom >= 8 ? "detail" : "regional";
    for (const auto &[id, meta] : data_->packages.at(name).metadata.at("regions").as_object()) {
      if (stop.stop_requested()) return {};
      const auto &counts = meta.at("counts").as_object();
      const auto count = counts.find(lod);
      if (count == counts.end() || count->second.as_integer() <= 0 ||
          !visible(projected(meta.at("bounds")), request.viewport))
        continue;
      const auto key = lod + "/" + id;
      result.blocks.push_back(data_->block(name, "dist/" + key + ".js", [&](const auto &bytes) {
        const auto global = relief ? "globalThis.TinyReliefData" : "globalThis.TinyDepthData";
        return contours(json::parse(unwrap(bytes, std::string(global) + "[\"" + key + "\"]=")), style);
      }));
    }
  }
  if (active(MapTheme::Hydro)) {
    const auto &manifest = data_->packages.at("tiny-world-hydro").metadata;
    const auto scale = number(manifest.at("scale"));
    for (const auto &[id, meta] : manifest.at("blocks").as_object()) {
      if (stop.stop_requested()) return {};
      const auto min_zoom = std::stoi(id);
      if (min_zoom > std::min(request.zoom, 10) || !visible(projected(meta.at("bounds")), request.viewport)) continue;
      result.blocks.push_back(data_->block("tiny-world-hydro", "dist/" + id + ".js", [&](const auto &bytes) {
        return hydro(inflate_json(bytes, "globalThis.TinyHydroCompressed[\"" + id + "\"]="), scale);
      }));
    }
  }
  if (active(MapTheme::Boundaries) && request.zoom >= 4)
    for (const auto &[id, meta] : data_->packages.at("tiny-world-boundaries").metadata.at("blocks").as_object()) {
      if (stop.stop_requested()) return {};
      if (text(meta, "level") == "ADM2" && (request.zoom < 7 || !request.adm2)) continue;
      if (!visible(projected(meta.at("bounds")), request.viewport)) continue;
      result.blocks.push_back(data_->block("tiny-world-boundaries", "dist/" + id + ".js", [&](const auto &bytes) {
        const auto block = json::parse(inflate_json(bytes, "globalThis.TinyBoundariesCompressed[\"" + id + "\"]="));
        return topology(block, meta, false, arcs(block));
      }));
    }
  if (active(MapTheme::Places) && request.zoom > 8) {
    const auto lo = static_cast<int>(std::floor(request.viewport.left * 64));
    const auto hi = static_cast<int>(std::floor(request.viewport.right * 64));
    for (int y = std::max(0, static_cast<int>(std::floor(request.viewport.top * 64)));
         y <= std::min(63, static_cast<int>(std::floor(request.viewport.bottom * 64))); ++y)
      for (int x = lo; x <= hi; ++x) {
        if (stop.stop_requested()) return {};
        const auto id = std::to_string(y * 64 + (x % 64 + 64) % 64);
        if (!data_->regional_places.contains(id)) continue;
        result.blocks.push_back(data_->block("tiny-world-expanded", "dist/regional/regions/" + id + ".js", [&](const auto &bytes) {
          const auto block = json::parse(unwrap(bytes, "globalThis.TinyWorldRegionData[\"" + id + "\"]="));
          EarthBlock places;
          for (const auto &[zoom, points] : block.as_object()) load_labels(points.as_array(), EarthStyle::Place, places);
          return places;
        }));
      }
  }
  return result;
}
}

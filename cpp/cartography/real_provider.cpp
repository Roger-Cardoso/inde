#include "real_provider.hpp"
#include "inde/persistence/json.hpp"
#include "inde/project/manifest.hpp"
#include <cmath>
#include <fstream>
#include <gio/gio.h>
#include <numbers>
#include <sstream>

namespace inde::carto {
namespace {
namespace json = persistence::json;
using V = json::Value;
double n(const V &v) {
  if (auto *i = std::get_if<std::int64_t>(&v.storage()))
    return static_cast<double>(*i);
  return std::get<double>(v.storage());
}
std::string read(const std::filesystem::path &p, std::size_t limit) {
  if (!std::filesystem::is_regular_file(p) ||
      std::filesystem::file_size(p) > limit)
    throw std::runtime_error("Fonte piloto ausente ou excessiva: " +
                             p.string());
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}
std::string hash(const std::string &s) {
  gchar *p = g_compute_checksum_for_data(
      G_CHECKSUM_SHA256, reinterpret_cast<const guchar *>(s.data()), s.size());
  std::string h(p);
  g_free(p);
  return h;
}
std::string checked(const std::filesystem::path &folder,
                    const std::string &relative, std::size_t limit) {
  auto manifest = json::parse(read(folder / "SHA256SUMS.json", 1024 * 1024));
  auto raw = read(folder / relative, limit);
  if (hash(raw) != manifest.at(relative).as_string())
    throw std::runtime_error("Hash divergente no piloto real: " + relative);
  return raw;
}
V unpack(const std::string &script) {
  const auto at = script.find('=');
  if (at == std::string::npos)
    throw std::runtime_error("Envelope de dados inválido.");
  auto raw = script.substr(at + 1);
  while (!raw.empty() && (raw.back() == '\n' || raw.back() == '\r' ||
                          raw.back() == ' ' || raw.back() == ';'))
    raw.pop_back();
  const auto encoded = json::parse(raw).as_string();
  gsize len = 0;
  guchar *bytes = g_base64_decode(encoded.c_str(), &len);
  auto *memory = g_memory_input_stream_new_from_data(
      bytes, static_cast<gssize>(len), g_free);
  auto *decoder = g_zlib_decompressor_new(G_ZLIB_COMPRESSOR_FORMAT_GZIP);
  auto *stream = g_converter_input_stream_new(G_INPUT_STREAM(memory),
                                              G_CONVERTER(decoder));
  g_object_unref(memory);
  g_object_unref(decoder);
  std::string json_data;
  char buffer[8192];
  GError *error = nullptr;
  while (true) {
    const auto count =
        g_input_stream_read(stream, buffer, sizeof(buffer), nullptr, &error);
    if (count <= 0)
      break;
    json_data.append(buffer, static_cast<std::size_t>(count));
    if (json_data.size() > 8 * 1024 * 1024) {
      g_object_unref(stream);
      throw std::runtime_error("Dados reais excedem 8 MiB decodificados.");
    }
  }
  g_object_unref(stream);
  if (error) {
    std::string message = error->message;
    g_error_free(error);
    throw std::runtime_error(message);
  }
  return json::parse(json_data);
}
Coordinate mercator(double x, double y) {
  return {x * 360 - 180, std::atan(std::sinh(std::numbers::pi * (1 - 2 * y))) *
                             180 / std::numbers::pi};
}
} // namespace
std::vector<Region> load_real_pilot(const std::filesystem::path &packages) {
  const auto folder = packages / "tiny-world-boundaries";
  const auto text = checked(folder, "dist/BRA-ADM1.js", 2 * 1024 * 1024),
             metadata = checked(folder, "dist/BRA-ADM1.json", 64 * 1024);
  const auto d = unpack(text), stamp = json::parse(metadata);
  if (!d.at("internalOnly").as_boolean() ||
      stamp.at("iso").as_string() != "BRA" ||
      stamp.at("level").as_string() != "ADM1")
    throw std::runtime_error("Piloto real não corresponde a BRA-ADM1.");
  const auto &meta = stamp.at("metadata");
  const auto &transform = d.at("transform");
  const auto &scale = transform.at("scale").as_array(),
             &offset = transform.at("translate").as_array();
  const auto &arcs = d.at("arcs").as_array(),
             &owners = d.at("owners").as_array(),
             &units = d.at("features").as_array();
  if (arcs.size() != owners.size() || arcs.size() != 56 || units.size() != 27)
    throw std::runtime_error("Contagem inesperada na referência ADM1.");
  Region admin;
  admin.id = project::new_uuid();
  admin.name = "Brasil — limites internos ADM1 (" +
               meta.at("boundaryYearRepresented").as_string() + ")";
  admin.geographic = true;
  admin.frozen = true;
  admin.source = "geoBoundaries gbOpen / BRA-ADM1 / " +
                 meta.at("boundaryID").as_string() + " / ano " +
                 meta.at("boundaryYearRepresented").as_string() + " / " +
                 meta.at("boundaryLicense").as_string() + " / arquivo SHA256 " +
                 hash(text) + " / " + stamp.at("source_url").as_string() +
                 " / somente arcos internos compartilhados";
  for (std::size_t i = 0; i < arcs.size(); ++i) {
    Feature f;
    f.id = project::new_uuid();
    f.region_id = admin.id;
    f.kind = Kind::Boundary;
    f.layer = Layer::Boundaries;
    f.external_id = "BRA-ADM1:" + stamp.at("raw_sha256").as_string() +
                    ":arc:" + std::to_string(i);
    f.note = "Arco compartilhado; proprietários externos: ";
    std::size_t count = 0;
    for (const auto &owner : owners[i].as_array()) {
      const auto at = owner.as_integer();
      if (at < 0 || static_cast<std::size_t>(at) >= units.size())
        throw std::runtime_error("Referência administrativa inválida.");
      const auto &unit = units[static_cast<std::size_t>(at)];
      if (count++)
        f.name += " ↔ ";
      f.name += unit.at("name").as_string();
      f.note += unit.at("id").as_string() + " ";
    }
    if (count < 2)
      throw std::runtime_error("Arco não compartilhado.");
    double x = 0, y = 0;
    std::vector<Point> path;
    for (const auto &v : arcs[i].as_array()) {
      const auto &xy = v.as_array();
      if (xy.size() != 2)
        throw std::runtime_error("Arco inválido.");
      x += n(xy[0]);
      y += n(xy[1]);
      path.push_back(
          {x * n(scale[0]) + n(offset[0]), y * n(scale[1]) + n(offset[1])});
    }
    f.paths.push_back(std::move(path));
    validate(admin, f);
    admin.features.push_back(std::move(f));
  }
  const auto base_folder = packages / "tiny-world-expanded";
  const auto base_raw =
      checked(base_folder, "vendor/tiny-world-all-10000.json", 2 * 1024 * 1024);
  const auto base = json::parse(base_raw);
  Region land;
  land.id = project::new_uuid();
  land.name = "Contexto regional — Tiny World / OSM";
  land.geographic = true;
  land.frozen = true;
  land.source = "tinyworldmap / OpenStreetMap / ODbL-1.0 / geometria "
                "generalizada / snapshot SHA256 " +
                hash(base_raw) + " / recorte de contexto da América do Sul";
  for (const auto &layer : base.as_array())
    if (layer.at("id").as_string() == "country_borders") {
      std::size_t index = 0;
      for (const auto &record : layer.at("paths").as_array()) {
        const auto ordinal = index++;
        const auto &a = record.as_array();
        const auto &bounds = a[1].as_array();
        const auto north_west = mercator(n(bounds[0]), n(bounds[1])),
                   south_east = mercator(n(bounds[2]), n(bounds[3]));
        if (south_east.longitude < -85 || north_west.longitude > -25 ||
            north_west.latitude < -40 || south_east.latitude > 15)
          continue;
        Feature f;
        f.id = project::new_uuid();
        f.region_id = land.id;
        f.kind = Kind::Land;
        f.layer = Layer::Context;
        f.name = "Contexto terrestre " + std::to_string(ordinal);
        f.external_id =
            "tinyworld:" + hash(base_raw) + ":path:" + std::to_string(ordinal);
        f.note = "Polígono generalizado de contexto; não representa parcela "
                 "cadastral ou altitude.";
        auto path = a[0].as_string();
        for (char &c : path)
          if (c == ',')
            c = ' ';
        std::istringstream input(path);
        double x = 0, y = 0;
        std::vector<Point> points;
        std::string token;
        const auto finish = [&] {
          if (points.empty())
            return;
          if (points.size() < 3)
            throw std::runtime_error("Anel de contexto incompleto.");
          f.paths.push_back(std::move(points));
          points.clear();
        };
        while (input >> token) {
          if (token == "M" || token == "Z") {
            finish();
            continue;
          }
          std::size_t used = 0;
          x = std::stod(token, &used);
          if (used != token.size() || !(input >> y))
            throw std::runtime_error("Contorno inválido.");
          const auto g = mercator(x / 800, y / 800);
          points.push_back({g.longitude, g.latitude});
        }
        finish();
        if (f.paths.empty())
          throw std::runtime_error("Contorno de contexto incompleto.");
        validate(land, f);
        land.features.push_back(std::move(f));
      }
    }
  if (land.features.empty())
    throw std::runtime_error("Contexto real vazio.");
  return {std::move(land), std::move(admin)};
}
} // namespace inde::carto

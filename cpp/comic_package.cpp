#include "comic_package.hpp"

#include "publication_package.hpp"
#include <algorithm>
#include <gio/gio.h>
#include <memory>
#include <regex>
#include <set>

namespace inde::publication {
namespace {
namespace fs = std::filesystem;
namespace json = persistence::json;
constexpr std::size_t max_total = 160 * 1024 * 1024;

void require(bool condition, const std::string &message) {
  if (!condition)
    throw std::runtime_error(message);
}

bool public_file(const std::string &name) {
  static const std::regex alphabet("[A-Za-z0-9_./-]+");
  static const std::set<std::string> suffixes{
    ".html", ".css", ".js", ".png", ".jpg", ".webp", ".gif", ".ttf", ".otf", ".woff", ".woff2"};
  if (name == ".nojekyll")
    return true;
  const fs::path path(name);
  if (path.is_absolute() || !std::regex_match(name, alphabet) ||
      name.find("//") != name.npos || !suffixes.contains(path.extension().string()))
    return false;
  return std::ranges::none_of(path, [](const auto &part) { return part == "." || part == ".."; });
}

std::string unpack(const std::string &encoded) {
  if (encoded.empty())
    return {};
  require(encoded.size() <= 45 * 1024 * 1024, "Arquivo público de quadrinhos muito extenso.");
  gsize length{};
  const std::unique_ptr<guchar, decltype(&g_free)> bytes(g_base64_decode(encoded.c_str(), &length), &g_free);
  const std::unique_ptr<gchar, decltype(&g_free)> canonical(g_base64_encode(bytes.get(), length), &g_free);
  require(encoded == canonical.get(), "Arquivo público de quadrinhos malformado.");
  return {reinterpret_cast<const char *>(bytes.get()), length};
}


}

void package_comic(const fs::path &snapshot, const fs::path &destination, const std::string &expected_hash) {
  const auto payload = [&] {
    const auto bytes = read_publication_file(snapshot, 224 * 1024 * 1024);
    require(hash(bytes) == expected_hash, "O retrato público mudou. Prepare os quadrinhos novamente.");
    return json::parse(bytes);
  }();
  require(payload.at("protocol").as_string() == "inde.web.comic" &&
          payload.at("version").as_integer() == 1 && payload.at("media").as_string() == "comic",
          "Retrato de quadrinhos incompatível.");
  const auto site = site_from_json(payload.at("site"));
  validate_pages_location(site);
  require(!site.removed && std::regex_match(site.base_path, std::regex("(/[A-Za-z0-9_-]+)*")),
          "O Site foi retirado ou o caminho base é inválido.");
  const auto &files = payload.at("files").as_object();
  require(files.size() >= 7 && files.size() <= 2000 && files.contains("index.html") &&
          files.contains("home/index.html") && files.contains(".nojekyll"),
          "A edição de quadrinhos precisa das entradas públicas do Site.");
  SitePackage package(destination);
  std::size_t total{};
  for (const auto &[name, value] : files) {
    require(public_file(name), "Caminho público inválido: " + name);
    const auto bytes = unpack(value.as_string());
    total += bytes.size();
    require(total <= max_total, "O pacote de quadrinhos excede 160 MiB.");
    package.put(name, bytes);
  }
  package.finish(site, "inde-comic-cpp-01", true, false);
}
}

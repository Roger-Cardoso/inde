#include "publication_package.hpp"

#include <fstream>
#include <gio/gio.h>
#include <memory>

namespace inde::publication {
namespace {
namespace fs = std::filesystem;
namespace json = persistence::json;

void require(bool condition, const std::string &message) {
  if (!condition)
    throw std::runtime_error(message);
}

void zip(const fs::path &site, const fs::path &archive) {
  const auto launcher = std::unique_ptr<GSubprocessLauncher, decltype(&g_object_unref)>(
      g_subprocess_launcher_new(G_SUBPROCESS_FLAGS_NONE), &g_object_unref);
  g_subprocess_launcher_set_cwd(launcher.get(), site.c_str());
  g_subprocess_launcher_unsetenv(launcher.get(), "ZIPOPT");
  const char *arguments[]{"zip", "-q", "-r", "-D", archive.c_str(), ".", nullptr};
  GError *error{};
  const auto process = std::unique_ptr<GSubprocess, decltype(&g_object_unref)>(
      g_subprocess_launcher_spawnv(launcher.get(), arguments, &error), &g_object_unref);
  g_clear_error(&error);
  require(static_cast<bool>(process), "O compactador zip precisa estar instalado para preparar o Site.");
  const bool complete = g_subprocess_wait_check(process.get(), nullptr, &error);
  g_clear_error(&error);
  require(complete, "Falha ao compactar o pacote público.");
}

void promote(const fs::path &source, const fs::path &destination) {
  const auto file = std::unique_ptr<GFile, decltype(&g_object_unref)>(g_file_new_for_path(source.c_str()), &g_object_unref);
  const auto target = std::unique_ptr<GFile, decltype(&g_object_unref)>(g_file_new_for_path(destination.c_str()), &g_object_unref);
  GError *error{};
  const bool moved = g_file_move(file.get(), target.get(), G_FILE_COPY_NO_FALLBACK_FOR_MOVE,
                                nullptr, nullptr, nullptr, &error);
  g_clear_error(&error);
  require(moved, "A pasta de destino mudou durante a geração.");
}
}

std::string read_publication_file(const fs::path &path, std::uintmax_t limit) {
  require(fs::is_regular_file(path) && !fs::is_symlink(path), "Arquivo indisponível: " + path.filename().string());
  const auto size = fs::file_size(path);
  require(size <= limit, "Arquivo acima do limite: " + path.filename().string());
  std::ifstream stream(path, std::ios::binary);
  std::string bytes(static_cast<std::size_t>(size), '\0');
  require(static_cast<bool>(stream.read(bytes.data(), static_cast<std::streamsize>(size))) &&
          stream.peek() == std::char_traits<char>::eof(), "O arquivo mudou durante a leitura.");
  return bytes;
}

void write_publication_file(const fs::path &destination, std::string_view bytes) {
  fs::create_directories(destination.parent_path());
  std::ofstream stream(destination, std::ios::binary);
  stream.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
  stream.close();
  require(static_cast<bool>(stream), "Falha ao gravar " + destination.filename().string() + ".");
}

std::string publication_domain(const std::string &origin) {
  if (origin.empty())
    return {};
  const auto uri = std::unique_ptr<GUri, decltype(&g_uri_unref)>(
      g_uri_parse(origin.c_str(), G_URI_FLAGS_NONE, nullptr), &g_uri_unref);
  require(uri && g_uri_get_host(uri.get()) && *g_uri_get_host(uri.get()) && g_uri_get_scheme(uri.get()) &&
          std::string_view(g_uri_get_scheme(uri.get())) == "https" &&
          !g_uri_get_userinfo(uri.get()) && g_uri_get_port(uri.get()) < 0 &&
          (!g_uri_get_path(uri.get()) || !*g_uri_get_path(uri.get())) &&
          !g_uri_get_query(uri.get()) && !g_uri_get_fragment(uri.get()),
          "Use uma origem HTTPS sem porta nem caminho.");
  const auto host = std::unique_ptr<char, decltype(&g_free)>(g_ascii_strdown(g_uri_get_host(uri.get()), -1), &g_free);
  const std::string value(host.get());
  require(value.find_first_of("\r\n") == value.npos, "Domínio público inválido.");
  return value;
}

SitePackage::SitePackage(fs::path destination) : destination_(std::move(destination)) {
  require(!fs::exists(destination_) && !fs::is_symlink(destination_), "A pasta de geração precisa ser nova.");
  fs::create_directories(destination_.parent_path());
  auto candidate = (destination_.parent_path() / ".geracao-XXXXXX").string();
  require(g_mkdtemp(candidate.data()) != nullptr, "Não foi possível reservar uma área de geração.");
  staging_ = std::move(candidate);
}

SitePackage::~SitePackage() {
  std::error_code error;
  fs::remove_all(staging_, error);
}

void SitePackage::put(const fs::path &relative, std::string_view contents) {
  require(!relative.empty() && !relative.is_absolute() && relative.has_filename(),
          "Caminho público inválido.");
  for (const auto &component : relative)
    require(component != "." && component != "..", "Caminho público inválido.");
  const auto key = relative.generic_string();
  require(files_.emplace(key, hash(std::string(contents))).second, "Arquivo público repetido: " + key);
  write_publication_file(staging_ / "site" / relative, contents);
}

void SitePackage::put_json(const fs::path &relative, const V &value) {
  put(relative, json::serialize(value, true));
}

void SitePackage::finish(const Site &site, std::string_view engine, bool comic, bool pages) {
  const auto host = publication_domain(site.origin);
  if (!host.empty() && !host.ends_with(".github.io"))
    put("CNAME", host + '\n');
  else if (pages)
    put("CNAME", "");
  O receipt{{"schema_version", 1}, {"motor", std::string(engine)}, {"arquivos", files_}};
  if (comic)
    receipt.emplace("media", "comic");
  put_json("inde-publicacao.json", receipt);
  if (pages) {
    put_json(pages_manifest_name, pages_manifest(files_));
    write_publication_file(staging_ / "github-destino.json", json::serialize(
        O{{"repositorio", site.repository}, {"branch", site.branch}}, true));
  }
  write_publication_file(staging_ / "previa.json", json::serialize(O{{"caminho_base", site.base_path}}, true));
  zip(staging_ / "site", staging_ / "site-publico.zip");

  std::vector<fs::path> installed;
  installed.reserve(3);
  try {
    for (const auto *name : {"previa.json", "site-publico.zip", "github-destino.json"}) {
      if (!pages && std::string_view(name) == "github-destino.json")
        continue;
      auto target = destination_.parent_path() / name;
      promote(staging_ / name, target);
      installed.push_back(std::move(target));
    }
    promote(staging_ / "site", destination_);
  } catch (...) {
    for (const auto &path : installed) {
      std::error_code error;
      fs::remove(path, error);
    }
    throw;
  }
}
}

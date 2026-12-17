#include "comments_client.hpp"
#include "service_http.hpp"
#include <fstream>
#include <gio/gio.h>
#include <memory>
#include <set>

namespace inde::comments {
namespace {
using O = V::Object;
using A = V::Array;
namespace json = persistence::json;
void require(bool yes, const char *message) {
  if (!yes)
    throw std::runtime_error(message);
}
bool origin(const std::string &text) {
  auto *u = g_uri_parse(text.c_str(), G_URI_FLAGS_NONE, nullptr);
  if (!u)
    throw std::runtime_error("Origem do serviço inválida.");
  const std::string host = g_uri_get_host(u) ? g_uri_get_host(u) : "",
                    scheme = g_uri_get_scheme(u) ? g_uri_get_scheme(u) : "";
  const auto *path = g_uri_get_path(u);
  const bool local = host == "127.0.0.1" || host == "localhost";
  const bool valid = !host.empty() &&
                     (scheme == "https" || (scheme == "http" && local)) &&
                     !g_uri_get_userinfo(u) && !g_uri_get_query(u) &&
                     !g_uri_get_fragment(u) && (!path || !*path);
  g_uri_unref(u);
  require(valid, "Use uma origem HTTPS sem caminho. HTTP é restrito à "
                 "demonstração em loopback.");
  return local;
}
std::string escaped(const std::string &text) {
  auto *p = g_uri_escape_string(text.c_str(), nullptr, false);
  std::string out = p;
  g_free(p);
  return out;
}
std::string identity(const V &item) {
  const auto id = item.at("id").as_string();
  require(g_uuid_string_is_valid(id.c_str()),
          "Identidade de comentário inválida.");
  return id;
}
} // namespace
std::filesystem::path default_credential() {
  return std::filesystem::path(g_get_home_dir()) /
         ".config/literature/comments-admin.json";
}
Client::Client(std::string api, std::string site,
               const std::filesystem::path &file)
    : api_(std::move(api)), site_(std::move(site)) {
  loopback_ = origin(api_);
  origin(site_);
  require(std::filesystem::is_regular_file(file) &&
              !std::filesystem::is_symlink(file) &&
              std::filesystem::file_size(file) <= 65536,
          "Credencial privada indisponível.");
  const auto mode = std::filesystem::status(file).permissions();
  require((mode & (std::filesystem::perms::group_all |
                   std::filesystem::perms::others_all)) ==
              std::filesystem::perms::none,
          "Proteja o arquivo privado com permissão 600 antes de conectar.");
  std::ifstream input(file);
  std::string bytes((std::istreambuf_iterator<char>(input)), {});
  const auto data = json::parse(bytes);
  require(data.at("api_url").as_string() == api_,
          "A credencial pertence a outro serviço.");
  if (data.as_object().contains("site_origin"))
    require(data.at("site_origin").as_string() == site_,
            "A credencial pertence a outro Site.");
  token_ = services::credential_token(data);
  require(token_.size() >= 32 && token_.size() <= 4096,
          "Credencial administrativa incompleta.");
  for (unsigned char c : token_)
    require(c >= 33 && c <= 126, "Credencial administrativa inválida.");
}
V Client::call(const std::string &path, const std::string &method,
               const V &payload) const {
  require(path.starts_with("/v1/admin/") || path == "/v1/health",
          "Rota de comentários inválida.");
  const auto response = services::http(method, api_ + path,
      payload.is_null() ? "" : json::serialize(payload, false), "application/json",
      {{"Authorization", "Bearer " + token_}, {"Origin", site_}});
  require(response.body.size() <= 2000000, "Resposta excessiva.");
  const auto status = std::to_string(response.status);
  V data;
  try {
    data = json::parse(response.body);
  } catch (...) {
    throw std::runtime_error("O serviço respondeu em formato incompatível.");
  }
  if (status[0] != '2') {
    if (status == "401")
      throw std::runtime_error(
          "Credencial de moderação recusada. Reconecte o serviço.");
    if (status == "409")
      throw std::runtime_error(
          "O comentário mudou ou foi removido. Atualize antes de decidir.");
    throw std::runtime_error("O serviço recusou a operação (HTTP " + status +
                             ").");
  }
  return data;
}
V Client::health() const {
  auto h = call("/v1/health");
  require(h.at("service").as_string() == "literature-comments" &&
              h.at("ready").as_boolean(),
          "Serviço ainda não pronto.");
  require(h.as_object().contains("moderation_revision") &&
              h.at("moderation_revision").as_boolean(),
          "Atualize a implantação para habilitar a moderação com revisão.");
  return h;
}
V Client::page(const std::string &status, std::int64_t after,
               const std::string &search, const std::string &thread) const {
  require(
      std::set<std::string>{"pending", "approved", "hidden", "all"}.contains(
          status) &&
          after >= 0 && search.size() <= 400 && thread.size() <= 2048,
      "Filtro de comentários inválido.");
  auto p = call("/v1/admin/comments?status=" + status + "&after=" +
                std::to_string(after) + "&limit=50&q=" + escaped(search) +
                "&thread=" + escaped(thread));
  require(p.at("items").as_array().size() <= 50,
          "Página de comentários excessiva.");
  if (!p.at("next").is_null())
    require(p.at("next").as_integer() > after,
            "Paginação inválida no serviço.");
  return p;
}
V Client::topics() const { return call("/v1/admin/reactions?limit=100"); }
V Client::decide(const V &item, const std::string &status) const {
  require(
      std::set<std::string>{"pending", "approved", "hidden"}.contains(status),
      "Decisão inválida.");
  return call(
      "/v1/admin/comments/" + identity(item), "PATCH",
      O{{"status", status}, {"expected_updated_at", item.at("updated_at")}});
}
V Client::spoiler(const V &item, bool value) const {
  return call(
      "/v1/admin/comments/" + identity(item), "PATCH",
      O{{"spoiler", value}, {"expected_updated_at", item.at("updated_at")}});
}
V Client::erase(const V &item) const {
  return call("/v1/admin/comments/" + identity(item) + "?expected_updated_at=" +
                  std::to_string(item.at("updated_at").as_integer()),
              "DELETE");
}
V Client::export_all() const {
  A items;
  std::int64_t after = 0;
  for (int page_index = 0; page_index < 2000; ++page_index) {
    auto data = page("all", after);
    for (const auto &item : data.at("items").as_array())
      items.push_back(item);
    if (data.at("next").is_null())
      return O{{"schema_version", 1},
               {"api_url", api_},
               {"comentarios", std::move(items)}};
    after = data.at("next").as_integer();
  }
  throw std::runtime_error("Exportação acima de 100.000 comentários.");
}
void Client::export_private(const std::filesystem::path &path) const {
  require(!std::filesystem::is_symlink(path),
          "O destino privado não pode ser um vínculo simbólico.");
  const auto bytes = json::serialize(export_all(), true);
  GError *error = nullptr;
  const bool ok = g_file_set_contents_full(
      path.c_str(), bytes.c_str(), static_cast<gssize>(bytes.size()),
      static_cast<GFileSetContentsFlags>(G_FILE_SET_CONTENTS_CONSISTENT |
                                         G_FILE_SET_CONTENTS_DURABLE),
      0600, &error);
  g_clear_error(&error);
  require(ok, "Falha ao exportar a cópia privada.");
  std::filesystem::permissions(path, std::filesystem::perms::owner_read |
                                         std::filesystem::perms::owner_write);
}
} // namespace inde::comments

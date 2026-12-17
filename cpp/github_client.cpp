#include "github_client.hpp"
#include <algorithm>
#include <chrono>
#include <regex>
#include <set>
#include <thread>
namespace inde::github {
namespace json = persistence::json;
using services::require;
using services::text;
namespace {
bool has(const V &v, const char *key) { return v.as_object().contains(key); }
std::int64_t now() { return g_get_real_time() / 1000000; }
void local_url(const std::string &url) {
  auto *uri = g_uri_parse(url.c_str(), G_URI_FLAGS_NONE, nullptr);
  const bool valid = uri && g_uri_get_scheme(uri) &&
                     std::string(g_uri_get_scheme(uri)) == "http" &&
                     g_uri_get_host(uri) &&
                     std::string(g_uri_get_host(uri)) == "127.0.0.1" &&
                     !g_uri_get_userinfo(uri) && !g_uri_get_query(uri) &&
                     !g_uri_get_fragment(uri) && g_uri_get_port(uri) > 1024;
  if (uri)
    g_uri_unref(uri);
  require(valid, "O provedor GitHub fictício precisa estar em loopback.");
}
std::string form(const O &data) {
  std::string out;
  for (const auto &[k, v] : data) {
    if (!out.empty())
      out += '&';
    out += services::escape(k) + '=' + services::escape(v.as_string());
  }
  return out;
}
struct CancelScope {
  GCancellable *value;
  explicit CancelScope(GCancellable *v) : value(v) {
    g_cancellable_push_current(v);
  }
  ~CancelScope() { g_cancellable_pop_current(value); }
};
} // namespace
fs::path resources_root() {
  const auto *p = g_getenv("INDE_PUBLICACAO_RECURSOS");
  return p ? fs::path(p) : fs::current_path();
}
Configuration Configuration::load(const fs::path &root) {
  Configuration c;
  c.resources = root;
  const auto path = root / "recursos/servicos/github-app.json";
  if (fs::exists(path)) {
    const auto v = services::read_json(path);
    c.client_id = text(v, "client_id");
    c.app_slug = text(v, "app_slug");
  }
  if (const auto *demo = g_getenv("INDE_GITHUB_DEMO_CONFIG")) {
    const auto v = services::read_json(demo, true);
    c.client_id = text(v, "client_id");
    c.app_slug = "inde-demo";
    c.api = text(v, "api");
    c.oauth = text(v, "oauth");
    c.demo = true;
    local_url(c.api);
    local_url(c.oauth);
  }
  require(
      c.app_slug.empty() ||
          std::regex_match(c.app_slug, std::regex("[a-z0-9][a-z0-9-]{0,99}")),
      "Slug da GitHub App inválido.");
  return c;
}
Client::Client(Configuration c)
    : config_(std::move(c)), vault_(config_.demo),
      cancel_(g_cancellable_new()) {}
Client::~Client() { g_object_unref(cancel_); }
void Client::cancel() { g_cancellable_cancel(cancel_); }
void Client::reset_cancellation() { g_cancellable_reset(cancel_); }
void Client::pause(unsigned seconds) {
  const auto until =
      std::chrono::steady_clock::now() + std::chrono::seconds(seconds);
  do {
    require(!g_cancellable_is_cancelled(cancel_), "Conexão GitHub cancelada.");
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  } while (std::chrono::steady_clock::now() < until);
}
V Client::oauth(const std::string &path, const O &body) {
  const auto response =
      services::http("POST", config_.oauth + path, form(body),
                     "application/x-www-form-urlencoded",
                     {{"Accept", "application/json"}}, cancel_);
  V result;
  try {
    result = json::parse(response.body);
  } catch (const std::exception &) {
    throw std::runtime_error("O GitHub não confirmou a autorização (HTTP " +
                             std::to_string(response.status) +
                             "). Tente novamente.");
  }
  require((response.status >= 200 && response.status < 300) ||
              (response.status == 400 && has(result, "error")),
          "O GitHub não confirmou a autorização (HTTP " +
              std::to_string(response.status) + "). Tente novamente.");
  return result;
}
V Client::request_api(const std::string &path, const std::string &method,
                      const V &body, const std::string &token, bool missing) {
  require(path.starts_with('/') && !path.starts_with("//") &&
              path.find_first_of("\r\n#") == path.npos,
          "Rota GitHub inválida.");
  require(!token.empty() && token.size() < 4096 &&
              std::ranges::all_of(
                  token, [](unsigned char c) { return c >= 33 && c <= 126; }),
          "Reconecte este computador ao GitHub.");
  const auto r = services::http(
      method, config_.api + path,
      body.is_null() ? "" : json::serialize(body, false), "application/json",
      {{"Accept", "application/vnd.github+json"},
       {"Authorization", "Bearer " + token},
       {"X-GitHub-Api-Version", "2026-03-10"}},
      cancel_);
  if (r.status == 404 && missing)
    return {};
  require(
      r.status != 401,
      "A sessão GitHub expirou ou foi revogada. Conecte a conta novamente.");
  require(r.status != 403,
          "O GitHub recusou o acesso. Confira a instalação da App, as "
          "permissões do repositório e as regras da branch.");
  require(r.status != 404, "Repositório, branch ou recurso indisponível. "
                           "Confira a seleção de repositórios da GitHub App.");
  require(r.status != 409 && r.status != 422,
          "O GitHub recusou a atualização. Confira se a branch mudou, está "
          "protegida ou se o repositório precisa de um primeiro commit.");
  require(r.status >= 200 && r.status < 300,
          "A operação GitHub não foi confirmada (HTTP " +
              std::to_string(r.status) +
              "). Confira a conexão e tente novamente.");
  return r.body.empty() ? V{} : json::parse(r.body);
}
void Client::save_tokens(const V &response, const V &identity) {
  auto data = response.as_object();
  data["user_id"] = identity.at("id");
  data["login"] = identity.at("login");
  data["expires_at"] = has(response, "expires_in")
                           ? now() + response.at("expires_in").as_integer()
                           : std::int64_t{};
  require(!text(response, "access_token").empty(),
          "Autorização GitHub incompleta.");
  vault_.put("github.oauth", json::serialize(data, false));
  services::private_write(services::profile_root() / "github-account.json",
                          json::serialize(O{{"id", identity.at("id")},
                                            {"login", identity.at("login")},
                                            {"api", config_.api}}));
}
V Client::tokens() {
  std::string raw;
  try {
    raw = vault_.get("github.oauth");
  } catch (const std::exception &e) {
    throw std::runtime_error(
        std::string("Conecte este computador ao GitHub. ") + e.what());
  }
  auto stored = json::parse(raw);
  if (stored.at("expires_at").as_integer() != 0 &&
      stored.at("expires_at").as_integer() < now() + 60) {
    require(!text(stored, "refresh_token").empty(),
            "Conecte o GitHub novamente para renovar a sessão.");
    auto next = oauth("/oauth/access_token",
                      O{{"client_id", config_.client_id},
                        {"grant_type", "refresh_token"},
                        {"refresh_token", stored.at("refresh_token")}});
    require(!has(next, "error") && has(next, "access_token"),
            "Não foi possível renovar a sessão GitHub. Conecte novamente.");
    if (!has(next, "refresh_token")) {
      auto values = next.as_object();
      values["refresh_token"] = stored.at("refresh_token");
      next = values;
    }
    const auto identity =
        request_api("/user", "GET", {}, text(next, "access_token"));
    require(
        identity.at("id").as_integer() == stored.at("user_id").as_integer(),
        "A renovação GitHub recebeu outra conta. Reconecte a conta desejada.");
    save_tokens(next, identity);
    stored = json::parse(vault_.get("github.oauth"));
  }
  return stored;
}
V Client::api(const std::string &path, const std::string &method, const V &body,
              bool missing) {
  CancelScope scope(cancel_);
  return request_api(path, method, body, text(tokens(), "access_token"),
                     missing);
}
void Client::login(const std::function<void(const V &)> &display) {
  g_cancellable_reset(cancel_);
  CancelScope scope(cancel_);
  require(!config_.client_id.empty(),
          "O cadastro da GitHub App do INDE precisa do Client ID público para "
          "conectar.");
  const auto availability = vault_.availability();
  require(availability.at("available").as_boolean(),
          text(availability, "message"));
  const auto code = oauth("/device/code", O{{"client_id", config_.client_id},
                                            {"scope", "offline_access"}});
  require(
      text(code, "error") != "device_flow_disabled",
      "Habilite Enable Device Flow no cadastro da GitHub App do INDE e salve.");
  require(!has(code, "error"), "O cadastro GitHub não confirmou o Client ID do "
                               "INDE. Confira o cadastro da App.");
  require(text(code, "verification_uri") == "https://github.com/login/device" ||
              config_.demo,
          "O GitHub retornou outro endereço de autorização.");
  const auto seconds = code.at("expires_in").as_integer(),
             interval = code.at("interval").as_integer();
  require(seconds > 0 && seconds <= 1800 && interval >= 1 && interval <= 300,
          "Prazo de autorização GitHub inválido.");
  const auto deadline =
      std::chrono::steady_clock::now() + std::chrono::seconds(seconds);
  display(O{{"user_code", code.at("user_code")},
            {"verification_uri", code.at("verification_uri")},
            {"expires_in", seconds}});
  unsigned wait = static_cast<unsigned>(interval);
  while (std::chrono::steady_clock::now() < deadline) {
    pause(wait);
    require(std::chrono::steady_clock::now() < deadline,
            "O código GitHub expirou. Conecte novamente.");
    const auto response = oauth(
        "/oauth/access_token",
        O{{"client_id", config_.client_id},
          {"device_code", code.at("device_code")},
          {"grant_type", "urn:ietf:params:oauth:grant-type:device_code"}});
    const auto error = text(response, "error");
    if (error == "authorization_pending")
      continue;
    if (error == "slow_down") {
      wait += 5;
      if (has(response, "interval"))
        wait =
            std::max(wait, static_cast<unsigned>(std::clamp<std::int64_t>(
                               response.at("interval").as_integer(), 1, 300)));
      require(wait <= 300,
              "Aguarde antes de tentar conectar o GitHub novamente.");
      continue;
    }
    require(error != "access_denied",
            "A autorização GitHub foi recusada ou cancelada.");
    require(error != "expired_token" && error != "token_expired",
            "O código GitHub expirou. Conecte novamente.");
    require(
        error.empty() && has(response, "access_token"),
        "A autorização GitHub não foi concluída. Confira o cadastro da App.");
    const auto identity =
        request_api("/user", "GET", {}, text(response, "access_token"));
    save_tokens(response, identity);
    return;
  }
  throw std::runtime_error("O código GitHub expirou. Conecte novamente.");
}
void Client::disconnect() {
  g_cancellable_reset(cancel_);
  CancelScope scope(cancel_);
  vault_.erase("github.oauth");
  const auto path = services::profile_root() / "github-account.json";
  if (fs::is_regular_file(path))
    fs::remove(path);
}
V Client::user() {
  g_cancellable_reset(cancel_);
  return api("/user");
}
void Client::validate_repository(const std::string &repo) {
  require(std::regex_match(
              repo, std::regex("[A-Za-z0-9][A-Za-z0-9-]*/[A-Za-z0-9_.-]+")),
          "Escolha um repositório no formato dono/nome.");
}
V Client::repository(const std::string &repo) {
  g_cancellable_reset(cancel_);
  validate_repository(repo);
  const auto r = api("/repos/" + repo);
  require(!r.at("archived").as_boolean(), "O repositório está arquivado.");
  return r;
}
A Client::branches(const std::string &repo) {
  g_cancellable_reset(cancel_);
  validate_repository(repo);
  A all;
  for (int page = 1; page <= 100; ++page) {
    const auto v = api("/repos/" + repo +
                       "/branches?per_page=100&page=" + std::to_string(page));
    const auto &batch = v.as_array();
    all.insert(all.end(), batch.begin(), batch.end());
    if (batch.size() < 100)
      return all;
  }
  throw std::runtime_error("A lista de branches excede o limite desta seleção. "
                           "Informe a branch no Site.");
}
A Client::repositories() {
  g_cancellable_reset(cancel_);
  A all;
  std::set<std::int64_t> ids;
  for (int page = 1; page <= 100; ++page) {
    const auto installations =
        api("/user/installations?per_page=100&page=" + std::to_string(page));
    const auto &batch = installations.at("installations").as_array();
    for (const auto &installation : batch) {
      const auto id = installation.at("id").as_integer();
      require(id > 0, "Instalação GitHub inválida.");
      for (int repos = 1; repos <= 100; ++repos) {
        const auto response =
            api("/user/installations/" + std::to_string(id) +
                "/repositories?per_page=100&page=" + std::to_string(repos));
        const auto &items = response.at("repositories").as_array();
        for (const auto &r : items)
          if (!r.at("archived").as_boolean() &&
              ids.insert(r.at("id").as_integer()).second)
            all.push_back(r);
        require(all.size() <= 10000, "A lista excede 10 mil repositórios. "
                                     "Restrinja a instalação da App.");
        if (items.size() < 100)
          break;
        require(repos < 100,
                "A lista de repositórios excede o limite desta seleção.");
      }
    }
    if (batch.size() < 100)
      return all;
  }
  throw std::runtime_error(
      "A lista de instalações excede o limite desta seleção.");
}
} // namespace inde::github

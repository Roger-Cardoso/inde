#include "service_manager.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <glib.h>
#include <memory>
#include <regex>
#include <set>
#include <thread>
namespace inde::services {
namespace json = persistence::json;
namespace {
struct CancelScope {
  GCancellable *value;
  explicit CancelScope(GCancellable *v) : value(v) {
    g_cancellable_push_current(v);
  }
  ~CancelScope() { g_cancellable_pop_current(value); }
};
constexpr auto scopes =
    "account-settings.read user-details.read workers-scripts.admin d1.write "
    "challenge-widgets.write offline_access";
std::int64_t now() { return g_get_real_time() / 1000000; }
bool has(const V &v, const std::string &k) { return v.as_object().contains(k); }
std::string account_path(const std::string &a) {
  require(std::regex_match(a, std::regex("[a-f0-9]{32}")),
          "Escolha uma conta válida.");
  return "/accounts/" + a;
}
void worker_name(const std::string &name) {
  require(std::regex_match(name, std::regex("[a-z0-9][a-z0-9-]{2,62}")),
          "Use um nome de serviço com 3 a 63 letras minúsculas, números ou "
          "hífens.");
}
std::string database_path(const V &p) {
  const auto id = text(p, "database_id");
  require(g_uuid_string_is_valid(id.c_str()), "Banco do serviço inválido.");
  return account_path(text(p, "account_id")) + "/d1/database/" + id;
}
std::string worker_path(const V &p) {
  worker_name(text(p, "worker"));
  return account_path(text(p, "account_id")) + "/workers/scripts/" +
         text(p, "worker");
}
V decoded(const HttpResponse &r) {
  require(r.status >= 200 && r.status < 300,
          "Cloudflare não confirmou a operação (HTTP " +
              std::to_string(r.status) + "). Confira a autorização e retome.");
  auto v = json::parse(r.body);
  if (has(v, "success"))
    require(v.at("success").as_boolean(),
            "Cloudflare recusou a operação; confira as permissões.");
  return v;
}
std::string base64url(const std::string &raw) {
  gchar *value =
      g_base64_encode(reinterpret_cast<const guchar *>(raw.data()), raw.size());
  std::string out(value);
  g_free(value);
  std::replace(out.begin(), out.end(), '+', '-');
  std::replace(out.begin(), out.end(), '/', '_');
  while (!out.empty() && out.back() == '=')
    out.pop_back();
  return out;
}
std::string challenge(const std::string &verifier) {
  auto *sum = g_checksum_new(G_CHECKSUM_SHA256);
  g_checksum_update(sum, reinterpret_cast<const guchar *>(verifier.data()),
                    verifier.size());
  std::array<guint8, 32> bytes{};
  gsize size = bytes.size();
  g_checksum_get_digest(sum, bytes.data(), &size);
  g_checksum_free(sum);
  return base64url(
      std::string(reinterpret_cast<const char *>(bytes.data()), size));
}
V manifest(const fs::path &root) {
  O files;
  const auto service = root / "servicos/comentarios";
  files["src/worker.mjs"] = sha256(read_file(service / "src/worker.mjs"));
  std::vector<fs::path> paths;
  for (const auto &entry : fs::directory_iterator(service / "migrations"))
    if (entry.path().extension() == ".sql")
      paths.push_back(entry.path());
  std::sort(paths.begin(), paths.end());
  for (const auto &p : paths)
    files["migrations/" + p.filename().string()] = sha256(read_file(p));
  require(paths.size() == 4, "O pacote de comentários está incompleto.");
  return files;
}
std::string form(const O &fields) {
  std::string out;
  for (const auto &[k, v] : fields) {
    if (!out.empty())
      out += '&';
    out += escape(k) + '=' + escape(v.as_string());
  }
  return out;
}
} // namespace
Configuration Configuration::load(const fs::path &resources) {
  Configuration c;
  c.resources = resources;
  const auto path = resources / "recursos/servicos/cloudflare-oauth.json";
  if (fs::exists(path))
    c.client_id = text(read_json(path), "client_id");
  if (const auto *demo = g_getenv("INDE_SERVICES_DEMO_CONFIG")) {
    const auto d = read_json(demo, true);
    c.api = text(d, "api");
    c.oauth = text(d, "oauth");
    c.client_id = text(d, "client_id");
    c.redirect = text(d, "redirect", c.redirect);
    c.demo = true;
    for (const auto &url : {c.api, c.oauth}) {
      auto *u = g_uri_parse(url.c_str(), G_URI_FLAGS_NONE, nullptr);
      const bool ok = u && std::string(g_uri_get_scheme(u)) == "http" &&
                      g_uri_get_host(u) &&
                      std::string(g_uri_get_host(u)) == "127.0.0.1" &&
                      !g_uri_get_userinfo(u);
      if (u)
        g_uri_unref(u);
      require(ok, "O provedor fictício deve estar em loopback.");
    }
  }
  return c;
}
Manager::Manager(Configuration c)
    : config_(std::move(c)), vault_(config_.demo),
      cancel_(g_cancellable_new()) {}
Manager::~Manager() { g_object_unref(cancel_); }
V installation_report(const fs::path &resources) {
  A checks;
  bool ready = true;
  const auto check = [&](const std::string &name, auto task) {
    try {
      const auto message = task();
      checks.emplace_back(O{{"check", name}, {"passed", true},
                            {"message", message}});
    } catch (const std::exception &e) {
      ready = false;
      checks.emplace_back(O{{"check", name}, {"passed", false},
                            {"message", e.what()}});
    }
  };
  check("oauth", [&] {
    const auto c = Configuration::load(resources);
    require(!c.client_id.empty(),
            "A configuração de conexão está ausente. Reinstale o pacote "
            "completo do INDE.");
    return std::string("Configuração de conexão incluída no aplicativo.");
  });
  check("comments_package", [&] {
    static_cast<void>(manifest(resources));
    return std::string("Serviço de comentários e quatro migrações disponíveis.");
  });
  check("vault", [&] {
    const auto c = Configuration::load(resources);
    const auto status = Vault(c.demo).availability();
    require(status.at("available").as_boolean(), text(status, "message"));
    return text(status, "message");
  });
  check("browser", [&] {
    if (Configuration::load(resources).demo)
      return std::string("Retorno de navegador emulado na demonstração.");
    auto *program = g_find_program_in_path("xdg-open");
    const bool found = program;
    g_free(program);
    require(found, "Instale xdg-utils para abrir a autorização no navegador.");
    return std::string("Abertura do navegador disponível; nenhum navegador "
                       "foi aberto nesta conferência.");
  });
  return O{{"ready", ready}, {"checks", checks},
           {"cloudflare_accessed", false}, {"credentials_read", false},
           {"credentials_written", false},
           {"scope", "local_installation_only"}};
}
V Manager::check_installation() const {
  return installation_report(config_.resources);
}
void Manager::cancel() { g_cancellable_cancel(cancel_); }
void Manager::logout() {
  g_cancellable_reset(cancel_);
  CancelScope cancellation(cancel_);
  const auto stored = json::parse(vault_.get("cloudflare.oauth"));
  const auto refresh =
      text(stored, "refresh_token", text(stored, "access_token"));
  const auto r =
      http("POST", config_.oauth + "/revoke",
           form(O{{"token", refresh}, {"client_id", config_.client_id}}),
           "application/x-www-form-urlencoded", {}, cancel_);
  require(r.status >= 200 && r.status < 300,
          "A Cloudflare não confirmou a desconexão. Tente novamente.");
  vault_.erase("cloudflare.oauth");
}

void Manager::save_tokens(const V &value) {
  auto v = value.as_object();
  require(!text(value, "access_token").empty(), "Autorização incompleta.");
  v["expires_at"] = now() + value.at("expires_in").as_integer();
  vault_.put("cloudflare.oauth", json::serialize(v, false));
}
std::string Manager::token() {
  auto v = json::parse(vault_.get("cloudflare.oauth"));
  if (v.at("expires_at").as_integer() < now() + 60) {
    const auto body = form(O{{"client_id", config_.client_id},
                             {"grant_type", "refresh_token"},
                             {"refresh_token", text(v, "refresh_token")}});
    const auto next =
        decoded(http("POST", config_.oauth + "/token", body,
                     "application/x-www-form-urlencoded", {}, cancel_));
    auto fields = next.as_object();
    if (!has(next, "refresh_token"))
      fields["refresh_token"] = text(v, "refresh_token");
    save_tokens(fields);
    v = json::parse(vault_.get("cloudflare.oauth"));
  }
  return text(v, "access_token");
}
void Manager::login(const std::function<void(const std::string &)> &open) {
  g_cancellable_reset(cancel_);
  CancelScope cancellation(cancel_);
  const auto installation = check_installation();
  for (const auto &check : installation.at("checks").as_array())
    require(check.at("passed").as_boolean(), text(check, "message"));
  require(!config_.client_id.empty(),
          "O distribuível precisa do Client ID público do INDE. O cadastro "
          "OAuth ainda não foi concluído.");
  auto *redirect =
      g_uri_parse(config_.redirect.c_str(), G_URI_FLAGS_NONE, nullptr);
  require(redirect && g_uri_get_host(redirect) &&
              std::string(g_uri_get_host(redirect)) == "127.0.0.1" &&
              std::string(g_uri_get_path(redirect)) == "/callback" &&
              std::string(g_uri_get_scheme(redirect)) == "http",
          "Retorno OAuth inválido.");
  const int port = g_uri_get_port(redirect);
  g_uri_unref(redirect);
  require(port > 1024 && port < 65536, "Porta de retorno OAuth inválida.");
  GError *error{};
  const auto listener = std::unique_ptr<GSocket, decltype(&g_object_unref)>(
      g_socket_new(G_SOCKET_FAMILY_IPV4, G_SOCKET_TYPE_STREAM,
                   G_SOCKET_PROTOCOL_TCP, &error),
      &g_object_unref);
  g_clear_error(&error);
  require(bool(listener), "Não foi possível preparar o retorno do navegador.");
  auto *address = g_inet_address_new_from_string("127.0.0.1");
  auto *socket_address =
      g_inet_socket_address_new(address, static_cast<guint16>(port));
  g_object_unref(address);
  const bool bound =
      g_socket_bind(listener.get(), socket_address, true, &error);
  g_object_unref(socket_address);
  g_clear_error(&error);
  require(bound && g_socket_listen(listener.get(), nullptr),
          "A porta de retorno está ocupada. Feche outra conexão em andamento e "
          "tente novamente.");
  const auto verifier = random_secret(), state = random_secret();
  open(config_.oauth + "/auth?" +
       form(O{{"client_id", config_.client_id},
              {"redirect_uri", config_.redirect},
              {"response_type", "code"},
              {"scope", scopes},
              {"state", state},
              {"code_challenge", challenge(verifier)},
              {"code_challenge_method", "S256"}}));
  const auto deadline = now() + 300;
  std::string code;
  while (now() < deadline && !g_cancellable_is_cancelled(cancel_)) {
    if (!g_socket_condition_timed_wait(listener.get(), G_IO_IN, 500000, cancel_,
                                       &error)) {
      g_clear_error(&error);
      continue;
    }
    auto *client = g_socket_accept(listener.get(), cancel_, &error);
    g_clear_error(&error);
    if (!client)
      continue;
    g_socket_set_timeout(client, 3);
    std::string request;
    std::array<char, 2048> bytes{};
    while (request.find("\r\n\r\n") == std::string::npos &&
           request.size() < 8192) {
      const auto n =
          g_socket_receive(client, bytes.data(), bytes.size(), cancel_, &error);
      g_clear_error(&error);
      if (n <= 0)
        break;
      request.append(bytes.data(), static_cast<std::size_t>(n));
    }
    bool valid = false, denied = false;
    std::string oauth_error;
    const auto end = request.find(" HTTP/1.1\r\n");
    if (request.starts_with("GET /callback?") && end != std::string::npos) {
      const auto query = request.substr(14, end - 14);
      auto *params =
          g_uri_parse_params(query.c_str(), static_cast<gssize>(query.size()),
                             "&", G_URI_PARAMS_NONE, &error);
      g_clear_error(&error);
      if (params) {
        const auto *s =
            static_cast<const char *>(g_hash_table_lookup(params, "state"));
        const auto *c =
            static_cast<const char *>(g_hash_table_lookup(params, "code"));
        denied = s && s == state && g_hash_table_contains(params, "error");
        if (denied) {
          const auto *e =
              static_cast<const char *>(g_hash_table_lookup(params, "error"));
          if (e && std::regex_match(e, std::regex("[a-z_]{1,64}")))
            oauth_error = e;
        }
        valid = s && s == state && c && *c && std::string(c).size() <= 2048;
        if (valid)
          code = c;
        g_hash_table_unref(params);
      }
    }
    const std::string response =
        std::string("HTTP/1.1 ") +
        (valid || denied ? "200 OK" : "400 Bad Request") +
        "\r\nContent-Type: text/plain; charset=utf-8\r\nCache-Control: "
        "no-store\r\nConnection: close\r\n\r\n" +
        (valid ? "Autorizacao recebida. Volte ao INDE."
               : "Retorno recusado ou cancelado.");
    g_socket_send(client, response.data(), response.size(), nullptr, nullptr);
    g_socket_close(client, nullptr);
    g_object_unref(client);
    require(!denied,
            "A Cloudflare recusou a autorização (" + oauth_error +
                "). Confira as permissões do cliente e tente novamente.");
    if (valid)
      break;
  }
  require(!code.empty(), "Conexão cancelada ou expirada. Tente novamente.");
  save_tokens(decoded(http("POST", config_.oauth + "/token",
                           form(O{{"grant_type", "authorization_code"},
                                  {"client_id", config_.client_id},
                                  {"redirect_uri", config_.redirect},
                                  {"code", code},
                                  {"code_verifier", verifier}}),
                           "application/x-www-form-urlencoded", {}, cancel_)));
}
V Manager::send(const std::string &method, const std::string &path,
                const std::string &body, const std::string &type) {
  require(path.starts_with("/accounts"), "Rota Cloudflare inválida.");
  const auto bearer = token();
  const auto response = http(method, config_.api + path, body, type,
                             {{"Authorization", "Bearer " + bearer}}, cancel_);
  if (response.status >= 400) {
    O diagnostic{{"method", method},
                 {"path", path},
                 {"status", static_cast<std::int64_t>(response.status)}};
    try {
      const auto data = json::parse(response.body);
      A errors;
      if (has(data, "errors"))
        for (const auto &error : data.at("errors").as_array()) {
          auto message = text(error, "message");
          std::size_t at;
          while ((at = message.find(bearer)) != std::string::npos)
            message.replace(at, bearer.size(), "[redacted]");
          O item{{"message", message.substr(0, 500)}};
          if (has(error, "code"))
            item["code"] = error.at("code");
          errors.emplace_back(item);
        }
      diagnostic["errors"] = errors;
    } catch (const std::exception &) {
      diagnostic["response_format"] = "non_json";
    }
    private_write(profile_root() / "diagnostics/last-api-error.json",
                  json::serialize(diagnostic));
  }
  if (method == "GET" && path.ends_with("/workers/subdomain") &&
      response.status == 404)
    return O{{"result", O{{"subdomain", ""}}}};
  return decoded(response);
}
V Manager::call(const std::string &method, const std::string &path,
                const V &body) {
  return send(method, path, body.is_null() ? "" : json::serialize(body, false),
              "application/json");
}
A Manager::accounts() {
  g_cancellable_reset(cancel_);
  CancelScope cancellation(cancel_);
  return call("GET", "/accounts?per_page=50").at("result").as_array();
}
A Manager::query(const V &p, const std::string &sql, const A &params) {
  const auto result = call("POST", database_path(p) + "/query",
                           O{{"sql", sql}, {"params", params}})
                          .at("result")
                          .as_array();
  for (const auto &r : result)
    require(r.at("success").as_boolean(), "O banco não confirmou a operação.");
  return result;
}
A Manager::discover(const std::string &account, const std::string &site) {
  g_cancellable_reset(cancel_);
  CancelScope cancellation(cancel_);
  https_origin(site);
  const auto base = account_path(account);
  const auto sub =
      text(call("GET", base + "/workers/subdomain").at("result"), "subdomain");
  A matches;
  const auto workers =
      call("GET", base + "/workers/scripts").at("result").as_array();
  for (const auto &worker : workers) {
    const auto name = text(worker, "id");
    worker_name(name);
    const auto settings =
        call("GET", base + "/workers/scripts/" + name + "/settings")
            .at("result");
    std::string origin, db;
    for (const auto &b : settings.at("bindings").as_array()) {
      if (text(b, "name") == "SITE_ORIGIN")
        origin = text(b, "text");
      if (text(b, "name") == "DB" && text(b, "type") == "d1")
        db = text(b, "database_id", text(b, "id"));
    }
    if (origin != site || db.empty())
      continue;
    const auto api =
        config_.demo ? config_.api.substr(0, config_.api.find("/client/v4")) +
                           "/service/" + name
                     : "https://" + name + "." + sub + ".workers.dev";
    // Demo services use a distinct loopback origin allocated by the fixture.
    const auto public_api = config_.demo ? text(worker, "demo_api", api) : api;
    const auto response = http("GET", public_api + "/v1/health", "",
                               "application/json", {{"Origin", site}}, cancel_);
    if (response.status != 200)
      continue;
    const auto health = json::parse(response.body);
    if (text(health, "service") != "literature-comments")
      continue;
    matches.emplace_back(
        O{{"worker", name},
          {"account_id", account},
          {"database_id", db},
          {"site_origin", site},
          {"api_url", public_api},
          {"settings", settings},
          {"needs_upgrade", !has(health, "device_credentials")}});
  }
  return matches;
}
std::string Manager::plan_hash(const V &p) {
  return sha256(json::serialize(p, false));
}
fs::path Manager::plan_path(const V &p) const {
  return profile_root() / "plans" / (text(p, "plan_id") + ".json");
}
V Manager::prepare(const std::string &account, const std::string &site,
                   const std::string &name, const V &existing) {
  account_path(account);
  https_origin(site);
  worker_name(name);
  const auto pending =
      profile_root() / "pending" / (sha256(account + site + name) + ".json");
  if (fs::exists(pending)) {
    const auto p = read_json(pending, true);
    require(json::serialize(p.at("bundle"), false) ==
                json::serialize(manifest(config_.resources), false),
            "O pacote mudou. Conclua a recuperação da instalação anterior "
            "antes de atualizar.");
    return p;
  }
  const auto kind = existing.is_null()                          ? "install"
                    : existing.at("needs_upgrade").as_boolean() ? "upgrade"
                                                                : "reconnect";
  O p{{"plan_id", random_secret().substr(0, 32)},
      {"kind", kind},
      {"account_id", account},
      {"site_origin", site},
      {"worker", name},
      {"service_id", random_secret().substr(0, 32)},
      {"bundle", manifest(config_.resources)}};
  p["new_account_subdomain"] = "inde-" + account.substr(0, 12);
  p["database_name"] = "inde-" + text(p, "plan_id").substr(0, 24);
  p["widget_name"] = "INDE " + name + " " + text(p, "plan_id").substr(0, 16);
  if (!existing.is_null()) {
    p["migrations_before"] =
        query(existing, "SELECT name FROM d1_migrations ORDER BY id")
            .front()
            .at("results");
    require(text(existing, "account_id") == account &&
                text(existing, "site_origin") == site &&
                text(existing, "worker") == name,
            "O serviço não corresponde ao Site escolhido.");
    p["database_id"] = text(existing, "database_id");
    p["api_url"] = text(existing, "api_url");
    p["settings"] = existing.at("settings");
  }
  private_write(pending, json::serialize(p));
  private_write(plan_path(p), json::serialize(p));
  return p;
}
V Manager::apply(const V &original, const std::string &expected) {
  g_cancellable_reset(cancel_);
  CancelScope cancellation(cancel_);
  require(plan_hash(original) == expected,
          "O plano mudou; prepare novamente antes de confirmar.");
  require(json::serialize(original.at("bundle"), false) ==
              json::serialize(manifest(config_.resources), false),
          "Os arquivos do serviço mudaram.");
  require(plan_hash(read_json(plan_path(original), true)) == expected,
          "O plano salvo difere do confirmado.");
  auto p = original.as_object();
  const auto receipt_path =
      profile_root() / "receipts" / (text(original, "plan_id") + ".json");
  O receipt =
      fs::exists(receipt_path) ? read_json(receipt_path, true).as_object() : p;
  require(text(receipt, "account_id") == text(original, "account_id") &&
              text(receipt, "worker") == text(original, "worker"),
          "Recibo de outro destino.");
  auto record = [&] { private_write(receipt_path, json::serialize(receipt)); };
  const auto base = account_path(text(original, "account_id"));
  const auto kind = text(original, "kind");
  auto done = [&](const char *stage) {
    return receipt.contains(stage) && receipt.at(stage).as_boolean();
  };
  if (kind == "install") {
    const auto authorization = json::parse(vault_.get("cloudflare.oauth"));
    const auto granted = " " + text(authorization, "scope") + " ";
    require(
        granted.find(" workers-scripts.admin ") != std::string::npos ||
            granted.find(" workers-scripts.write ") != std::string::npos,
        "Reconecte à Cloudflare autorizando Workers Admin para criar um "
        "serviço novo. Editor permite somente atualizar serviços existentes.");
  }
  if (kind == "install" && !done("account_subdomain_checked")) {
    const auto sub = call("GET", base + "/workers/subdomain").at("result");
    if (text(sub, "subdomain").empty())
      call("PUT", base + "/workers/subdomain",
           O{{"subdomain", text(original, "new_account_subdomain")}});
    receipt["account_subdomain_checked"] = true;
    record();
  }
  if (kind == "install" && !receipt.contains("database_id")) {
    // Preflight refuses an occupied name instead of adopting unrelated
    // resources.
    const auto workers =
        call("GET", base + "/workers/scripts").at("result").as_array();
    for (const auto &w : workers)
      require(
          text(w, "id") != text(original, "worker"),
          "Já existe um Worker com esse nome. Use Conectar serviço existente.");
    const auto databases =
        call("GET", base + "/d1/database?name=" +
                        escape(text(original, "database_name")))
            .at("result")
            .as_array();
    V recovered;
    for (const auto &db : databases)
      if (text(db, "name") == text(original, "database_name")) {
        require(done("database_create_requested") && recovered.is_null(),
                "Nome de banco ocupado; prepare outro serviço.");
        recovered = db;
      }
    receipt["database_create_requested"] = true;
    record();
    const auto db = recovered.is_null()
                        ? call("POST", base + "/d1/database",
                               O{{"name", text(original, "database_name")}})
                              .at("result")
                        : recovered;
    receipt["database_id"] = text(db, "uuid");
    record();
  }
  receipt["service_id"] =
      sha256(text(receipt, "account_id") + ":" + text(receipt, "worker") + ":" +
             text(receipt, "database_id"));
  record();
  if (kind == "upgrade" && !done("backup_saved")) {
    const auto export_path = database_path(receipt) + "/export";
    auto exported =
        call("POST", export_path, O{{"output_format", "polling"}}).at("result");
    for (int i = 0; text(exported, "status") != "complete" && i < 60; ++i) {
      require(text(exported, "status") != "error",
              "A exportação do banco falhou; nada será migrado.");
      std::this_thread::sleep_for(std::chrono::milliseconds(500));
      exported = call("POST", export_path,
                      O{{"output_format", "polling"},
                        {"current_bookmark", text(exported, "at_bookmark")}})
                     .at("result");
    }
    require(text(exported, "status") == "complete",
            "Backup ainda não concluído; retome depois.");
    const auto url = text(exported.at("result"), "signed_url");
    require(url.starts_with("https://") ||
                (config_.demo && url.starts_with(config_.api.substr(
                                     0, config_.api.find("/client/v4")))),
            "Endereço de backup inválido.");
    const auto backup = http("GET", url, "", "application/json", {}, cancel_);
    require(backup.status == 200, "Backup não foi recebido.");
    private_write(profile_root() / "backups" /
                      (text(original, "plan_id") + ".sql"),
                  backup.body);
    receipt["backup_sha256"] = sha256(backup.body);
    receipt["backup_saved"] = true;
    record();
    const auto history =
        call("GET", worker_path(receipt) + "/deployments").at("result");
    receipt["previous_deployments"] = history;
    record();
  }
  if (kind != "reconnect" && !done("migrations_applied")) {
    query(receipt,
          "CREATE TABLE IF NOT EXISTS d1_migrations(id INTEGER PRIMARY KEY "
          "AUTOINCREMENT,name TEXT NOT NULL UNIQUE,applied_at TEXT NOT NULL "
          "DEFAULT CURRENT_TIMESTAMP)");
    auto rows = query(receipt, "SELECT name FROM d1_migrations")
                    .front()
                    .at("results")
                    .as_array();
    for (const auto &[name, hash] : original.at("bundle").as_object()) {
      (void)hash;
      if (!name.starts_with("migrations/"))
        continue;
      const auto filename = fs::path(name).filename().string();
      if (std::any_of(rows.begin(), rows.end(),
                      [&](const V &v) { return text(v, "name") == filename; }))
        continue;
      const auto sql =
          read_file(config_.resources / "servicos/comentarios" / name);
      const auto result =
          call("POST", database_path(receipt) + "/query",
               O{{"batch",
                  A{O{{"sql", sql}},
                    O{{"sql", "INSERT INTO d1_migrations(name) VALUES (?)"},
                      {"params", A{filename}}}}}})
              .at("result")
              .as_array();
      for (const auto &r : result)
        require(r.at("success").as_boolean(), "Migração não confirmada.");
    }
    receipt["migrations_applied"] = true;
    record();
  }
  if (!receipt.contains("public_key")) {
    if (kind == "install") {
      auto *uri = g_uri_parse(text(original, "site_origin").c_str(),
                              G_URI_FLAGS_NONE, nullptr);
      const std::string host = g_uri_get_host(uri);
      g_uri_unref(uri);
      const auto widgets =
          call("GET", base + "/challenges/widgets?per_page=1000&filter=" +
                          escape("name:" + text(original, "widget_name")))
              .at("result")
              .as_array();
      V recovered;
      for (const auto &w : widgets)
        if (text(w, "name") == text(original, "widget_name")) {
          require(done("widget_create_requested") && recovered.is_null(),
                  "Nome de proteção ocupado; prepare outro serviço.");
          recovered = call("GET", base + "/challenges/widgets/" +
                                      escape(text(w, "sitekey")))
                          .at("result");
        }
      receipt["widget_create_requested"] = true;
      record();
      const auto widget = recovered.is_null()
                              ? call("POST", base + "/challenges/widgets",
                                     O{{"name", text(original, "widget_name")},
                                       {"domains", A{host}},
                                       {"mode", "managed"},
                                       {"region", "world"}})
                                    .at("result")
                              : recovered;
      vault_.put("turnstile." + text(original, "plan_id"),
                 text(widget, "secret"));
      receipt["public_key"] = text(widget, "sitekey");
    } else {
      const auto configured =
          query(receipt, "SELECT value FROM comment_service_settings WHERE "
                         "key='turnstile_sitekey'")
              .front()
              .at("results")
              .as_array();
      if (!configured.empty())
        receipt["public_key"] = text(configured.front(), "value");
      else {
        const auto widgets =
            call("GET", base + "/challenges/widgets?per_page=1000")
                .at("result")
                .as_array();
        std::set<std::string> keys;
        for (const auto &w : widgets)
          for (const auto &domain : w.at("domains").as_array())
            if (text(original, "site_origin") ==
                "https://" + domain.as_string())
              keys.insert(text(w, "sitekey"));
        require(
            keys.size() == 1,
            "Não foi possível identificar uma única proteção do serviço "
            "anterior. Confira a chave pública do Site antes de atualizar.");
        receipt["public_key"] = *keys.begin();
      }
    }
    query(receipt,
          "INSERT INTO comment_service_settings(key,value) VALUES "
          "('turnstile_sitekey',?) ON CONFLICT(key) DO UPDATE SET "
          "value=excluded.value",
          A{text(receipt, "public_key")});
    record();
  }
  if (kind != "reconnect" && !done("worker_uploaded")) {
    A bindings{O{{"name", "DB"},
                 {"type", "d1"},
                 {"database_id", text(receipt, "database_id")}},
               O{{"name", "SITE_ORIGIN"},
                 {"type", "plain_text"},
                 {"text", text(original, "site_origin")}}};
    std::string date = "2026-12-04";
    A flags;
    if (kind == "upgrade") {
      const auto settings =
          call("GET", worker_path(receipt) + "/settings").at("result");
      date = text(settings, "compatibility_date");
      flags = settings.at("compatibility_flags").as_array();
      for (const auto &b : settings.at("bindings").as_array())
        if (text(b, "name") != "DB" && text(b, "name") != "SITE_ORIGIN")
          bindings.emplace_back(
              O{{"name", text(b, "name")}, {"type", "inherit"}});
    } else {
      for (const auto &name : {"ADMIN_TOKEN", "IP_HASH_SECRET"})
        bindings.emplace_back(O{{"name", name},
                                {"type", "secret_text"},
                                {"text", random_secret()}});
      bindings.emplace_back(
          O{{"name", "TURNSTILE_SECRET_KEY"},
            {"type", "secret_text"},
            {"text", vault_.get("turnstile." + text(original, "plan_id"))}});
    }
    O metadata{
        {"main_module", "worker.mjs"},
        {"compatibility_date", date},
        {"compatibility_flags", flags},
        {"bindings", bindings},
        {"annotations",
         O{{"workers/message", "INDE services " + text(original, "plan_id")}}}};
    if (kind == "install")
      metadata["observability"] =
          O{{"enabled", true},
            {"traces", O{{"enabled", true}, {"head_sampling_rate", 0.01}}},
            {"redact_query_string", true}};
    const auto boundary = "inde" + random_secret();
    const auto body =
        "--" + boundary +
        "\r\nContent-Disposition: form-data; "
        "name=\"metadata\"\r\nContent-Type: application/json\r\n\r\n" +
        json::serialize(metadata, false) + "\r\n--" + boundary +
        "\r\nContent-Disposition: form-data; name=\"worker.mjs\"; "
        "filename=\"worker.mjs\"\r\nContent-Type: "
        "application/javascript+module\r\n\r\n" +
        read_file(config_.resources / "servicos/comentarios/src/worker.mjs") +
        "\r\n--" + boundary + "--\r\n";
    const auto uploaded =
        send("PUT", worker_path(receipt) + "?bindings_inherit=strict", body,
             "multipart/form-data; boundary=" + boundary)
            .at("result");
    receipt["worker_version"] = text(uploaded, "deployment_id");
    receipt["worker_uploaded"] = true;
    record();
  }
  if (kind == "install" && !done("routes_configured")) {
    auto sub = call("GET", base + "/workers/subdomain").at("result");
    require(!text(sub, "subdomain").empty(),
            "Configure o subdomínio workers.dev da conta antes de retomar. Os "
            "recursos criados foram preservados.");
    call("POST", worker_path(receipt) + "/subdomain",
         O{{"enabled", true}, {"previews_enabled", false}});
    call("PUT", worker_path(receipt) + "/schedules",
         A{O{{"cron", "0 3 * * *"}}});
    receipt["api_url"] =
        config_.demo
            ? sub.at("demo_apis").at(text(original, "worker")).as_string()
            : "https://" + text(original, "worker") + "." +
                  text(sub, "subdomain") + ".workers.dev";
    receipt["routes_configured"] = true;
    record();
  }
  if (!done("device_registered")) {
    const auto device = text(original, "plan_id");
    std::string secret;
    try {
      secret = vault_.get("moderator." + device);
    } catch (const std::exception &) {
      secret = random_secret();
      vault_.put("moderator." + device, secret);
    }
    query(receipt,
          "INSERT INTO "
          "moderator_devices(id,label,token_hash,created_at,revoked_at) VALUES "
          "(?,?,?,?,NULL) ON CONFLICT(id) DO UPDATE SET "
          "token_hash=excluded.token_hash WHERE moderator_devices.revoked_at "
          "IS NULL",
          A{device, "INDE neste computador", sha256(secret),
            std::to_string(now() * 1000)});
    receipt["device_id"] = device;
    receipt["device_registered"] = true;
    record();
  }
  const auto api = text(receipt, "api_url");
  https_origin(api, config_.demo);
  const auto secret = vault_.get("moderator." + text(receipt, "device_id"));
  const auto health =
      decoded(http("GET", api + "/v1/health", "", "application/json",
                   {{"Origin", text(original, "site_origin")}}, cancel_));
  require(health.at("ready").as_boolean() &&
              health.at("device_credentials").as_boolean(),
          "O serviço ainda não confirmou as credenciais por computador.");
  decoded(http("GET", api + "/v1/admin/comments?status=pending&limit=1", "",
               "application/json",
               {{"Origin", text(original, "site_origin")},
                {"Authorization", "Bearer " + secret}},
               cancel_));
  O credential{{"api_url", api},
               {"site_origin", text(original, "site_origin")},
               {"secret_ref", "moderator." + text(receipt, "device_id")},
               {"vault", config_.demo ? "demo-file" : "secret-service"}};
  private_write(managed_credential(api), json::serialize(credential));
  receipt["ready"] = true;
  record();
  private_write(profile_root() / "connections" /
                    (sha256(api) + ".service.json"),
                json::serialize(receipt));
  fs::remove(profile_root() / "pending" /
             (sha256(text(original, "account_id") +
                     text(original, "site_origin") + text(original, "worker")) +
              ".json"));
  return receipt;
}
V Manager::connection(const std::string &api) const {
  const auto p =
      profile_root() / "connections" / (sha256(api) + ".service.json");
  return fs::exists(p) ? read_json(p, true) : V{};
}
void Manager::revoke(const V &connection) {
  g_cancellable_reset(cancel_);
  CancelScope cancellation(cancel_);
  query(connection, "UPDATE moderator_devices SET revoked_at=? WHERE id=?",
        A{std::to_string(now() * 1000), text(connection, "device_id")});
  vault_.erase("moderator." + text(connection, "device_id"));
  fs::remove(managed_credential(text(connection, "api_url")));
}
void open_browser(const std::string &url) {
  auto *launcher = g_subprocess_launcher_new(static_cast<GSubprocessFlags>(
      G_SUBPROCESS_FLAGS_STDOUT_SILENCE | G_SUBPROCESS_FLAGS_STDERR_SILENCE));
  if (const auto *saved = g_getenv("INDE_PUBLICACAO_AMBIENTE_DESKTOP")) {
    const auto env = json::parse(saved);
    for (const auto &[name, value] : env.as_object())
      if (value.is_null())
        g_subprocess_launcher_unsetenv(launcher, name.c_str());
      else
        g_subprocess_launcher_setenv(launcher, name.c_str(),
                                     value.as_string().c_str(), true);
  }
  g_subprocess_launcher_unsetenv(launcher, "INDE_PUBLICACAO_AMBIENTE_DESKTOP");
  g_subprocess_launcher_unsetenv(launcher, "INDE_PUBLICACAO_RECURSOS");
  const char *args[] = {"xdg-open", url.c_str(), nullptr};
  GError *error{};
  auto *child = g_subprocess_launcher_spawnv(launcher, args, &error);
  g_object_unref(launcher);
  g_clear_error(&error);
  require(child, "Não foi possível abrir o navegador padrão.");
  g_object_unref(child);
}
} // namespace inde::services

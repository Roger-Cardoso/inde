#include "comments_client.hpp"
#include "service_manager.hpp"
#include <algorithm>
#include <iostream>
using namespace inde::services;
namespace json = inde::persistence::json;
template <class F> void refuses(F fn) {
  bool no = false;
  try {
    fn();
  } catch (const std::exception &) {
    no = true;
  }
  require(no, "Operação indevida aceita");
}
int main(int argc, char **argv) {
  try {
    require(argc == 5, "Use TESTE RECURSOS PROVEDOR ESTADO");
    const std::string phase = argv[1];
    if (phase == "environment-preflight") {
      require(!g_getenv("INDE_SERVICES_DEMO_CONFIG"),
              "O ensaio de cofre ausente usa a configuração real");
      Manager manager(Configuration::load(argv[2]));
      bool browser_opened = false;
      std::string error;
      try {
        manager.login([&](const std::string &) {
          browser_opened = true;
          throw std::runtime_error("Navegador indevidamente solicitado");
        });
      } catch (const std::exception &e) {
        error = e.what();
      }
      require(!browser_opened && error.find("cofre") != std::string::npos,
              "Cofre ausente não foi recusado antes do navegador");
      require(!fs::exists(profile_root()), "Conferência criou perfil privado");
      std::cout << "PASS cofre ausente recusado antes de abrir OAuth\n";
      return 0;
    }
    if (phase == "private-write") {
      const fs::path file = argv[4];
      fs::create_directories(file.parent_path());
      const auto before = fs::status(file.parent_path()).permissions();
      private_write(file, "synthetic");
      require(fs::status(file.parent_path()).permissions() == before,
              "Gravação mudou permissões da pasta existente");
      require((fs::status(file).permissions() &
               (fs::perms::group_all | fs::perms::others_all)) ==
                  fs::perms::none,
              "Arquivo não privado");
      fs::create_directory_symlink(file.parent_path(),
                                   file.parent_path() / "link");
      refuses([&] {
        private_write(file.parent_path() / "link/refused.json", "synthetic");
      });
      require(!fs::exists(file.parent_path() / "refused.json"),
              "Gravação atravessou symlink");
      std::cout
          << "PASS arquivo privado, pasta preservada e symlink recusado\n";
      return 0;
    }
    if (phase == "vault") {
      Vault v;
      const auto key = "test." + random_secret();
      v.put(key, "synthetic-vault-check");
      require(v.get(key) == "synthetic-vault-check", "Cofre perdeu valor");
      v.erase(key);
      refuses([&] { v.get(key); });
      std::cout << "PASS cofre real\n";
      return 0;
    }

    if (phase == "real-scopes") {
      const auto tokens = json::parse(Vault().get("cloudflare.oauth"));
      std::cout << json::serialize(O{{"scope", text(tokens, "scope")},
                                     {"refresh_present",
                                      !text(tokens, "refresh_token").empty()}})
                << '\n';
      return 0;
    }
    if (phase == "real-plan" || phase == "real-apply") {
      Manager manager(Configuration::load(argv[2]));
      if (phase == "real-plan") {
        const auto p = manager.prepare("808967f73ec805cd40ae5a89c04ff486",
                                       "https://farol.inde.invalid",
                                       "inde-comments-test-20261204");
        private_write(argv[4], json::serialize(p));
        std::cout << json::serialize(O{{"plan_sha256", Manager::plan_hash(p)},
                                       {"worker", text(p, "worker")},
                                       {"database", text(p, "database_name")},
                                       {"site", text(p, "site_origin")},
                                       {"remote_changes", false}})
                  << '\n';
      } else {
        const auto p = read_json(argv[4], true);
        const auto c = manager.apply(p, Manager::plan_hash(p));
        private_write(std::string(argv[4]) + ".receipt.json",
                      json::serialize(c));
        std::cout << json::serialize(O{{"passed", true},
                                       {"api_url", text(c, "api_url")},
                                       {"worker", text(c, "worker")},
                                       {"device_credentials", true}})
                  << '\n';
      }
      return 0;
    }
    if (phase == "real-inspect") {
      Manager manager(Configuration::load(argv[2]));
      const auto accounts = manager.accounts();
      require(!accounts.empty(), "Conta real não carregada");
      const auto found =
          manager.discover("808967f73ec805cd40ae5a89c04ff486",
                           "https://literatura.roger.cardoso.nom.br");
      const auto it = std::find_if(found.begin(), found.end(), [](const V &v) {
        return text(v, "worker") == "literature-comments";
      });
      require(it != found.end(), "Serviço existente não descoberto");
      const auto plan =
          manager.prepare(text(*it, "account_id"), text(*it, "site_origin"),
                          text(*it, "worker"), *it);
      std::cout << json::serialize(
                       O{{"passed", true},
                         {"read_only", true},
                         {"account_count",
                          static_cast<std::int64_t>(accounts.size())},
                         {"worker", text(*it, "worker")},
                         {"migration_count",
                          static_cast<std::int64_t>(
                              plan.at("migrations_before").as_array().size())},
                         {"remote_changes", false}})
                << '\n';
      return 0;
    }
    const auto config = Configuration::load(argv[2]);
    const auto provider = read_json(argv[3]);
    const auto site = text(provider, "site_origin");
    Manager manager(config);
    manager.login([&](const std::string &url) {
      const auto r = http("POST", text(provider, "demo_authorize"),
                          json::serialize(O{{"url", url}}, false));
      require(r.status == 200, "Autorização fictícia falhou");
    });
    const auto accounts = manager.accounts();
    require(accounts.size() == 1, "Contas não carregadas");
    const auto account = text(accounts.front(), "id");
    // Force refresh to exercise rotation without exposing tokens.
    Vault vault(true);
    auto stored = json::parse(vault.get("cloudflare.oauth")).as_object();
    stored["expires_at"] = 0;
    vault.put("cloudflare.oauth", json::serialize(stored));
    require(manager.accounts().size() == 1, "Refresh falhou");
    if (phase == "install") {
      const auto plan = manager.prepare(account, site, "inde-comments-farol");
      const auto full_grant = json::parse(vault.get("cloudflare.oauth"));
      auto restricted = full_grant.as_object();
      restricted["scope"] = "workers-scripts.edit d1.write "
                            "challenge-widgets.write account-settings.read";
      vault.put("cloudflare.oauth", json::serialize(restricted));
      refuses([&] { manager.apply(plan, Manager::plan_hash(plan)); });
      const auto unchanged = json::parse(
          http("GET", config.oauth.substr(0, config.oauth.find("/oauth")) +
                          "/demo/status")
              .body);
      require(unchanged.at("databases").as_integer() == 0 &&
                  unchanged.at("widgets").as_integer() == 0,
              "Editor criou recursos antes de conferir autorização");
      vault.put("cloudflare.oauth", json::serialize(full_grant));

      refuses([&] { manager.apply(plan, "incorrect"); });
      for (const auto &stage :
           {"database_reply_once", "widget_reply_once", "upload_once"}) {
        http("POST",
             config.oauth.substr(0, config.oauth.find("/oauth")) + "/demo/fail",
             json::serialize(O{{"stage", stage}}, false));
        refuses([&] { manager.apply(plan, Manager::plan_hash(plan)); });
      }
      const auto resumed =
          manager.prepare(account, site, "inde-comments-farol");
      require(Manager::plan_hash(plan) == Manager::plan_hash(resumed),
              "Retomada criou outro plano");
      const auto c = manager.apply(plan, Manager::plan_hash(plan));
      private_write(argv[4], json::serialize(c));
      const auto api = text(c, "api_url"),
                 secret =
                     credential_token(read_json(managed_credential(api), true));
      const std::string thread = "[\"literature\",\"farol\",null]",
                        generation = "12345678-1234-4234-8234-123456789abb";
      const std::map<std::string, std::string> headers{
          {"Authorization", "Bearer " + secret}, {"Origin", site}};
      require(
          http("POST", api + "/v1/admin/threads",
               json::serialize(O{{"generation", generation},
                                 {"threads", A{O{{"id", thread},
                                                 {"title", "Farol fictício"},
                                                 {"url", site + "/farol/"}}}}}),
               "application/json", headers)
                  .status == 200,
          "Discussão não criada");
      require(http("POST", api + "/v1/admin/threads/commit",
                   json::serialize(O{{"generation", generation}, {"total", 1}}),
                   "application/json", headers)
                      .status == 200,
              "Catálogo não confirmado");
      require(http("POST", api + "/v1/comments",
                   json::serialize(
                       O{{"thread", thread},
                         {"author", "Leitora fictícia"},
                         {"body", "O farol voltou a funcionar."},
                         {"request_id", "12345678-1234-4234-8234-123456789abc"},
                         {"turnstile_token", "local-fixture-token"}}),
                   "application/json", {{"Origin", site}})
                      .status == 202,
              "Mensagem não recebida");
      inde::comments::Client client(api, site, resolve_credential(api));
      client.health();
      const auto items = client.page("pending").at("items").as_array();
      require(items.size() == 1, "Fila não carregada");
      client.decide(items.front(), "approved");
      const auto status = json::parse(
          http("GET", config.oauth.substr(0, config.oauth.find("/oauth")) +
                          "/demo/status")
              .body);
      require(status.at("databases").as_integer() == 1 &&
                  status.at("widgets").as_integer() == 1 &&
                  status.at("workers").as_integer() == 1,
              "Retomada duplicou recursos");
    } else if (phase == "reconnect") {
      require(!std::filesystem::exists(
                  managed_credential(text(read_json(argv[4]), "api_url"))),
              "Perfil deveria estar limpo");
      const auto found = manager.discover(account, site);
      require(found.size() == 1, "Serviço não descoberto");
      require(manager.discover(account, "https://other.inde.invalid").empty(),
              "Associou outra origem");
      const auto plan = manager.prepare(
          account, site, text(found.front(), "worker"), found.front());
      require(text(plan, "kind") == "reconnect", "Reconexão pediu instalação");
      const auto c = manager.apply(plan, Manager::plan_hash(plan));
      inde::comments::Client client(text(c, "api_url"), site,
                                    resolve_credential(text(c, "api_url")));
      client.health();
      require(client.page("approved").at("items").as_array().size() == 1,
              "Mensagem não foi preservada");
      require(text(c, "device_id") != text(read_json(argv[4]), "device_id"),
              "Compartilhou identidade do computador");
      require(text(c, "service_id") == text(read_json(argv[4]), "service_id"),
              "Identidade do serviço divergiu entre computadores");
      private_write(std::string(argv[4]) + ".second.json", json::serialize(c));

    } else if (phase == "legacy") {
      const auto seed =
          http("POST",
               config.oauth.substr(0, config.oauth.find("/oauth")) +
                   "/demo/seed-legacy",
               "{}");
      require(seed.status == 200, "Legado não preparado");
      const auto found = manager.discover(account, site);
      const auto it = std::find_if(found.begin(), found.end(), [](const V &v) {
        return text(v, "worker") == "legacy-comments";
      });
      require(it != found.end() && it->at("needs_upgrade").as_boolean(),
              "Legado não identificado");
      const auto plan = manager.prepare(account, site, "legacy-comments", *it);
      const auto c = manager.apply(plan, Manager::plan_hash(plan));
      require(c.at("backup_saved").as_boolean(),
              "Sem backup antes da atualização");
      inde::comments::Client client(text(c, "api_url"), site,
                                    resolve_credential(text(c, "api_url")));
      client.health();
      require(client.page("approved").at("items").as_array().size() == 1,
              "Atualização perdeu mensagem anterior");
      private_write(std::string(argv[4]) + ".legacy.json", json::serialize(c));
    } else if (phase == "revoke") {
      const auto c = read_json(argv[4]);
      manager.revoke(c);
      refuses([&] {
        inde::comments::Client client(text(c, "api_url"), site,
                                      managed_credential(text(c, "api_url")));
        client.health();
      });
    } else if (phase == "verify-second") {
      const auto c = read_json(std::string(argv[4]) + ".second.json");
      inde::comments::Client client(text(c, "api_url"), site,
                                    resolve_credential(text(c, "api_url")));
      client.health();
      require(client.page("approved").at("items").as_array().size() == 1,
              "Revogação afetou outro computador");
    } else
      throw std::runtime_error("Fase inválida");
    manager.logout();
    refuses([&] { manager.accounts(); });
    std::cout << "PASS " << phase
              << ": OAuth PKCE, estado, refresh e isolamento\n";
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

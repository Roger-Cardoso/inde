#include "github_client.hpp"
#include "service_manager.hpp"
#include <iostream>
using namespace inde;
using namespace inde::github;
int main(int argc, char **argv) {
  try {
    services::require(
        argc == 4,
        "Use login|login-demo|account|refresh-demo|disconnect RECURSOS ESTADO");
    const std::string phase = argv[1];
    Client client(Configuration::load(argv[2]));
    const fs::path state = argv[3];
    if (phase == "pages-status") {
      const auto *selected = g_getenv("INDE_GITHUB_PROBE_REPOSITORY");
      services::require(selected, "Informe o repositório para a conferência.");
      const std::string repo = selected;
      client.repository(repo);
      const auto pages = client.api("/repos/" + repo + "/pages", "GET", {}, true);
      O result{{"repository", repo}, {"pages", pages}, {"remote_mutations", false}};
      if (const auto *sha = g_getenv("INDE_GITHUB_PROBE_COMMIT")) {
        const std::string commit = sha;
        services::require(commit.size() == 40 && commit.find_first_not_of("0123456789abcdef") == commit.npos,
                          "Commit inválido para a conferência.");
        result["deployment"] = client.api("/repos/" + repo + "/pages/deployments/" + commit,
                                           "GET", {}, true);
      }
      services::private_write(state, persistence::json::serialize(result));
      std::cout << persistence::json::serialize(result) << '\n';
      return 0;
    }
    if (phase == "repository") {
      const auto *selected = g_getenv("INDE_GITHUB_PROBE_REPOSITORY");
      services::require(
          selected, "Informe o repositório selecionado para a conferência.");
      const std::string repo = selected;
      const auto data = client.repository(repo);
      const auto branch = services::text(data, "default_branch");
      const auto ref = client.api("/repos/" + repo + "/git/ref/heads/" +
                                  services::escape(branch));
      const auto head = services::text(ref.at("object"), "sha");
      const auto commit = client.api("/repos/" + repo + "/git/commits/" + head);
      const auto tree = services::text(commit.at("tree"), "sha");
      const auto listing =
          client.api("/repos/" + repo + "/git/trees/" + tree + "?recursive=1",
                     "GET", {}, true);
      const auto installations = client.api("/user/installations?per_page=100");
      A permissions;
      for (const auto &installation :
           installations.at("installations").as_array())
        permissions.emplace_back(
            O{{"account", installation.at("account").at("login")},
              {"permissions", installation.at("permissions")}});
      const auto pages =
          client.api("/repos/" + repo + "/pages", "GET", {}, true);
      const auto workflow = client.api(
          "/repos/" + repo + "/contents/.github/workflows/pages.yml?ref=" +
              services::escape(branch),
          "GET", {}, true);
      bool compatible = false;
      if (!workflow.is_null()) {
        gsize size{};
        auto *bytes =
            g_base64_decode(services::text(workflow, "content").c_str(), &size);
        compatible =
            std::string(reinterpret_cast<const char *>(bytes), size)
                .find("literature-studio-snapshot-v1") != std::string::npos;
        g_free(bytes);
      }
      A workflows;
      const auto directory =
          client.api("/repos/" + repo + "/contents/.github/workflows?ref=" +
                         services::escape(branch),
                     "GET", {}, true);
      if (!directory.is_null())
        for (const auto &entry : directory.as_array()) {
          const auto name = services::text(entry, "name");
          if (!name.ends_with(".yml") && !name.ends_with(".yaml"))
            continue;
          const auto file = client.api(
              "/repos/" + repo + "/contents/.github/workflows/" +
              services::escape(name) + "?ref=" + services::escape(branch));
          gsize size{};
          auto *bytes =
              g_base64_decode(services::text(file, "content").c_str(), &size);
          const std::string body(reinterpret_cast<const char *>(bytes), size);
          g_free(bytes);
          workflows.emplace_back(O{
              {"name", name},
              {"sha", entry.at("sha")},
              {"pages_deployment",
               body.find("actions/deploy-pages@") != body.npos},
              {"published_artifact", body.find("path: publicado") != body.npos},
              {"site_artifact", body.find("path: site") != body.npos},
              {"snapshot_marker",
               body.find("literature-studio-snapshot-v1") != body.npos}});
        }
      client.api("/repos/" + repo + "/actions/runs?per_page=1");
      const V result = O{
          {"passed", true},
          {"repository", repo},
          {"branch", branch},
          {"head", head},
          {"tree", tree},
          {"tree_available", !listing.is_null()},
          {"canonical_empty_tree",
           tree == "4b825dc642cb6eb9a060e54bf8d69288fbee4904"},
          {"permissions", permissions},
          {"account_can_push", data.at("permissions").at("push")},
          {"actions_read_verified", true},
          {"pages_configured", !pages.is_null()},
          {"pages_build_type", pages.is_null() ? V{} : pages.at("build_type")},
          {"legacy_workflow_compatible", compatible},
          {"workflows", workflows},
          {"remote_mutations", false}};
      services::private_write(state, persistence::json::serialize(result));
      std::cout << persistence::json::serialize(result) << '\n';
      return 0;
    }
    if (phase == "login" || phase == "login-demo" || phase == "cancel-demo")
      client.login([&](const V &device) {
        services::private_write(state.string() + ".device.json",
                                persistence::json::serialize(device));
        if (phase == "cancel-demo") {
          services::require(client.configuration().demo,
                            "Cancelamento sintético restrito à demo.");
          client.cancel();
          return;
        }
        if (client.configuration().demo) {
          const auto cfg =
              services::read_json(g_getenv("INDE_GITHUB_DEMO_CONFIG"), true);
          services::http("POST", services::text(cfg, "authorize"),
                         persistence::json::serialize(
                             O{{"user_code", device.at("user_code")}}, false));
        } else
          services::open_browser(services::text(device, "verification_uri"));
      });
    if (phase == "refresh-demo") {
      services::require(client.configuration().demo,
                        "A expiração forçada é restrita ao ensaio fictício.");
      services::Vault vault(true);
      auto token =
          persistence::json::parse(vault.get("github.oauth")).as_object();
      token["expires_at"] = std::int64_t{1};
      vault.put("github.oauth", persistence::json::serialize(token, false));
    }
    if (phase == "disconnect") {
      client.disconnect();
      std::cout << "PASS sessão GitHub removida deste computador\n";
      return 0;
    }
    const auto user = client.user();
    const auto repos = client.repositories();
    const V summary =
        O{{"passed", true},
          {"login", user.at("login")},
          {"id", user.at("id")},
          {"repositories_count", static_cast<std::int64_t>(repos.size())},
          {"demo", client.configuration().demo},
          {"remote_mutations", false}};
    services::private_write(state, persistence::json::serialize(summary));
    services::private_write(state.string() + ".repositories.json",
                            persistence::json::serialize(repos));
    std::cout << persistence::json::serialize(summary) << '\n';
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

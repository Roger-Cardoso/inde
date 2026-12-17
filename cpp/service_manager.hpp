#pragma once
#include "service_http.hpp"
#include <functional>
namespace inde::services {
struct Configuration {
  fs::path resources;
  std::string client_id, api{"https://api.cloudflare.com/client/v4"},
      oauth{"https://dash.cloudflare.com/oauth2"},
      redirect{"http://127.0.0.1:18391/callback"};
  bool demo{};
  static Configuration load(const fs::path &);
};
V installation_report(const fs::path &resources);
class Manager {
public:
  explicit Manager(Configuration);
  ~Manager();
  Manager(const Manager &) = delete;
  Manager &operator=(const Manager &) = delete;
  void login(const std::function<void(const std::string &)> &open_browser);
  void cancel();
  void logout();
  A accounts();
  A discover(const std::string &account, const std::string &site);
  V prepare(const std::string &account, const std::string &site,
            const std::string &worker, const V &existing = {});
  V apply(const V &plan, const std::string &expected_hash);
  V connection(const std::string &api) const;
  void revoke(const V &connection);
  V check_installation() const;
  bool demo() const { return config_.demo; }
  static std::string plan_hash(const V &);

private:
  V call(const std::string &method, const std::string &path,
         const V &body = {});
  V send(const std::string &method, const std::string &path,
         const std::string &body, const std::string &content_type);
  A query(const V &, const std::string &sql, const A &params = {});
  std::string token();
  void save_tokens(const V &);
  fs::path plan_path(const V &) const;
  Configuration config_;
  Vault vault_;
  GCancellable *cancel_{};
};
void open_browser(const std::string &);
} // namespace inde::services

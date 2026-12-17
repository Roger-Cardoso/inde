#pragma once
#include "service_http.hpp"
#include <functional>
namespace inde::github {
using services::A;
using services::O;
using services::V;
namespace fs = std::filesystem;
struct Configuration {
  fs::path resources;
  std::string client_id, app_slug, api{"https://api.github.com"},
      oauth{"https://github.com/login"};
  bool demo{};
  static Configuration load(const fs::path &);
};
class Client {
public:
  explicit Client(Configuration);
  ~Client();
  Client(const Client &) = delete;
  Client &operator=(const Client &) = delete;
  void login(const std::function<void(const V &)> &device);
  void cancel();
  void reset_cancellation();
  void disconnect();
  V user();
  A repositories();
  A branches(const std::string &repo);
  V repository(const std::string &repo);
  V api(const std::string &endpoint, const std::string &method = "GET",
        const V &body = {}, bool allow_missing = false);
  const Configuration &configuration() const { return config_; }
  static void validate_repository(const std::string &);

private:
  V request_api(const std::string &, const std::string &, const V &,
                const std::string &, bool = false);
  V oauth(const std::string &, const O &);
  V tokens();
  void save_tokens(const V &, const V &);
  void pause(unsigned seconds);
  Configuration config_;
  services::Vault vault_;
  GCancellable *cancel_{};
};
fs::path resources_root();
} // namespace inde::github

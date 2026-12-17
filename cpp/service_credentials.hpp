#pragma once
#include "inde/persistence/json.hpp"
#include <filesystem>
#include <string>
namespace inde::services {
using V = persistence::json::Value;
using O = V::Object;
using A = V::Array;
namespace fs = std::filesystem;
void require(bool, const std::string &);
std::string text(const V &, const std::string &,
                 const std::string &fallback = "");
V read_json(const fs::path &, bool private_file = false);
std::string read_file(const fs::path &, std::size_t limit = 5000000);
void private_write(const fs::path &, const std::string &);
std::string sha256(const std::string &);
std::string random_secret();
std::string escape(const std::string &);
void https_origin(const std::string &, bool demo = false);
fs::path profile_root();
class Vault {
public:
  explicit Vault(bool demo = false) : demo_(demo) {}
  void put(const std::string &key, const std::string &value) const;
  std::string get(const std::string &key) const;
  void erase(const std::string &key) const;
  V availability() const;

private:
  bool demo_{};
};
fs::path managed_credential(const std::string &api);
fs::path resolve_credential(const std::string &api);
std::string credential_token(const V &);
} // namespace inde::services

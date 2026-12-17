#pragma once
#include "inde/persistence/json.hpp"
#include <filesystem>
#include <string>
namespace inde::comments {
using V = persistence::json::Value;
class Client {
public:
  Client(std::string api, std::string site,
         const std::filesystem::path &credential);
  V health() const;
  V page(const std::string &status, std::int64_t after = 0,
         const std::string &search = "", const std::string &thread = "") const;
  V topics() const;
  V decide(const V &item, const std::string &status) const;
  V spoiler(const V &item, bool value) const;
  V erase(const V &item) const;
  V export_all() const;
  void export_private(const std::filesystem::path &) const;
  const std::string &api() const { return api_; }

private:
  V call(const std::string &, const std::string &method = "GET",
         const V &payload = {}) const;
  std::string api_, site_, token_;
  bool loopback_{};
};
std::filesystem::path default_credential();
} // namespace inde::comments

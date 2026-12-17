#pragma once
#include "service_credentials.hpp"
#include <gio/gio.h>
#include <map>
namespace inde::services {
struct HttpResponse {
  unsigned status{};
  std::string body;
};
HttpResponse http(const std::string &method, const std::string &url,
                  const std::string &body = "",
                  const std::string &type = "application/json",
                  const std::map<std::string, std::string> &headers = {},
                  GCancellable *cancel = nullptr);
} // namespace inde::services

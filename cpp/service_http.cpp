#include "service_http.hpp"
#include <array>
#include <libsoup/soup.h>
#include <memory>
namespace inde::services {
HttpResponse http(const std::string &method, const std::string &url,
                  const std::string &body, const std::string &type,
                  const std::map<std::string, std::string> &headers,
                  GCancellable *cancel) {
  const auto session = std::unique_ptr<SoupSession, decltype(&g_object_unref)>(
      soup_session_new(), &g_object_unref);
  g_object_set(session.get(), "timeout", 30, "user-agent", "INDE-Comments/1.0",
               nullptr);
  const auto message = std::unique_ptr<SoupMessage, decltype(&g_object_unref)>(
      soup_message_new(method.c_str(), url.c_str()), &g_object_unref);
  require(bool(message), "Endereço de serviço inválido.");
  soup_message_set_flags(message.get(), SOUP_MESSAGE_NO_REDIRECT);
  auto *h = soup_message_get_request_headers(message.get());
  for (const auto &[key, value] : headers)
    soup_message_headers_replace(h, key.c_str(), value.c_str());
  if (!body.empty()) {
    auto *bytes = g_bytes_new(body.data(), body.size());
    soup_message_set_request_body_from_bytes(message.get(), type.c_str(),
                                             bytes);
    g_bytes_unref(bytes);
  }
  GError *error{};
  const auto stream = std::unique_ptr<GInputStream, decltype(&g_object_unref)>(
      soup_session_send(session.get(), message.get(), cancel, &error),
      &g_object_unref);
  g_clear_error(&error);
  require(bool(stream), "Falha de conexão com o serviço. Tente novamente.");
  HttpResponse response{soup_message_get_status(message.get()), {}};
  require(response.status < 300 || response.status >= 400,
          "Redirecionamento recusado. Confira o endereço do serviço.");
  std::array<char, 8192> buffer{};
  while (true) {
    const auto n = g_input_stream_read(stream.get(), buffer.data(),
                                       buffer.size(), cancel, &error);
    g_clear_error(&error);
    require(n >= 0, "Leitura do serviço interrompida.");
    if (!n)
      break;
    response.body.append(buffer.data(), static_cast<std::size_t>(n));
    require(response.body.size() <= 5000000, "Resposta do serviço excessiva.");
  }
  return response;
}
} // namespace inde::services

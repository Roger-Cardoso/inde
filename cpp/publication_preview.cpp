#include "publication_preview.hpp"

#include "snapshot_model.hpp"
#include "inde/project/manifest.hpp"
#include <csignal>
#include <fcntl.h>
#include <fstream>
#include <glib-unix.h>
#include <iostream>
#include <libsoup/soup.h>
#include <map>
#include <memory>
#include <regex>
#include <unistd.h>

namespace inde::publication {
namespace {
namespace fs = std::filesystem;
namespace json = persistence::json;
using Value = json::Value;
using Object = Value::Object;
constexpr std::string_view receipt_name = "inde-publicacao.json";
constexpr std::string_view control_route = "/__inde_previa/";

void require(bool condition, const std::string &message) {
  if (!condition)
    throw std::runtime_error(message);
}

std::string read(const fs::path &path) {
  require(!fs::is_symlink(path) && fs::is_regular_file(path) &&
          fs::file_size(path) <= 160 * 1024 * 1024,
          "Arquivo de prévia indisponível: " + path.filename().string());
  std::ifstream input(path, std::ios::binary);
  std::string bytes(static_cast<std::size_t>(fs::file_size(path)), '\0');
  require(static_cast<bool>(input.read(bytes.data(), static_cast<std::streamsize>(bytes.size()))) &&
          input.peek() == std::char_traits<char>::eof(), "A geração mudou durante a leitura.");
  return bytes;
}

bool safe_path(const std::string &name) {
  if (name.empty() || name.starts_with('/') || name.find('\\') != name.npos ||
      name.find('\0') != name.npos)
    return false;
  for (const auto &part : fs::path(name))
    if (part.empty() || part == "." || part == "..")
      return false;
  return true;
}

std::string public_bytes(const fs::path &root, const std::string &name, const Value &digest) {
  require(safe_path(name), "Caminho inválido no recibo da prévia.");
  const auto path = root / name;
  require(fs::canonical(path) == path, "A geração contém um vínculo simbólico: " + name);
  auto bytes = read(path);
  require(hash(bytes) == digest.as_string(), "A edição pública mudou: " + name);
  return bytes;
}

const char *media_type(const std::string &name) {
  static const std::map<std::string, const char *, std::less<>> types{
    {".html", "text/html; charset=utf-8"}, {".css", "text/css; charset=utf-8"},
    {".js", "application/javascript; charset=utf-8"}, {".json", "application/json"},
    {".svg", "image/svg+xml"}, {".png", "image/png"}, {".jpg", "image/jpeg"},
    {".jpeg", "image/jpeg"}, {".gif", "image/gif"}, {".webp", "image/webp"},
    {".ico", "image/x-icon"}, {".woff", "font/woff"}, {".woff2", "font/woff2"},
    {".ttf", "font/ttf"}, {".otf", "font/otf"}, {".txt", "text/plain; charset=utf-8"}};
  const auto at = types.find(fs::path(name).extension().string());
  return at == types.end() ? "application/octet-stream" : at->second;
}

void open_browser(const std::string &url, const fs::path &log) {
  const int output = ::open(log.c_str(), O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC | O_NOFOLLOW, 0600);
  require(output >= 0, "O diagnóstico do navegador não pôde ser aberto. Endereço: " + url);
  const auto launcher = std::unique_ptr<GSubprocessLauncher, decltype(&g_object_unref)>(
      g_subprocess_launcher_new(G_SUBPROCESS_FLAGS_STDERR_MERGE), &g_object_unref);
  g_subprocess_launcher_take_stdout_fd(launcher.get(), output);
  g_subprocess_launcher_set_child_setup(launcher.get(), [](gpointer) { setsid(); }, nullptr, nullptr);
  constexpr auto key = "INDE_PUBLICACAO_AMBIENTE_DESKTOP";
  if (const auto *saved = g_getenv(key)) {
    const auto environment = json::parse(saved);
    for (const auto *name : {"XDG_CONFIG_HOME", "GTK_IM_MODULE", "GTK_THEME", "GSK_RENDERER", "GDK_DEBUG",
                             "GDK_DISABLE", "FONTCONFIG_FILE", "FONTCONFIG_PATH"}) {
      const auto &value = environment.at(name);
      if (value.is_null())
        g_subprocess_launcher_unsetenv(launcher.get(), name);
      else
        g_subprocess_launcher_setenv(launcher.get(), name, value.as_string().c_str(), true);
    }
  }
  g_subprocess_launcher_unsetenv(launcher.get(), key);
  g_subprocess_launcher_unsetenv(launcher.get(), "INDE_PUBLICACAO_RECURSOS");
  const char *args[] = {"xdg-open", url.c_str(), nullptr};
  GError *error{};
  auto *process = g_subprocess_launcher_spawnv(launcher.get(), args, &error);
  g_clear_error(&error);
  require(process != nullptr, "Abra manualmente no navegador: " + url);
  g_object_unref(process);
}

struct Preview {
  fs::path root;
  Object files;
  std::string prefix, token, receipt_hash;
  int port{};

  void respond(SoupServerMessage *message, std::string_view route) const {
    const auto method = std::string_view(soup_server_message_get_method(message));
    auto *uri = soup_server_message_get_uri(message);
    const auto *host = g_uri_get_host(uri);
    if (!host || std::string_view(host) != "127.0.0.1" ||
        g_uri_get_port(uri) != port || (method != "GET" && method != "HEAD")) {
      soup_server_message_set_status(message, SOUP_STATUS_NOT_FOUND, nullptr);
      return;
    }
    auto *request = soup_server_message_get_request_headers(message);
    const auto *site = soup_message_headers_get_one(request, "Sec-Fetch-Site");
    if (site && std::string_view(site) == "cross-site") {
      soup_server_message_set_status(message, SOUP_STATUS_FORBIDDEN, nullptr);
      return;
    }
    auto *headers = soup_server_message_get_response_headers(message);
    soup_message_headers_replace(headers, "Cache-Control", "no-store");
    soup_message_headers_replace(headers, "X-Content-Type-Options", "nosniff");
    if (route == std::string(control_route) + token) {
      const auto json = json::serialize(Object{{"token", token}, {"receipt_sha256", receipt_hash}}, false);
      soup_server_message_set_response(message, "application/json", SOUP_MEMORY_COPY, json.data(), json.size());
      soup_server_message_set_status(message, SOUP_STATUS_OK, nullptr);
      return;
    }
    if (!route.starts_with(prefix + "/")) {
      soup_server_message_set_status(message, SOUP_STATUS_NOT_FOUND, nullptr);
      return;
    }
    std::string name(route.substr(prefix.size() + 1));
    if (name.empty() || name.ends_with('/'))
      name += "index.html";
    const auto file = files.find(name);
    if (file == files.end()) {
      if (!name.ends_with('/') && files.contains(name + "/index.html")) {
        const auto encoded = std::unique_ptr<char, decltype(&g_free)>(
            g_uri_escape_string((prefix + "/" + name + "/").c_str(), "/", false), &g_free);
        soup_server_message_set_redirect(message, SOUP_STATUS_MOVED_PERMANENTLY, encoded.get());
      } else {
        soup_server_message_set_status(message, SOUP_STATUS_NOT_FOUND, nullptr);
      }
      return;
    }
    const auto bytes = public_bytes(root, name, file->second);
    soup_server_message_set_response(message, media_type(name), SOUP_MEMORY_COPY, bytes.data(), bytes.size());
    soup_server_message_set_status(message, SOUP_STATUS_OK, nullptr);
  }
};

void save_control(const fs::path &path, const Object &data) {
  const auto bytes = json::serialize(data, false);
  GError *error{};
  const bool ok = g_file_set_contents_full(path.c_str(), bytes.data(), static_cast<gssize>(bytes.size()),
                                          G_FILE_SET_CONTENTS_CONSISTENT, 0600, &error);
  g_clear_error(&error);
  require(ok, "Falha ao registrar a sessão de prévia.");
}
}

void serve_preview(const fs::path &output, const fs::path &control) {
  const auto root = fs::canonical(output);
  const auto receipt = read(root / receipt_name);
  const auto config = json::parse(read(root.parent_path() / "previa.json"));
  Preview preview{root, json::parse(receipt).at("arquivos").as_object(),
                  config.at("caminho_base").as_string(), project::new_uuid(), hash(receipt)};
  require(std::regex_match(preview.prefix, std::regex("(/[A-Za-z0-9_-]+)*")), "Caminho base inválido.");
  require(preview.files.contains("home/index.html"), "O pacote não contém a entrada da prévia.");
  for (const auto &[name, digest] : preview.files)
    public_bytes(root, name, digest);

  const auto server = std::unique_ptr<SoupServer, decltype(&g_object_unref)>(soup_server_new(nullptr, nullptr), &g_object_unref);
  GError *error{};
  const bool listening = soup_server_listen_local(server.get(), 0, SOUP_SERVER_LISTEN_IPV4_ONLY, &error);
  g_clear_error(&error);
  require(listening, "A prévia não conseguiu reservar uma porta local.");
  auto *addresses = soup_server_get_uris(server.get());
  if (addresses)
    preview.port = g_uri_get_port(static_cast<GUri *>(addresses->data));
  g_slist_free_full(addresses, [](gpointer uri) { g_uri_unref(static_cast<GUri *>(uri)); });
  require(preview.port > 0, "Endereço da prévia indisponível.");
  const auto url = "http://127.0.0.1:" + std::to_string(preview.port) + preview.prefix + "/home/";
  soup_server_add_handler(server.get(), nullptr, [](SoupServer *, SoupServerMessage *message, const char *route,
                                                  GHashTable *, gpointer data) {
    try {
      static_cast<const Preview *>(data)->respond(message, route);
    } catch (const std::exception &) {
      soup_server_message_set_status(message, SOUP_STATUS_CONFLICT, nullptr);
    }
  }, &preview, nullptr);
  save_control(control, {{"version", 1}, {"pid", static_cast<std::int64_t>(::getpid())},
                         {"url", url}, {"token", preview.token}, {"receipt_sha256", preview.receipt_hash}});
  const auto loop = std::unique_ptr<GMainLoop, decltype(&g_main_loop_unref)>(
      g_main_loop_new(nullptr, false), &g_main_loop_unref);
  const auto stop = [](gpointer data) -> gboolean {
    g_main_loop_quit(static_cast<GMainLoop *>(data));
    return G_SOURCE_CONTINUE;
  };
  const auto terminate = g_unix_signal_add(SIGTERM, stop, loop.get());
  const auto interrupt = g_unix_signal_add(SIGINT, stop, loop.get());
  std::cout << url << std::endl;
  try {
    open_browser(url, control.parent_path() / "navegador.log");
  } catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
  }
  g_main_loop_run(loop.get());
  g_source_remove(terminate);
  g_source_remove(interrupt);
  soup_server_disconnect(server.get());
  try {
    if (json::parse(read(control)).at("token").as_string() == preview.token)
      fs::remove(control);
  } catch (const std::exception &) {
    // Another process may already have replaced or removed this session.
  }
}

void reopen_preview(const fs::path &control) {
  for (int attempt = 0; attempt < 60 && !fs::is_regular_file(control); ++attempt)
    g_usleep(50000);
  const auto record = json::parse(read(control));
  const auto url = record.at("url").as_string();
  const auto token = record.at("token").as_string();
  require(record.at("version").as_integer() == 1 &&
          std::regex_match(token, std::regex("[a-f0-9-]{36}")) &&
          std::regex_match(url, std::regex("http://127\\.0\\.0\\.1:[0-9]{1,5}(/[A-Za-z0-9_-]+)*/home/")),
          "Registro da prévia inválido.");
  const auto origin = url.substr(0, url.find('/', sizeof("http://") - 1));
  const auto endpoint = origin + std::string(control_route) + token;
  const auto proxy = std::unique_ptr<GProxyResolver, decltype(&g_object_unref)>(
      g_simple_proxy_resolver_new(nullptr, nullptr), &g_object_unref);
  const auto session = std::unique_ptr<SoupSession, decltype(&g_object_unref)>(
      soup_session_new_with_options("timeout", 2U, "proxy-resolver", proxy.get(), nullptr), &g_object_unref);
  const auto request = std::unique_ptr<SoupMessage, decltype(&g_object_unref)>(
      soup_message_new("GET", endpoint.c_str()), &g_object_unref);
  soup_message_set_flags(request.get(), SOUP_MESSAGE_NO_REDIRECT);
  GError *error{};
  const auto body = std::unique_ptr<GBytes, decltype(&g_bytes_unref)>(
      soup_session_send_and_read(session.get(), request.get(), nullptr, &error), &g_bytes_unref);
  g_clear_error(&error);
  require(body && soup_message_get_status(request.get()) == SOUP_STATUS_OK && g_bytes_get_size(body.get()) < 300,
          "O servidor desta prévia foi encerrado.");
  gsize count{};
  const auto *bytes = static_cast<const char *>(g_bytes_get_data(body.get(), &count));
  const auto running = json::parse(std::string_view(bytes, count));
  require(running.at("token").as_string() == token &&
          running.at("receipt_sha256").as_string() == record.at("receipt_sha256").as_string(),
          "A sessão não corresponde à geração preparada.");
  open_browser(url, control.parent_path() / "navegador.log");
}
}

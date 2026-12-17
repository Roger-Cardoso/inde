#include "service_credentials.hpp"
#include <array>
#include <fcntl.h>
#include <fstream>
#include <gio/gio.h>
#include <gmodule.h>
#include <memory>
#include <sys/stat.h>
#include <unistd.h>
namespace inde::services {
namespace json = persistence::json;
void require(bool yes, const std::string &message) {
  if (!yes)
    throw std::runtime_error(message);
}
std::string text(const V &v, const std::string &key,
                 const std::string &fallback) {
  const auto it = v.as_object().find(key);
  return it == v.as_object().end() ? fallback : it->second.as_string();
}
std::string read_file(const fs::path &p, std::size_t limit) {
  require(!fs::is_symlink(p) && fs::is_regular_file(p) &&
              fs::file_size(p) <= limit,
          "Arquivo de serviço indisponível ou excessivo.");
  std::ifstream in(p, std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(in), {});
}
V read_json(const fs::path &p, bool private_file) {
  if (private_file) {
    struct stat st {};
    require(lstat(p.c_str(), &st) == 0 && S_ISREG(st.st_mode) &&
                !(st.st_mode & 077),
            "Proteja o arquivo privado do serviço com permissão 600.");
  }
  return json::parse(read_file(p));
}
void private_write(const fs::path &p, const std::string &value) {
  const bool created = fs::create_directories(p.parent_path());
  require(!fs::is_symlink(p.parent_path()), "Diretório privado inválido.");
  if (created)
    fs::permissions(p.parent_path(), fs::perms::owner_all);
  const auto temp = p.string() + "." + random_secret().substr(0, 16);
  const int fd = ::open(
      temp.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC | O_NOFOLLOW, 0600);
  require(fd >= 0, "Não foi possível criar o arquivo privado.");
  std::size_t offset = 0;
  try {
    while (offset < value.size()) {
      const auto n = ::write(fd, value.data() + offset, value.size() - offset);
      require(n > 0, "Não foi possível gravar o arquivo privado.");
      offset += static_cast<std::size_t>(n);
    }
    require(::fsync(fd) == 0, "Não foi possível confirmar a gravação privada.");
    fs::rename(temp, p);
    ::close(fd);
  } catch (...) {
    ::close(fd);
    ::unlink(temp.c_str());
    throw;
  }
}
std::string sha256(const std::string &v) {
  gchar *sum = g_compute_checksum_for_data(
      G_CHECKSUM_SHA256, reinterpret_cast<const guchar *>(v.data()), v.size());
  const std::string out(sum);
  g_free(sum);
  return out;
}
std::string random_secret() {
  std::array<unsigned char, 32> bytes{};
  std::ifstream random("/dev/urandom", std::ios::binary);
  random.read(reinterpret_cast<char *>(bytes.data()), bytes.size());
  require(random.gcount() == static_cast<std::streamsize>(bytes.size()),
          "Gerador seguro indisponível.");
  constexpr char hex[] = "0123456789abcdef";
  std::string out;
  for (const auto b : bytes) {
    out += hex[b >> 4];
    out += hex[b & 15];
  }
  return out;
}
std::string escape(const std::string &v) {
  gchar *s = g_uri_escape_string(v.c_str(), nullptr, false);
  const std::string out(s);
  g_free(s);
  return out;
}
void https_origin(const std::string &value, bool demo) {
  GError *error{};
  auto *uri = g_uri_parse(value.c_str(), G_URI_FLAGS_NONE, &error);
  g_clear_error(&error);
  const std::string host =
      uri && g_uri_get_host(uri) ? g_uri_get_host(uri) : "";
  const bool local = host == "127.0.0.1";
  const bool ok =
      uri && !host.empty() && !g_uri_get_userinfo(uri) &&
      !g_uri_get_query(uri) && !g_uri_get_fragment(uri) &&
      (!g_uri_get_path(uri) || !*g_uri_get_path(uri)) &&
      (std::string(g_uri_get_scheme(uri)) == "https" ||
       (demo && local && std::string(g_uri_get_scheme(uri)) == "http"));
  if (uri)
    g_uri_unref(uri);
  require(ok, "Informe uma origem HTTPS sem caminho.");
}
fs::path profile_root() {
  return fs::path(g_get_user_config_dir()) / "inde/services";
}
namespace {
void key_ok(const std::string &key) {
  require(!key.empty() && key.size() <= 160 &&
              key.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789.-") ==
                  std::string::npos,
          "Referência privada inválida.");
}
struct SecretApi {
  GModule *module{};
  using Store = gboolean (*)(const void *, GHashTable *, const gchar *,
                             const gchar *, const gchar *, GCancellable *,
                             GError **);
  using Lookup = gchar *(*)(const void *, GHashTable *, GCancellable *,
                            GError **);
  using Clear = gboolean (*)(const void *, GHashTable *, GCancellable *,
                             GError **);
  Store store{};
  Lookup lookup{};
  Clear clear{};
  void (*free_password)(gchar *){};
  SecretApi() {
    module = g_module_open("libsecret-1.so.0", G_MODULE_BIND_LAZY);
    require(module, "Instale libsecret e habilite o cofre de senhas do desktop "
                    "para conectar serviços.");
    // GObject keeps static type names and callbacks owned by this module.
    g_module_make_resident(module);
    require(g_module_symbol(module, "secret_password_storev_sync",
                            reinterpret_cast<gpointer *>(&store)) &&
                g_module_symbol(module, "secret_password_lookupv_sync",
                                reinterpret_cast<gpointer *>(&lookup)) &&
                g_module_symbol(module, "secret_password_clearv_sync",
                                reinterpret_cast<gpointer *>(&clear)) &&
                g_module_symbol(module, "secret_password_free",
                                reinterpret_cast<gpointer *>(&free_password)),
            "Cofre de senhas incompatível.");
  }
  ~SecretApi() {
    if (module)
      g_module_close(module);
  }
};
GHashTable *attributes(const std::string &key) {
  auto *a = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
  g_hash_table_insert(a, g_strdup("application"),
                      g_strdup("io.github.inde.services"));
  g_hash_table_insert(a, g_strdup("profile"),
                      g_strdup(sha256(profile_root().string()).c_str()));
  g_hash_table_insert(a, g_strdup("key"), g_strdup(key.c_str()));
  return a;
}
void vault_error(GError *error) {
  const bool ok = !error;
  g_clear_error(&error);
  require(ok, "O cofre do desktop não confirmou a operação. Desbloqueie-o e "
              "tente novamente.");
}
} // namespace
V Vault::availability() const {
  if (demo_) {
    require(g_getenv("INDE_SERVICES_DEMO_CONFIG") || g_getenv("INDE_GITHUB_DEMO_CONFIG"),
            "Cofre fictício restrito à demo explícita.");
    return O{{"available", true}, {"backend", "demo-file"},
             {"message", "Cofre fictício da demonstração."}};
  }
  try {
    SecretApi api;
    GError *error{};
    auto *bus = g_bus_get_sync(G_BUS_TYPE_SESSION,
                               g_cancellable_get_current(), &error);
    g_clear_error(&error);
    require(bus, "A sessão do desktop não disponibilizou o cofre de senhas. "
                 "Entre em uma sessão gráfica com Secret Service habilitado.");
    const auto connection =
        std::unique_ptr<GDBusConnection, decltype(&g_object_unref)>(
            bus, &g_object_unref);
    // Inspect the bus registry only: never start/unlock a provider or read keys.
    bool registered = false;
    for (const auto *method : {"ListNames", "ListActivatableNames"}) {
      auto *reply = g_dbus_connection_call_sync(
          bus, "org.freedesktop.DBus", "/org/freedesktop/DBus",
          "org.freedesktop.DBus", method, nullptr,
          G_VARIANT_TYPE("(as)"), G_DBUS_CALL_FLAGS_NONE, 3000,
          g_cancellable_get_current(), &error);
      g_clear_error(&error);
      require(reply, "Não foi possível conferir o cofre na sessão do desktop.");
      gchar **names{};
      g_variant_get(reply, "(^as)", &names);
      for (auto **name = names; name && *name; ++name)
        registered |= std::string(*name) == "org.freedesktop.secrets";
      g_strfreev(names);
      g_variant_unref(reply);
    }
    require(registered,
            "Habilite um cofre compatível com Secret Service no desktop "
            "(por exemplo, GNOME Keyring ou KWallet com esse suporte).");
    return O{{"available", true}, {"backend", "secret-service"},
             {"message", "Cofre do desktop disponível. Ele poderá pedir "
                         "desbloqueio ao guardar a autorização."}};
  } catch (const std::exception &e) {
    return O{{"available", false}, {"backend", "secret-service"},
             {"message", e.what()}};
  }
}
void Vault::put(const std::string &key, const std::string &value) const {
  key_ok(key);
  if (demo_) {
    require(g_getenv("INDE_SERVICES_DEMO_CONFIG") || g_getenv("INDE_GITHUB_DEMO_CONFIG"),
            "Cofre fictício restrito à demo explícita.");
    private_write(profile_root() / "demo-vault" / key, value);
    return;
  }
  SecretApi api;
  auto *a = attributes(key);
  GError *error{};
  const bool ok =
      api.store(nullptr, a, nullptr, "INDE — Serviços de publicação",
                value.c_str(), g_cancellable_get_current(), &error);
  g_hash_table_unref(a);
  vault_error(error);
  require(ok, "Cofre não confirmou a gravação.");
}
std::string Vault::get(const std::string &key) const {
  key_ok(key);
  if (demo_) {
    require(g_getenv("INDE_SERVICES_DEMO_CONFIG") || g_getenv("INDE_GITHUB_DEMO_CONFIG"),
            "Cofre fictício restrito à demo explícita.");
    return read_file(profile_root() / "demo-vault" / key, 65536);
  }
  SecretApi api;
  auto *a = attributes(key);
  GError *error{};
  auto *value = api.lookup(nullptr, a, g_cancellable_get_current(), &error);
  g_hash_table_unref(a);
  vault_error(error);
  require(
      value,
      "Reconecte este computador ao serviço; a credencial não está no cofre.");
  const std::string out(value);
  api.free_password(value);
  return out;
}
void Vault::erase(const std::string &key) const {
  key_ok(key);
  if (demo_) {
    require(g_getenv("INDE_SERVICES_DEMO_CONFIG") || g_getenv("INDE_GITHUB_DEMO_CONFIG"),
            "Cofre fictício restrito à demo explícita.");
    fs::remove(profile_root() / "demo-vault" / key);
    return;
  }
  SecretApi api;
  auto *a = attributes(key);
  GError *error{};
  api.clear(nullptr, a, g_cancellable_get_current(), &error);
  g_hash_table_unref(a);
  vault_error(error);
}
fs::path managed_credential(const std::string &api) {
  return profile_root() / "connections" / (sha256(api) + ".json");
}
fs::path resolve_credential(const std::string &api) {
  const auto p = managed_credential(api);
  return fs::is_regular_file(p) ? p
                                : fs::path(g_get_home_dir()) /
                                      ".config/literature/comments-admin.json";
}
std::string credential_token(const V &v) {
  const auto ref = text(v, "secret_ref");
  return ref.empty() ? text(v, "admin_token")
                     : Vault(text(v, "vault") == "demo-file").get(ref);
}
} // namespace inde::services

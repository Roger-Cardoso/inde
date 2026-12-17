#include "pages_transport.hpp"
#include "service_credentials.hpp"
#include "service_http.hpp"
#include "github_client.hpp"
#include "publication_package.hpp"

#include "inde/project/manifest.hpp"
#include "snapshot_model.hpp"
#include <algorithm>
#include <array>
#include <fstream>
#include <gio/gio.h>
#include <memory>
#include <regex>
#include <set>
#include <sstream>
#include <tuple>

namespace inde::publication {
namespace {
using namespace persistence;
namespace fs = std::filesystem;
constexpr std::string_view prefix = "publicado/";
constexpr auto marker = pages_manifest_name;
// SHA-1 of the canonical Git object "tree 0\0". A commit can reference it
// even when GitHub returns 404 for GET /git/trees/{sha}.
constexpr std::string_view empty_tree = "4b825dc642cb6eb9a060e54bf8d69288fbee4904";
constexpr auto file_limit = 50 * 1024 * 1024;
constexpr auto send_limit = 150 * 1024 * 1024;

void require(bool allowed, const std::string &message) {
  if (!allowed) throw std::runtime_error(message);
}
std::string text(const V &item, std::string_view key) { return item.at(key).as_string(); }
std::string read(const fs::path &path, std::uintmax_t limit = file_limit) {
  require(fs::is_regular_file(path) && !fs::is_symlink(path), "Arquivo indisponível: " + path.filename().string());
  const auto size = fs::file_size(path);
  require(size <= limit, "Arquivo acima do limite: " + path.filename().string());
  std::ifstream stream(path, std::ios::binary);
  std::string bytes(static_cast<std::size_t>(size), '\0');
  require(static_cast<bool>(stream.read(bytes.data(), static_cast<std::streamsize>(size))) &&
          stream.peek() == std::char_traits<char>::eof(), "O arquivo mudou durante a leitura.");
  return bytes;
}
V read_json(const fs::path &path) { return json::parse(read(path)); }
void write(const fs::path &path, const std::string &bytes) {
  GError *error{};
  const auto flags = static_cast<GFileSetContentsFlags>(
      G_FILE_SET_CONTENTS_CONSISTENT | G_FILE_SET_CONTENTS_DURABLE);
  const bool written = g_file_set_contents_full(path.c_str(), bytes.data(),
      static_cast<gssize>(bytes.size()), flags, 0600, &error);
  g_clear_error(&error);
  require(written, "Falha ao gravar " + path.filename().string() + ".");
}

std::string escaped(const std::string &value) {
  const std::unique_ptr<char, decltype(&g_free)> result(
      g_uri_escape_string(value.c_str(), nullptr, false), &g_free);
  return result.get();
}
std::string base64_decode(const std::string &value) {
  gsize size{};
  const std::unique_ptr<guchar, decltype(&g_free)> data(g_base64_decode(value.c_str(), &size), &g_free);
  return {reinterpret_cast<const char *>(data.get()), size};
}
std::string base64_encode(const std::string &value) {
  const std::unique_ptr<gchar, decltype(&g_free)> data(
      g_base64_encode(reinterpret_cast<const guchar *>(value.data()), value.size()), &g_free);
  return data.get();
}
std::string git_blob(const std::string &bytes) {
  const auto payload = "blob " + std::to_string(bytes.size()) + '\0' + bytes;
  const std::unique_ptr<gchar, decltype(&g_free)> digest(
      g_compute_checksum_for_data(G_CHECKSUM_SHA1,
        reinterpret_cast<const guchar *>(payload.data()), payload.size()), &g_free);
  return digest.get();
}
constexpr auto native_workflow_path=".github/workflows/inde-pages.yml";
std::string workflow_source(const std::string &branch) {
  auto branches=json::serialize(A{branch},false);if(branches.ends_with('\n'))branches.pop_back();
  return "# inde-pages-native-v1\nname: INDE Pages\non:\n  push:\n    branches: "+branches+
      "\n    paths: ['publicado/**', '.github/workflows/inde-pages.yml']\n  workflow_dispatch:\n"
      "permissions:\n  contents: read\n  pages: write\n  id-token: write\n"
      "concurrency:\n  group: inde-pages\n  cancel-in-progress: false\n"
      "jobs:\n  deploy:\n    runs-on: ubuntu-latest\n    environment:\n      name: github-pages\n"
      "      url: ${{ steps.deployment.outputs.page_url }}\n    steps:\n"
      "      - uses: actions/checkout@v6\n        with:\n          persist-credentials: false\n"
      "      - uses: actions/configure-pages@v5\n"
      "      - uses: actions/upload-pages-artifact@v4\n        with:\n"
      "          name: github-pages-${{ github.run_id }}-${{ github.run_attempt }}\n          path: publicado\n"
      "      - uses: actions/deploy-pages@v4\n        id: deployment\n        with:\n"
      "          artifact_name: github-pages-${{ github.run_id }}-${{ github.run_attempt }}\n";
}

struct Target {
  std::string repo, branch;
  std::shared_ptr<github::Client> client;
  V api(const std::string &path,const std::string &method="GET",const V &body={},bool missing=false)const{return client->api("/"+path,method,body,missing);}
  std::string path() const { return "repos/" + repo; }
  std::string ref() const { return path() + "/git/ref/heads/" + escaped(branch); }
  std::string head() const { return text(api(ref()).at("object"), "sha"); }
};
Target check_target(const fs::path &output, const std::string &repo, const std::string &branch) {
  static const std::regex repository("[A-Za-z0-9][A-Za-z0-9-]*/[A-Za-z0-9_.-]+");
  static const std::regex branch_name("[A-Za-z0-9][A-Za-z0-9_./-]{0,100}");
  require(std::regex_match(repo, repository) && std::regex_match(branch, branch_name) &&
          branch.find("..") == branch.npos && !branch.ends_with('/') && branch.find("//") == branch.npos,
          "Repositório ou branch inválida.");
  for (const auto &component : fs::path(branch)) {
    const auto name = component.string();
    require(!name.starts_with('.') && !name.ends_with('.') && !name.ends_with(".lock"), "Branch inválida.");
  }
  const auto local = read_json(output.parent_path() / "github-destino.json");
  require(text(local, "repositorio") == repo && text(local, "branch") == branch,
          "O destino difere da configuração do Site.");
  return {repo, branch, std::make_shared<github::Client>(github::Configuration::load(github::resources_root()))};
}

bool public_path(const fs::path &path) {
  const auto name = path.generic_string();
  if (name == "CNAME" || name == ".nojekyll")
    return true;
  static const std::set<std::string> private_dirs{"autoria", "node_modules", "__pycache__",
      "backend", "scripts", "tests", "exports"};
  static const std::set<std::string> private_names{"editorial.json", "comments-admin.json", "publicacao-studio.json", "comentarios-privados.json"};
  static const std::set<std::string> extensions{".html", ".css", ".js", ".json", ".svg",
      ".png", ".jpg", ".jpeg", ".webp", ".gif", ".ico", ".woff", ".woff2", ".ttf", ".otf", ".txt"};
  if (path.is_absolute() || name.find('\\') != name.npos ||
      private_names.contains(path.filename().string()))
    return false;
  for (const auto &part : path) {
    const auto component = part.string();
    if (component.starts_with('.') || private_dirs.contains(component)) return false;
  }
  auto extension = path.extension().string();
  std::ranges::transform(extension, extension.begin(), [](unsigned char c) { return static_cast<char>(g_ascii_tolower(static_cast<char>(c))); });
  return extensions.contains(extension);
}

std::string manifest_hash(const O &files) {
  const auto json_text = json::serialize(files, false);
  glong units{};
  const std::unique_ptr<gunichar2, decltype(&g_free)> data(
      g_utf8_to_utf16(json_text.data(), static_cast<glong>(json_text.size()), nullptr, &units, nullptr),
      &g_free);
  require(static_cast<bool>(data), "Nome público fora de UTF-8.");
  constexpr std::string_view hex = "0123456789abcdef";
  std::string ascii;
  for (glong index = 0; index + 1 < units; ++index) {
    auto v = data.get()[index];
    if (v < 127) ascii.push_back(static_cast<char>(v));
    else {
      ascii += "\\u";
      for (auto shift : {12, 8, 4, 0}) ascii.push_back(hex[(v >> shift) & 15]);
    }
  }
  return hash(ascii);
}

void require_pages_files(const O &files) {
  for (const auto *name : {"index.html", "privacidade.html", "home/index.html", "catalogo.json",
                           "configuracao-site.json", "CNAME", "geracao.json", "comentarios-manifesto.json"})
    require(files.contains(name), std::string("Faltou um arquivo público obrigatório: ") + name);
}

struct Package {
  V manifest;
  O entries;
};
Package inspect(const fs::path &output) {
  require(!fs::is_symlink(output) && fs::is_directory(output), "Pasta da publicação indisponível.");
  const auto raw_manifest = read(output / marker);
  const auto manifest = json::parse(raw_manifest);
  const auto &declared = manifest.at("arquivos").as_object();
  O files, entries;
  for (const auto &item : fs::recursive_directory_iterator(output)) {
    require(!item.is_symlink(), "O catálogo contém um vínculo simbólico.");
    if (item.is_directory())
      continue;
    const auto relative = item.path().lexically_relative(output);
    if (relative == marker)
      continue;
    const auto name = relative.generic_string();
    require(public_path(relative) && declared.contains(name), "Arquivo fora do catálogo revisado: " + name);
    const auto bytes = read(item.path());
    files.emplace(name, hash(bytes));
    entries.emplace(std::string(prefix) + name,
        O{{"sha", git_blob(bytes)}, {"bytes", static_cast<std::int64_t>(bytes.size())}});
  }
  require_pages_files(files);
  require(json::serialize(files, false) == json::serialize(declared, false) &&
          manifest.at("schema_version").as_integer() == 1 &&
          text(manifest, "conteudo_sha256") == manifest_hash(files),
          "O catálogo público mudou após a geração.");
  entries.emplace(std::string(prefix) + marker, O{{"sha", git_blob(raw_manifest)},
      {"bytes", static_cast<std::int64_t>(raw_manifest.size())}});
  return {manifest, std::move(entries)};
}

V review(const fs::path &output, const Target &target) {
  const auto package = inspect(output);
  const auto head = target.head();
  const auto tree = text(target.api(target.path() + "/git/commits/" + head).at("tree"), "sha");
  const V listing = tree == empty_tree
      ? V{O{{"tree", A{}}, {"truncated", false}}}
      : target.api(target.path() + "/git/trees/" + tree + "?recursive=1");
  require(!listing.at("truncated").as_boolean(), "O GitHub retornou uma árvore incompleta.");
  O remote;
  A other_workflows;
  for (const auto &item : listing.at("tree").as_array()) {
    const auto path = text(item, "path"), type = text(item, "type");
    if (type == "blob" && path.starts_with(".github/workflows/") &&
        (path.ends_with(".yml") || path.ends_with(".yaml")) &&
        path != native_workflow_path && path != ".github/workflows/pages.yml")
      other_workflows.emplace_back(path);
    require(path != "publicado" || type == "tree", "O caminho publicado/ já é usado por um arquivo.");
    if (!path.starts_with(prefix) || type == "tree")
      continue;
    const auto mode = text(item, "mode");
    require(type == "blob" && (mode == "100644" || mode == "100755"),
            "Há vínculos ou entradas incompatíveis na publicação remota.");
    remote.emplace(path, item.at("sha"));
  }
  require(remote.empty() || remote.contains(std::string(prefix) + marker),
          "O caminho publicado/ pertence a uma publicação sem manifesto do UniLit.");
  const auto old_workflow=target.api(target.path()+"/contents/.github/workflows/pages.yml?ref="+escaped(head),"GET",{},true);
  const bool compatible=!old_workflow.is_null() && base64_decode(text(old_workflow,"content")).find("literature-studio-snapshot-v1")!=std::string::npos;
  const auto native=target.api(target.path()+"/contents/"+native_workflow_path+"?ref="+escaped(head),"GET",{},true);
  const bool use_native=!compatible || !native.is_null();
  if(!native.is_null())require(base64_decode(text(native,"content")).find("# inde-pages-native-v1")!=std::string::npos,
      "Já existe inde-pages.yml de outra origem. Confira esse arquivo antes de preparar o envio.");
  const auto pages=target.api(target.path()+"/pages","GET",{},true);
  const bool pages_ready=!pages.is_null() && pages.as_object().contains("build_type") && text(pages,"build_type")=="workflow";
  O changes;
  std::int64_t size{};
  for (const auto &[name, entry] : package.entries) {
    const auto former = remote.find(name);
    if (former != remote.end() && former->second.as_string() == text(entry, "sha"))
      continue;
    auto change = entry.as_object();
    change.emplace("acao", former == remote.end() ? "criar" : "alterar");
    size += entry.at("bytes").as_integer();
    changes.emplace(name, std::move(change));
  }
  for (const auto &[name, previous] : remote)
    if (!package.entries.contains(name))
      changes.emplace(name, O{{"acao", "remover"}, {"bytes", 0}, {"sha", nullptr}});
  if(use_native){
    const auto bytes=workflow_source(target.branch);const auto sha=git_blob(bytes);
    if(native.is_null() || text(native,"sha")!=sha)
      changes.emplace(native_workflow_path,O{{"acao",native.is_null()?"criar":"alterar"},
          {"bytes",static_cast<std::int64_t>(bytes.size())},{"sha",sha}});
  }
  require(size <= send_limit, "O envio contém mais de 150 MiB de arquivos alterados.");
  return O{{"repositorio", target.repo}, {"branch", target.branch}, {"head", head}, {"tree", tree},
           {"conteudo_sha256", package.manifest.at("conteudo_sha256")},
           {"arvore_vazia", tree == empty_tree},
           {"workflow",use_native?"inde-pages.yml":"pages.yml"},{"pages_ready",pages_ready},
           {"other_pages_workflow",!old_workflow.is_null() && !compatible},
           {"other_workflows",other_workflows},
           {"mudancas", std::move(changes)}};
}

V send(const fs::path &output, const Target &target, const V &approved) {
  const auto current = review(output, target);
  require(json::serialize(current, false) == json::serialize(approved, false),
          "O destino ou o catálogo mudou. Prepare uma nova revisão.");
  const auto head = text(current, "head");
  const auto expected = text(current, "conteudo_sha256");
  const auto &changes = current.at("mudancas").as_object();
  O receipt{{"commit", head}, {"repositorio", target.repo}, {"branch", target.branch},
            {"conteudo_sha256", expected},{"workflow",current.at("workflow")},
            {"pages_ready",current.at("pages_ready")}};
  if (changes.empty())
    return receipt;
  auto tree = text(current, "tree");
  A batch;
  const auto flush = [&] {
    O body{{"tree", batch}};
    if (tree != empty_tree) body.emplace("base_tree", tree);
    tree = text(target.api(target.path() + "/git/trees", "POST", body), "sha");
    batch.clear();
  };
  for (const auto &[path, change] : changes) {
    const auto &sha = change.at("sha");
    if (!sha.is_null()) {
      const auto bytes = path==native_workflow_path?workflow_source(target.branch):read(output / path.substr(prefix.size()));
      require(git_blob(bytes) == sha.as_string(), "O arquivo mudou depois da revisão: " + path);
      const auto blob = target.api(target.path() + "/git/blobs", "POST",
                            O{{"encoding", "base64"}, {"content", base64_encode(bytes)}});
      require(text(blob, "sha") == sha.as_string(), "O GitHub retornou outro conteúdo.");
    }
    batch.emplace_back(O{{"path", path}, {"mode", "100644"}, {"type", "blob"}, {"sha", sha}});
    if (batch.size() == 100) flush();
  }
  if (!batch.empty()) flush();
  require(target.head() == head && text(inspect(output).manifest, "conteudo_sha256") == expected,
          "A branch ou o catálogo mudou durante o envio.");
  const auto commit = text(target.api(target.path() + "/git/commits", "POST",
      O{{"message", "Atualiza o catálogo publicado pelo INDE"}, {"tree", tree}, {"parents", A{head}}}), "sha");
  require(target.head() == head, "A branch mudou durante o envio.");
  try {
    target.api(target.path() + "/git/refs/heads/" + escaped(target.branch), "PATCH", O{{"sha", commit}, {"force", false}});
  } catch (const std::runtime_error &) {
    if (target.head() != commit) throw;
  }
  receipt["commit"] = commit;
  receipt["criado_em"] = project::utc_now();
  return receipt;
}

V deployment(const Target &target, const std::string &commit,const std::string &workflow) {
  require(workflow=="pages.yml" || workflow=="inde-pages.yml","Workflow do recibo inválido.");
  const auto runs = target.api(target.path() + "/actions/workflows/"+workflow+"/runs?event=push&per_page=10&branch=" +
                        escaped(target.branch) + "&head_sha=" + escaped(commit));
  V best;
  std::pair<std::int64_t, std::int64_t> latest{};
  for (const auto &run : runs.at("workflow_runs").as_array()) {
    if (text(run, "head_sha") != commit || text(run, "event") != "push")
      continue;
    const auto &fields = run.as_object();
    const auto order = std::pair{run.at("id").as_integer(),
                                 fields.contains("run_attempt") ? run.at("run_attempt").as_integer() : 1};
    if (order > latest) {
      best = run;
      latest = order;
    }
  }
  return best;
}
std::string published_tree(const Target &target, const std::string &commit) {
  const auto root = target.api(target.path() + "/git/commits/" + escaped(commit));
  const auto tree = target.api(target.path() + "/git/trees/" + text(root.at("tree"), "sha"));
  require(!tree.at("truncated").as_boolean(), "A árvore da publicação está incompleta.");
  for (const auto &entry : tree.at("tree").as_array())
    if (text(entry, "path") == "publicado" && text(entry, "type") == "tree")
      return text(entry, "sha");
  return {};
}
std::string deployment_report(const Target &target, const V &run) {
  std::ostringstream out;
  const auto state = text(run, "status");
  const auto conclusion = run.at("conclusion").is_null() ? "" : text(run, "conclusion");
  if (state != "completed") {
    out << (state == "queued" ? "Implantação na fila do GitHub." :
            state == "waiting" || state == "pending" ? "Implantação aguardando liberação no GitHub." :
            "Implantação em andamento no GitHub.")
        << " O envio ao repositório já foi concluído; a publicação na web ainda não foi confirmada.";
  } else if (conclusion == "success") {
    out << "Site publicado: implantação concluída com sucesso.";
  } else {
    out << (conclusion == "cancelled" ? "Implantação cancelada." :
            conclusion == "timed_out" ? "A implantação excedeu o prazo do GitHub." :
            conclusion == "failure" ? "Falha na implantação do site." :
            "A execução terminou sem confirmar a publicação do site.")
        << " Os arquivos chegaram ao repositório, mas esta execução não colocou o novo site no ar."
        << " O site anterior pode continuar aparecendo.";
    try {
      const auto jobs = target.api(target.path() + "/actions/runs/" +
          std::to_string(run.at("id").as_integer()) + "/jobs?filter=latest&per_page=100");
      for (const auto &job : jobs.at("jobs").as_array()) {
        const auto failed = [](const V &item) {
          return !item.at("conclusion").is_null() &&
              (text(item, "conclusion") == "failure" || text(item, "conclusion") == "timed_out");
        };
        if (!failed(job)) continue;
        out << "\nTarefa com falha: " << text(job, "name") << '.';
        for (const auto &step : job.at("steps").as_array())
          if (failed(step)) out << "\nEtapa com falha: " << text(step, "name") << '.';
      }
    } catch (const std::exception &) {
      out << "\nO GitHub não disponibilizou os detalhes das etapas nesta consulta.";
    }
    out << "\nAbra o registro abaixo para consultar o motivo e repetir a implantação pelo GitHub."
        << " Reenviar os mesmos arquivos não é necessário para repetir a execução.";
  }
  out << "\nRegistro da implantação: " << text(run, "html_url");
  return out.str();
}
void sync_threads(const fs::path &output, const Target &target, const V &receipt, const V &run_data) {
  require(!run_data.is_null() && !run_data.at("conclusion").is_null() &&
          text(run_data, "conclusion") == "success", "Aguarde a implantação do catálogo.");
  const auto package = inspect(output);
  require(text(package.manifest, "conteudo_sha256") == text(receipt, "conteudo_sha256"),
          "O pacote não corresponde ao recibo de envio.");
  const auto commit = text(receipt, "commit");
  require(target.head() == commit, "A branch de publicação mudou.");
  const auto remote = target.api(target.path() + "/contents/" + std::string(prefix) + marker + "?ref=" + escaped(commit));
  require(json::serialize(json::parse(base64_decode(text(remote, "content"))), false) ==
          json::serialize(package.manifest, false), "O manifesto remoto difere do catálogo revisado.");
  const auto public_config = read(output / "configuracao-site.json");
  require(hash(public_config) == text(package.manifest.at("arquivos"), "configuracao-site.json"),
          "A configuração pública mudou durante a leitura.");
  const auto origin = text(json::parse(public_config).at("comentarios"), "api_url");
  const std::unique_ptr<GUri, decltype(&g_uri_unref)> uri(g_uri_parse(origin.c_str(), G_URI_FLAGS_NONE, nullptr), &g_uri_unref);
  const auto *path = uri ? g_uri_get_path(uri.get()) : nullptr;
  require(uri && g_uri_get_scheme(uri.get()) && std::string_view(g_uri_get_scheme(uri.get())) == "https" &&
          g_uri_get_host(uri.get()) && !g_uri_get_userinfo(uri.get()) &&
          g_uri_get_port(uri.get()) < 0 && (!path || !*path) &&
          !g_uri_get_query(uri.get()) && !g_uri_get_fragment(uri.get()), "Origem do serviço inválida.");
  const auto credentials = read_json(services::resolve_credential(origin));
  const auto token = services::credential_token(credentials);
  require(text(credentials, "api_url") == origin && token.size() >= 32 &&
          std::ranges::all_of(token, [](unsigned char c) { return c >= 33 && c <= 126; }),
          "A credencial local pertence a outro serviço ou é inválida.");
  const auto raw = read(output / "comentarios-manifesto.json");
  require(hash(raw) == text(package.manifest.at("arquivos"), "comentarios-manifesto.json"),
          "O manifesto das discussões mudou durante a leitura.");
  const auto manifest = json::parse(raw);
  require(manifest.at("schema_version").as_integer() == 1, "Manifesto de discussões incompatível.");
  const auto &threads = manifest.at("threads").as_array();
  const auto generation = project::new_uuid();
  const auto post = [&](const std::string &route, const V &payload) {
    const auto response=services::http("POST",origin+route,json::serialize(payload,false),
        "application/json",{{"Authorization","Bearer "+token}});
    require(response.status>=200 && response.status<300,
            "O serviço recusou a sincronização de discussões.");
  };
  for (std::size_t start = 0; start < std::max<std::size_t>(1, threads.size()); start += 20) {
    const auto it = threads.begin() + static_cast<std::ptrdiff_t>(start);
    const auto end = threads.begin() + static_cast<std::ptrdiff_t>(std::min(start + 20, threads.size()));
    post("/v1/admin/threads", O{{"generation", generation}, {"threads", A(it, end)}});
  }
  post("/v1/admin/threads/commit", O{{"generation", generation},
       {"total", static_cast<std::int64_t>(threads.size())}});
}
}

V pages_manifest(const O &files) {
  require_pages_files(files);
  for (const auto &entry : files)
    require(public_path(entry.first), "Arquivo fora do contrato do UniLit: " + entry.first);
  return O{{"schema_version", 1}, {"arquivos", files}, {"conteudo_sha256", manifest_hash(files)}};
}

std::string pages_operation(const std::string &operation, const fs::path &output,
                            const std::string &repository, const std::string &branch,
                            const std::string &approved) {
  const auto target = check_target(output, repository, branch);
  const auto review_file = output.parent_path() / "github-revisao.json";
  const auto receipt_file = output.parent_path() / "github-recibo.json";
  std::ostringstream result;
  if (operation == "revisar") {
    const auto proposal = review(output, target);
    const auto bytes = json::serialize(proposal, false);
    write(review_file, bytes);
    result << hash(bytes) << '\n' << target.repo << " · " << target.branch << " · " << text(proposal, "head") << '\n';
    if(proposal.at("arvore_vazia").as_boolean())
      result << "A branch está sem arquivos. O envio criará a publicação e preservará o histórico existente.\n";
    result << "Workflow: " << text(proposal,"workflow") << " · artefato público: publicado/" << '\n';
    for(const auto &path:proposal.at("other_workflows").as_array())
      result << "Workflow preservado: " << path.as_string() << " (confira a convivência com Pages)\n";
    if(!proposal.at("pages_ready").as_boolean())result << "GitHub Pages ainda precisa usar GitHub Actions em https://github.com/"<<target.repo<<"/settings/pages\n";
    if(proposal.at("other_pages_workflow").as_boolean())result << "O pages.yml existente será preservado; confira a convivência com o workflow INDE antes de confirmar.\n";
    const auto &changes = proposal.at("mudancas").as_object();
    for (const auto *verb : {"criar", "alterar", "remover"}) {
      const auto count = std::ranges::count_if(changes, [verb](const auto &entry) {
        return text(entry.second, "acao") == verb;
      });
      if (!count) continue;
      result << '\n' << verb << " (" << count << ")\n";
      for (const auto &[path, change] : changes)
        if (text(change, "acao") == verb) result << "  " << path << '\n';
    }
    if (changes.empty()) result << "O catálogo já corresponde ao conteúdo do GitHub.";
  } else if (operation == "enviar") {
    const auto raw = read(review_file);
    require(hash(raw) == approved, "A revisão local mudou. Gere uma nova comparação.");
    const auto receipt = send(output, target, json::parse(raw));
    write(receipt_file, json::serialize(receipt, false));
    result << target.repo << " · " << target.branch << " · " << text(receipt, "commit");
  } else {
    require(operation == "consultar" || operation == "sincronizar", "Operação de publicação desconhecida.");
    const auto receipt = read_json(receipt_file);
    require(text(receipt, "repositorio") == repository && text(receipt, "branch") == branch,
            "O recibo pertence a outro destino.");
    const auto workflow=receipt.as_object().contains("workflow")?text(receipt,"workflow"):"pages.yml";
    auto run_data = deployment(target, text(receipt, "commit"),workflow);
    if (operation == "consultar") {
      const auto original = text(receipt, "commit");
      const auto current = target.head();
      if (current != original) {
        // A workflow repair can deploy the identical public tree from a new
        // commit. Never infer equivalence from the manifest alone.
        try {
          const auto former = published_tree(target, original);
          if (!former.empty() && former == published_tree(target, current)) {
            auto newer = deployment(target, current, workflow);
            if (!newer.is_null()) {
              run_data = std::move(newer);
              result << "Consulta da nova execução do mesmo conteúdo publicado/ (verificado pela árvore Git).\n";
            }
          } else {
            result << "A branch contém outro conteúdo. O resultado abaixo pertence ao envio deste recibo;"
                   << " compare novamente para consultar uma nova versão.\n";
          }
        } catch (const std::exception &) {
          result << "Não foi possível conferir a versão mais recente da branch."
                 << " O resultado abaixo pertence ao envio deste recibo.\n";
        }
      }
    }
    if (operation == "sincronizar") {
      sync_threads(output, target, receipt, run_data);
      result << "Discussões sincronizadas com o catálogo publicado.";
    } else if (run_data.is_null()) {
      result << "O envio ao repositório foi concluído, mas o GitHub ainda não registrou a implantação desse commit."
             << " A publicação na web ainda não foi confirmada.";
    } else {
      result << deployment_report(target, run_data);
    }
  }
  return result.str();
}
}

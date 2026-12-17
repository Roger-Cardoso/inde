#include "page_layout.hpp"
#include "github_ui.hpp"
#include "service_manager.hpp"
namespace inde::ui {
using github::A;
using github::O;
using services::require;
using services::text;
GitHubPanel::GitHubPanel(const std::filesystem::path &resources)
    : Gtk::Box(Gtk::Orientation::VERTICAL, 12),
      client_(github::Configuration::load(resources)) {
  set_margin(12);
  intro_.set_text(client_.configuration().demo
                      ? "DEMO LOCAL — autorização GitHub fictícia; objetos Git "
                        "reais em repositório isolado."
                      : "Conecte sua conta, autorize os repositórios e escolha "
                        "onde enviar o Site. Confira a comparação no Catálogo "
                        "antes de confirmar o envio.");
  for (auto *label : {&intro_, &account_, &destination_, &code_, &status_}) {
    label->set_wrap(true);
    label->set_xalign(0);
  }
  code_.set_selectable(true);
  code_.set_name("github-device-code");
  append(intro_);
  append(account_);
  append(destination_);
  for (auto *button : {&connect_, &reload_, &disconnect_, &cancel_})
    auth_.append(*button);
  append(auth_);
  append(code_);
  append(install_);
  repos_.set_name("github-repository");
  repos_.set_hexpand(true);
  append(repos_);
  branches_.set_name("github-branch");
  branches_.set_hexpand(true);
  target_.append(branches_);
  target_.append(branches_reload_);
  append(target_);
  append(default_url_);
  append(select_);
  append(status_);
  layout::wrap_toolbar(auth_,"native-github-access");
  layout::bound_choice(repos_,32);layout::bound_choice(branches_,26);
  completed_link_ =
      completion_.connect(sigc::mem_fun(*this, &GitHubPanel::finished));
  device_link_ = device_.connect([this] {
    V info;
    {
      std::lock_guard lock(mutex_);
      if (!device_info_)
        return;
      info = *device_info_;
    }
    code_.set_text("Código: " + text(info, "user_code") + "\nAutorize em " +
                   text(info, "verification_uri") + ". O código expira em " +
                   std::to_string(info.at("expires_in").as_integer() / 60) +
                   " minuto(s).");
    try {
      if (client_.configuration().demo) {
        const auto cfg =
            services::read_json(g_getenv("INDE_GITHUB_DEMO_CONFIG"), true);
        services::http("POST", text(cfg, "authorize"),
                       persistence::json::serialize(
                           O{{"user_code", info.at("user_code")}}, false));
      } else
        services::open_browser(text(info, "verification_uri"));
    } catch (const std::exception &e) {
      status_.set_text(std::string(e.what()) +
                       " Use o endereço e o código acima para concluir.");
    }
  });
  connect_.signal_clicked().connect(sigc::mem_fun(*this, &GitHubPanel::login));
  reload_.signal_clicked().connect(
      sigc::mem_fun(*this, &GitHubPanel::repositories));
  cancel_.signal_clicked().connect([this] {
    client_.cancel();
    status_.set_text("Cancelamento da conexão solicitado.");
  });
  disconnect_.signal_clicked().connect([this] {
    job(
        [this] {
          client_.disconnect();
          return V{};
        },
        [this](V) {
          account_.set_text("");
          code_.set_text("");
          found_.clear();
          repos_.remove_all();
          branches_.remove_all();
          status_.set_text(
              "Sessão removida do cofre deste computador. A autorização da App "
              "pode ser revista nas configurações de sua conta GitHub.");
        });
  });
  install_.signal_clicked().connect([this] {
    try {
      if (client_.configuration().demo) {
        status_.set_text("Os repositórios desta demo já estão autorizados no "
                         "serviço local fictício.");
        return;
      }
      const auto slug = client_.configuration().app_slug;
      require(!slug.empty(),
              "Inclua o slug público da GitHub App no cadastro do INDE.");
      services::open_browser("https://github.com/apps/" + slug +
                             "/installations/new");
    } catch (const std::exception &e) {
      status_.set_text(e.what());
    }
  });
  repos_.signal_changed().connect([this] {
    branches_.remove_all();
    for (const auto &repo : found_)
      if (text(repo, "full_name") == repos_.get_active_id().raw()) {
        const auto branch = text(repo, "default_branch");
        if (!branch.empty())
          branches_.append(branch, branch);
        branches_.set_active(0);
      }
    actions();
  });
  branches_reload_.signal_clicked().connect([this] {
    const auto repo = repos_.get_active_id().raw();
    job([this, repo] { return client_.branches(repo); },
        [this](V v) {
          branches_.remove_all();
          for (const auto &branch : v.as_array())
            branches_.append(text(branch, "name"),
                             text(branch, "name") +
                                 (branch.at("protected").as_boolean()
                                      ? " — protegida"
                                      : ""));
          branches_.set_active(0);
          status_.set_text(
              v.as_array().empty()
                  ? "O repositório precisa de um primeiro commit e uma branch."
                  : "Confira a branch antes de vincular o destino.");
        });
  });
  select_.signal_clicked().connect([this] {
    const auto repo = repos_.get_active_id().raw(),
               branch = branches_.get_active_id().raw();
    const bool address = default_url_.get_active();
    job(
        [this, repo, branch, address] {
          const auto data = client_.repository(repo);
          if (data.as_object().contains("permissions"))
            require(data.at("permissions").at("push").as_boolean(),
                    "Sua conta não pode enviar para este repositório.");
          client_.api("/repos/" + repo + "/git/ref/heads/" +
                      services::escape(branch));
          const auto owner = repo.substr(0, repo.find('/')),
                     name = repo.substr(repo.find('/') + 1);
          auto lower = [](std::string v) {
            for (auto &c : v)
              c = static_cast<char>(g_ascii_tolower(c));
            return v;
          };
          return O{{"repository", repo},
                   {"branch", branch},
                   {"use_default_url", address},
                   {"origin", "https://" + lower(owner) + ".github.io"},
                   {"base_path", lower(name) == lower(owner) + ".github.io"
                                     ? ""
                                     : "/" + name}};
        },
        [this](V v) {
          signal_selection.emit(v);
          status_.set_text("Destino escolhido. Salve e prepare o catálogo; "
                           "compare os arquivos antes de confirmar o envio.");
        });
  });
  status_.set_text(
      "Conecte ao GitHub para carregar os repositórios autorizados.");
  actions();
}
GitHubPanel::~GitHubPanel() {
  client_.cancel();
  completed_link_.disconnect();
  device_link_.disconnect();
  if (worker_.joinable())
    worker_.join();
}
void GitHubPanel::configure(const std::string &repo, const std::string &branch,
                            bool address) {
  if (configured_ && repo == current_repo_ && branch == current_branch_ &&
      address == requested_default_)
    return;
  require(!busy(),
          "Conclua ou cancele a conexão GitHub antes de trocar de Site.");
  current_repo_ = repo;
  current_branch_ = branch;
  configured_ = true;
  requested_default_ = address;
  destination_.set_text(repo.empty()
                            ? "Destino ainda não vinculado ao Site."
                            : "Destino salvo: " + repo + " · " + branch);
  default_url_.set_active(address);
}
void GitHubPanel::actions() {
  connect_.set_sensitive(!working_);
  reload_.set_sensitive(!working_);
  disconnect_.set_sensitive(!working_);
  install_.set_sensitive(!working_);
  repos_.set_sensitive(!working_);
  branches_.set_sensitive(!working_);
  default_url_.set_sensitive(!working_);
  cancel_.set_sensitive(working_);
  branches_reload_.set_sensitive(!working_ && !repos_.get_active_id().empty());
  select_.set_sensitive(!working_ && !repos_.get_active_id().empty() &&
                        !branches_.get_active_id().empty());
}
void GitHubPanel::job(std::function<V()> task, std::function<void(V)> done) {
  if (working_)
    return;
  if (worker_.joinable())
    worker_.join();
  working_ = true;
  done_ = std::move(done);
  status_.set_text("Conectando ao GitHub…");
  actions();
  worker_ = std::thread([this, task = std::move(task)] {
    client_.reset_cancellation();
    try {
      auto result = task();
      std::lock_guard lock(mutex_);
      result_ = std::move(result);
      error_.clear();
    } catch (const std::exception &e) {
      std::lock_guard lock(mutex_);
      result_.reset();
      error_ = e.what();
    }
    completion_.emit();
  });
}
void GitHubPanel::finished() {
  if (worker_.joinable())
    worker_.join();
  working_ = false;
  std::optional<V> result;
  std::string error;
  {
    std::lock_guard lock(mutex_);
    result = std::move(result_);
    error = error_;
  }
  auto done = std::move(done_);
  actions();
  try {
    if (result && done)
      done(std::move(*result));
    else
      status_.set_text(error);
  } catch (const std::exception &e) {
    status_.set_text(e.what());
  }
  actions();
}
void GitHubPanel::login() {
  code_.set_text("");
  job(
      [this] {
        client_.login([this](const V &v) {
          {
            std::lock_guard lock(mutex_);
            device_info_ = v;
          }
          device_.emit();
        });
        return client_.user();
      },
      [this](V v) {
        account_.set_text("Conta conectada: " + text(v, "login"));
        code_.set_text("");
        status_.set_text(
            "Conta conectada. Carregue os repositórios autorizados.");
      });
}
void GitHubPanel::repositories() {
  job(
      [this] {
        const auto user = client_.user();
        return O{{"user", user}, {"repositories", client_.repositories()}};
      },
      [this](V v) {
        account_.set_text("Conta conectada: " + text(v.at("user"), "login"));
        found_ = v.at("repositories").as_array();
        repos_.remove_all();
        for (const auto &repo : found_)
          repos_.append(text(repo, "full_name"), text(repo, "full_name"));
        repos_.set_active(0);
        if (!current_repo_.empty())
          repos_.set_active_id(current_repo_);
        status_.set_text(
            found_.empty()
                ? "Nenhum repositório autorizado. Use Autorizar repositórios e "
                  "carregue novamente."
                : "Escolha o repositório e a branch para este Site.");
      });
}
} // namespace inde::ui

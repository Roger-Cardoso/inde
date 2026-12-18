#include "page_layout.hpp"
#include "services_ui.hpp"
namespace inde::ui {
namespace json = persistence::json;
using services::A;
using services::O;
using services::text;
ServicesPanel::ServicesPanel(const std::filesystem::path &resources)
    : Gtk::Box(Gtk::Orientation::VERTICAL, 12),
      manager_(services::Configuration::load(resources)) {
  set_margin(12);
  intro_.set_text(
      manager_.demo()
          ? "DEMO LOCAL — autorização e infraestrutura Cloudflare fictícias; "
            "Worker e SQLite reais."
          : "Instale ou reconecte comentários usando sua conta Cloudflare. "
            "Cada computador recebe uma credencial própria.");
  for (auto *l : {&intro_, &site_label_, &status_, &review_}) {
    l->set_wrap(true);
    l->set_xalign(0);
  }
  append(intro_);
  append(site_label_);
  append(check_environment_);
  auth_row_.append(login_);
  auth_row_.append(accounts_reload_);
  auth_row_.append(logout_);
  auth_row_.append(cancel_);
  append(auth_row_);
  accounts_.set_name("services-account");
  accounts_.set_hexpand(true);
  append(accounts_);
  worker_name_.set_name("services-worker-name");
  worker_name_.set_placeholder_text(
      "Nome do novo serviço (ex.: inde-comments-meu-site)");
  worker_name_.set_hexpand(true);
  install_row_.append(worker_name_);
  install_row_.append(install_);
  append(install_row_);
  existing_.set_name("services-existing");
  existing_.set_hexpand(true);
  existing_row_.append(existing_);
  existing_row_.append(discover_);
  existing_row_.append(reconnect_);
  append(existing_row_);
  append(review_);
  confirmation_.append(confirm_);
  confirmation_.append(discard_);
  append(confirmation_);
  append(revoke_);
  append(status_);
  layout::wrap_toolbar(auth_row_,"native-services-access");
  layout::wrap_toolbar(existing_row_,"native-services-existing");
  layout::bound_choice(existing_,28);
  completion_link_ =
      completion_.connect(sigc::mem_fun(*this, &ServicesPanel::finished));
  browser_link_ = browser_.connect([this] {
    std::string url;
    {
      std::lock_guard lock(mutex_);
      url = browser_url_;
    }
    try {
      services::open_browser(url);
    } catch (const std::exception &e) {
      manager_.cancel();
      status_.set_text(e.what());
    }
  });
  login_.signal_clicked().connect(
      sigc::mem_fun(*this, &ServicesPanel::connect));
  check_environment_.signal_clicked().connect([this] {
    job([this] { return manager_.check_installation(); }, [this](V v) {
      std::string message = v.at("ready").as_boolean()
                                ? "Ambiente pronto para conectar serviços."
                                : "A instalação precisa de atenção:";
      for (const auto &check : v.at("checks").as_array())
        message += std::string("\n") + text(check, "message");
      status_.set_text(message);
    });
  });
  accounts_reload_.signal_clicked().connect([this] {
    job([this] { return manager_.accounts(); },
        [this](V v) {
          accounts_.remove_all();
          for (const auto &a : v.as_array())
            accounts_.append(text(a, "id"), text(a, "name"));
          accounts_.set_active(0);
          status_.set_text("Conta carregada. Prepare a instalação ou localize "
                           "um serviço existente.");
        });
  });
  cancel_.signal_clicked().connect([this] {
    manager_.cancel();
    status_.set_text("Cancelamento solicitado. As etapas concluídas serão "
                     "preservadas para retomada.");
  });
  logout_.signal_clicked().connect([this] {
    job(
        [this] {
          manager_.logout();
          return V{};
        },
        [this](V) {
          accounts_.remove_all();
          status_.set_text("Conta Cloudflare desconectada. A credencial de "
                           "moderação deste computador continua disponível.");
        });
  });
  discover_.signal_clicked().connect([this] {
    const auto account = accounts_.get_active_id().raw();
    job([this, account] { return manager_.discover(account, site_); },
        [this](V v) {
          found_ = v.as_array();
          existing_.remove_all();
          int i = 0;
          for (const auto &s : found_)
            existing_.append(std::to_string(i++),
                             text(s, "worker") +
                                 (s.at("needs_upgrade").as_boolean()
                                      ? " — requer atualização"
                                      : ""));
          existing_.set_active(0);
          status_.set_text(
              found_.empty()
                  ? "Nenhum serviço compatível com esta origem foi encontrado."
                  : "Confira o serviço e prepare a reconexão.");
        });
  });
  install_.signal_clicked().connect([this] { plan(false); });
  reconnect_.signal_clicked().connect([this] { plan(true); });
  confirm_.signal_clicked().connect([this] {
    if (!plan_)
      return;
    const auto p = *plan_;
    const auto hash = services::Manager::plan_hash(p);
    plan_.reset();
    job([this, p, hash] { return manager_.apply(p, hash); },
        [this](V connection) {
          api_ = text(connection, "api_url");
          review_.set_text(
              "Serviço instalado e conexão deste computador verificada.");
          status_.set_text("Conexão pronta para o Site. Gere e revise o "
                           "catálogo para publicar essa configuração.");
          signal_ready.emit(connection);
        });
  });
  discard_.signal_clicked().connect([this] {
    plan_.reset();
    review_.set_text("");
    status_.set_text("Plano cancelado; nenhuma etapa remota foi iniciada por "
                     "esta confirmação.");
    actions();
  });
  revoke_.signal_clicked().connect([this] {
    const auto c = manager_.connection(api_);
    if (c.is_null())
      return;
    plan_.reset();
    job(
        [this, c] {
          manager_.revoke(c);
          return V{};
        },
        [this](V) {
          status_.set_text("Acesso deste computador revogado. O serviço e as "
                           "outras instalações permanecem disponíveis.");
        });
  });
  status_.set_text("Escolha um Site com origem HTTPS para começar.");
  actions();
}
ServicesPanel::~ServicesPanel() {
  manager_.cancel();
  completion_link_.disconnect();
  browser_link_.disconnect();
  if (worker_.joinable())
    worker_.join();
}
void ServicesPanel::configure(const std::string &site, const std::string &api) {
  if (site == site_ && api == api_)
    return;
  services::require(
      !busy(),
      "Conclua ou cancele o trabalho nos serviços antes de trocar de Site.");
  site_ = site;
  api_ = api;
  found_.clear();
  existing_.remove_all();
  site_label_.set_text("Site: " + site +
                       (api.empty() ? "" : " · Serviço: " + api));
  actions();
}
void ServicesPanel::actions() {
  const bool idle = !working_ && !plan_;
  login_.set_sensitive(idle);
  check_environment_.set_sensitive(idle);
  logout_.set_sensitive(idle);
  accounts_reload_.set_sensitive(idle);
  accounts_.set_sensitive(idle);
  worker_name_.set_sensitive(idle);
  const bool chosen =
      idle && !accounts_.get_active_id().empty() && !site_.empty();
  install_.set_sensitive(chosen);
  discover_.set_sensitive(chosen);
  existing_.set_sensitive(idle);
  reconnect_.set_sensitive(chosen && !existing_.get_active_id().empty());
  confirm_.set_visible(plan_.has_value());
  discard_.set_visible(plan_.has_value());
  cancel_.set_sensitive(working_);
  revoke_.set_sensitive(idle && !api_.empty());
}
void ServicesPanel::job(std::function<V()> task, std::function<void(V)> done) {
  if (working_)
    return;
  if (worker_.joinable())
    worker_.join();
  working_ = true;
  done_ = std::move(done);
  status_.set_text("Conectando ao serviço…");
  actions();
  worker_ = std::thread([this, task = std::move(task)] {
    try {
      auto v = task();
      {
        std::lock_guard lock(mutex_);
        result_ = std::move(v);
        error_.clear();
      }
    } catch (const std::exception &e) {
      std::lock_guard lock(mutex_);
      result_.reset();
      error_ = e.what();
    }
    completion_.emit();
  });
}
void ServicesPanel::finished() {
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
  actions();
  try {
    if (result && done_)
      done_(std::move(*result));
    else
      status_.set_text(error);
  } catch (const std::exception &e) {
    status_.set_text(e.what());
  }
  done_ = {};
  actions();
}
void ServicesPanel::connect() {
  job(
      [this] {
        manager_.login([this](const std::string &url) {
          if (manager_.demo()) {
            const auto *p = g_getenv("INDE_SERVICES_DEMO_CONFIG");
            const auto d = services::read_json(p, true);
            services::http("POST", text(d, "demo_authorize"),
                           json::serialize(O{{"url", url}}, false));
          } else {
            std::lock_guard lock(mutex_);
            browser_url_ = url;
            browser_.emit();
          }
        });
        return manager_.accounts();
      },
      [this](V v) {
        accounts_.remove_all();
        for (const auto &a : v.as_array())
          accounts_.append(text(a, "id"), text(a, "name"));
        accounts_.set_active(0);
        status_.set_text("Conta conectada. Escolha instalar ou reconectar o "
                         "serviço deste Site.");
      });
}
void ServicesPanel::plan(bool existing) {
  const auto account = accounts_.get_active_id().raw();
  V selected;
  if (existing) {
    const auto i = existing_.get_active_row_number();
    if (i < 0 || static_cast<std::size_t>(i) >= found_.size())
      return;
    selected = found_[static_cast<std::size_t>(i)];
  }
  const auto name =
      existing ? text(selected, "worker") : worker_name_.get_text().raw();
  job([this, account, name,
       selected] { return manager_.prepare(account, site_, name, selected); },
      [this](V p) {
        plan_ = p;
        const auto kind = text(p, "kind");
        review_.set_text(
            "Conta: " + text(p, "account_id") + "\nSite: " +
            text(p, "site_origin") + "\nServiço: " + text(p, "worker") + "\n" +
            (kind == "install" ? "Criar banco, proteção Turnstile e Worker; "
                                 "cadastrar este computador."
             : kind == "upgrade" ? "Salvar backup privado, atualizar o serviço "
                                   "existente e cadastrar este computador."
                                 : "Cadastrar uma credencial nova neste "
                                   "computador, preservando as demais.") +
            "\nPlano: " + services::Manager::plan_hash(p).substr(0, 16));
        status_.set_text(
            "Confira o destino e confirme o plano para continuar.");
      });
}
} // namespace inde::ui

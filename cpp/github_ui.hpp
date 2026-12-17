#pragma once
#include "github_client.hpp"
#include <gtkmm.h>
#include <mutex>
#include <optional>
#include <thread>
namespace inde::ui {
class GitHubPanel final : public Gtk::Box {
public:
  explicit GitHubPanel(const std::filesystem::path &);
  ~GitHubPanel() override;
  void configure(const std::string &repo, const std::string &branch,
                 bool default_address);
  bool busy() const { return working_; }
  sigc::signal<void(const github::V &)> signal_selection;

private:
  using V = github::V;
  void job(std::function<V()>, std::function<void(V)>);
  void finished();
  void actions();
  void login();
  void repositories();
  github::Client client_;
  github::A found_;
  std::string current_repo_, current_branch_, error_;
  std::mutex mutex_;
  std::optional<V> result_, device_info_;
  std::function<void(V)> done_;
  std::thread worker_;
  bool working_{}, configured_{}, requested_default_{};
  Glib::Dispatcher completion_, device_;
  sigc::connection completed_link_, device_link_;
  Gtk::Label intro_, account_, destination_, code_, status_;
  Gtk::Box auth_{Gtk::Orientation::HORIZONTAL, 6},
      target_{Gtk::Orientation::HORIZONTAL, 6};
  Gtk::Button connect_{"Conectar ao GitHub"}, reload_{"Carregar repositórios"},
      disconnect_{"Desconectar este computador"}, cancel_{"Cancelar conexão"},
      install_{"Autorizar repositórios"}, branches_reload_{"Carregar branches"},
      select_{"Usar este destino no Site"};
  Gtk::ComboBoxText repos_, branches_;
  Gtk::CheckButton default_url_{"Usar o endereço padrão do GitHub Pages"};
};
} // namespace inde::ui

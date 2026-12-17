#pragma once
#include "service_manager.hpp"
#include <gtkmm.h>
#include <mutex>
#include <optional>
#include <thread>
namespace inde::ui {
class ServicesPanel final : public Gtk::Box {
public:
  explicit ServicesPanel(const std::filesystem::path &resources);
  ~ServicesPanel() override;
  void configure(const std::string &site, const std::string &api);
  bool busy() const { return working_ || plan_.has_value(); }
  sigc::signal<void(const services::V &)> signal_ready;

private:
  using V = services::V;
  void job(std::function<V()> task, std::function<void(V)> done);
  void finished();
  void actions();
  void plan(bool existing);
  void connect();
  services::Manager manager_;
  std::string site_, api_;
  services::A found_;
  std::optional<V> plan_;
  bool working_{};
  std::thread worker_;
  std::mutex mutex_;
  std::optional<V> result_;
  std::string error_, browser_url_;
  std::function<void(V)> done_;
  Glib::Dispatcher completion_, browser_;
  sigc::connection completion_link_, browser_link_;
  Gtk::Label intro_, site_label_, status_, review_;
  Gtk::Box auth_row_{Gtk::Orientation::HORIZONTAL, 6},
      install_row_{Gtk::Orientation::HORIZONTAL, 6},
      existing_row_{Gtk::Orientation::HORIZONTAL, 6},
      confirmation_{Gtk::Orientation::HORIZONTAL, 6};
  Gtk::Button login_{"Conectar à Cloudflare"},
      check_environment_{"Verificar ambiente"},
      logout_{"Desconectar Cloudflare"}, cancel_{"Cancelar operação"},
      accounts_reload_{"Carregar contas"},
      discover_{"Localizar serviço existente"}, install_{"Preparar instalação"},
      reconnect_{"Preparar reconexão"}, confirm_{"Confirmar plano"},
      discard_{"Cancelar plano"}, revoke_{"Revogar acesso deste computador"};
  Gtk::ComboBoxText accounts_, existing_;
  Gtk::Entry worker_name_;
};
} // namespace inde::ui

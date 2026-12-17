#pragma once
#include "comments_client.hpp"
#include <gtkmm.h>
#include <mutex>
#include <optional>
#include <set>
#include <thread>
namespace inde::ui {
class CommentsPanel final : public Gtk::Box {
public:
  CommentsPanel();
  ~CommentsPanel() override;
  void configure(const std::string &api, const std::string &site,
                 const std::filesystem::path &project,
                 const std::filesystem::path &credential = {});
  bool busy() const { return busy_ || bool(picker_) || bool(confirmation_); }

private:
  using V = comments::V;
  void execute(std::function<V()> task, std::function<void(V)> done);
  void finished();
  void actions();
  void connect_service();
  void refresh(bool more = false);
  void show_page(const V &, bool more);
  void select(const V &);
  void decide(const std::string &);
  void mark_spoiler();
  void remove();
  void choose(bool exporting);
  std::string api_, site_;
  std::filesystem::path project_;
  std::shared_ptr<comments::Client> client_;
  std::optional<V> selected_;
  V::Array items_;
  std::set<std::string> known_topics_;
  std::int64_t next_{};
  bool has_next_{}, busy_{};
  std::thread worker_;
  std::mutex mutex_;
  std::optional<V> result_;
  std::string error_;
  std::function<void(V)> completed_;
  std::function<void()> confirmation_;
  Glib::Dispatcher dispatcher_;
  sigc::connection dispatch_;
  Glib::RefPtr<Gtk::FileChooserNative> picker_;
  Gtk::Label endpoint_, status_, note_, confirmation_text_;
  Gtk::Box access_{Gtk::Orientation::HORIZONTAL, 6},
      filters_{Gtk::Orientation::HORIZONTAL, 6},
      decisions_{Gtk::Orientation::HORIZONTAL, 6},
      confirmation_buttons_{Gtk::Orientation::HORIZONTAL, 6};
  Gtk::Entry credential_, search_;
  Gtk::ComboBoxText status_filter_, topic_;
  Gtk::Button connect_{"Conectar moderação"},
      credential_file_{"Escolher credencial…"},
      refresh_{"Atualizar comentários"}, more_{"Mais comentários"},
      approve_{"Aprovar comentário"}, hide_{"Ocultar comentário"},
      pending_{"Voltar a pendente"}, spoiler_{"Alternar spoiler"},
      remove_{"Excluir comentário…"}, export_{"Exportar cópia privada…"},
      yes_{"Excluir comentário e respostas"}, no_{"Cancelar exclusão"};
  Gtk::Box rows_{Gtk::Orientation::VERTICAL, 4};
  Gtk::ScrolledWindow list_scroll_, detail_scroll_;
  Gtk::TextView detail_;
};
} // namespace inde::ui

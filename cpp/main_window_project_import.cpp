#include "inde/ui/main_window.hpp"
#include "project_file_open.hpp"
#include "project_file_task.hpp"
namespace inde::ui {
namespace fs = std::filesystem;
void MainWindow::choose_directory_import() {
  if (file_task_ || modal_host_.has_dialog() || !guard_comic_project_change()) return;
  auto chooser = Gtk::FileChooserNative::create(
      "Importar projeto antigo em pasta", *this, Gtk::FileChooser::Action::SELECT_FOLDER,
      "Escolher pasta", "Cancelar");
  chooser->set_modal(true);
  chooser->signal_response().connect([this, chooser](int response) {
    if (response == Gtk::ResponseType::ACCEPT && chooser->get_file())
      choose_import_destination(chooser->get_file()->get_path());
  });
  chooser->show();
}
void MainWindow::choose_import_destination(const fs::path &source) {
  if (file_task_ || modal_host_.has_dialog() || !guard_comic_project_change()) return;
  auto chooser = Gtk::FileChooserNative::create(
      "Salvar projeto importado", *this, Gtk::FileChooser::Action::SAVE,
      "Importar para arquivo novo", "Cancelar");
  chooser->set_modal(true);
  chooser->set_current_name(source.stem().string() + " — Importado.inde");
  chooser->set_current_folder(Gio::File::create_for_path(
      (project_file_ ? project_file_->file().parent_path() : source.parent_path()).string()));
  status_bar_.set_text("Escolha um arquivo novo para importar. A pasta de origem será preservada.");
  chooser->signal_response().connect([this, chooser, source](int response) {
    if (response != Gtk::ResponseType::ACCEPT || !chooser->get_file()) return;
    try {
      fs::path target = chooser->get_file()->get_path();
      if (target.extension() != ".inde") target += ".inde";
      import_project_directory(source, target);
    } catch (const std::exception &e) { show_error("Importar projeto antigo", e); }
  });
  chooser->show();
}
void MainWindow::import_project_directory(const fs::path &source, const fs::path &target) {
  if (file_task_ || modal_host_.has_dialog() || !guard_comic_project_change()) return;
  if (project_file_ && !file_barrier_ready_) {
    start_file_confirmation([this, source, target] { import_project_directory(source, target); });
    return;
  }
  auto candidate = std::make_shared<std::unique_ptr<project_file::FileSession>>();
  auto domain = std::make_shared<std::optional<application::PreparedProjectOpen>>();
  const auto root = project_file::FileSession::default_root();
  start_file_operation("Importando projeto antigo",
      [source, target, root, candidate, domain](auto &control) {
        project_file::import_directory_file(source, target, root, control);
        *candidate = project_file::FileSession::open(target, root,
                            project_file::RecoveryChoice::Ask, &control);
        domain->emplace(project_file::prepare_file_domain(**candidate, control));
        return (*candidate)->baseline().sequence;
      }, [this, target, candidate, domain](const auto &result) {
        if (result.error) {
          try { std::rethrow_exception(result.error); }
          catch (const std::exception &e) {
            show_error("Importação não concluída. A origem foi preservada; confira o destino: " + target.string(), e);
          }
        } else if (!result.cancelled) {
          adopt_project_file(std::move(*candidate), std::move(domain->value()));
          status_bar_.set_text("Projeto importado em arquivo único. A pasta original foi preservada.");
        }
      });
}
void MainWindow::show_file_recovery() {
  if (!project_file_ || file_task_ || modal_host_.has_dialog()) return;
  if (!file_barrier_ready_) {
    start_file_confirmation([this] { show_file_recovery(); });
    return;
  }
  auto areas = std::make_shared<std::vector<project_file::RecoveryArea>>();
  auto *session = project_file_.get();
  start_file_operation("Consultando áreas de recuperação",
      [session, areas](auto &control) {
        control.checkpoint(project_file::OperationPhase::Reading);
        *areas = session->recovery_areas(&control);
        return session->baseline().sequence;
      }, [this, areas](const auto &result) {
        if (result.error) {
          try { std::rethrow_exception(result.error); }
          catch (const std::exception &e) { show_error("Áreas de recuperação", e); }
          return;
        }
        if (result.cancelled || file_task_exit_) return;
        auto *dialog = new OverlayDialog("Áreas de recuperação", *this, true);
        dialog->set_secondary_text("Estas cópias permanecem preservadas. A consulta não apaga nem repara dados. "
          "Você pode importar uma área anterior para outro arquivo e conferir seu conteúdo.");
        auto *box = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 12);
        for (const auto &area : *areas) {
          auto *label = Gtk::make_managed<Gtk::Label>(
            std::string(area.current ? "Área atual" : area.registered ? "Área anterior preservada" : "Área sem registro validado") +
            " · " + std::to_string(area.files) + " arquivos · " + std::to_string(area.bytes) + " bytes\n" +
            area.path.string() + "\n" + area.note);
          label->set_xalign(0); label->set_wrap(true); label->set_selectable(true);
          label->set_max_width_chars(70);
          label->set_name("native-recovery-area-" + area.path.filename().string());
          box->append(*label);
          if (!area.current && area.regular) {
            auto *copy = Gtk::make_managed<Gtk::Button>("Importar esta recuperação…");
            copy->set_name("native-recovery-copy-" + area.path.filename().string());
            copy->signal_clicked().connect([this, dialog, path = area.path] {
              dialog->hide(); choose_import_destination(path);
              Glib::signal_idle().connect_once([dialog] { delete dialog; });
            });
            box->append(*copy);
          }
        }
        auto *scroll = Gtk::make_managed<Gtk::ScrolledWindow>();
        scroll->set_child(*box); scroll->set_min_content_height(280);
        scroll->set_policy(Gtk::PolicyType::NEVER, Gtk::PolicyType::AUTOMATIC);
        dialog->get_content_area()->append(*scroll);
        dialog->add_button("Fechar", Gtk::ResponseType::CLOSE);
        dialog->signal_response().connect([dialog](int) { dialog->hide(); });
        dialog->present();
      });
}
} // namespace inde::ui

#include "inde/ui/author_diagnostics.hpp"
#include "inde/ui/main_window.hpp"
#include "object_native_ui.hpp"
#include "project_file_session.hpp"
#include "project_file_task.hpp"
#include "project_file_metadata.hpp"
namespace inde::ui {
using Phase = project_file::OperationPhase;
namespace {
ObjectDocumentEditor *common_editor(Gtk::Widget &widget) {
  if (auto *editor = dynamic_cast<ObjectDocumentEditor *>(&widget);
      editor && editor->get_mapped())
    return editor;
  for (auto *child = widget.get_first_child(); child;
       child = child->get_next_sibling())
    if (auto *editor = common_editor(*child))
      return editor;
  return nullptr;
}
} // namespace
UiPreferences MainWindow::capture_context_preferences() {
  if (!service_.current() || restoring_context_)
    return {};
  UiPreferences values{{"workspace", std::string(workspace_name(workspace_shell_.current()))}};
  if (!pending_views_.contains("writing"))
    values.emplace("document", writing_workspace_.current_document_id());
  const auto data = file_task_&&file_navigation_snapshot_?file_navigation_snapshot_->at("context").as_string():serialize_view(capture_context());
  (void)parse_view_state(data);
  values.emplace("context-v1", data);
  append_navigation_preferences(values);
  return values;
}
void MainWindow::finish_file_metadata() {
  auto receipt = std::move(file_metadata_receipt_);
  if (!receipt)
    return;
  if (receipt->preferences_attempted && !receipt->preferences_saved)
    file_metadata_warning_ = "O contexto da interface não pôde ser salvo";
  if (receipt->project)
    service_.finish_save(*receipt->project);
}
void MainWindow::setup_file_confirmation() {
  file_task_panel_.set_spacing(12);
  file_task_status_.set_name("native-file-task-stage");
  file_task_status_.set_wrap(true);
  file_task_status_.set_focusable(true);
  file_task_panel_.append(file_task_spinner_);
  file_task_panel_.append(file_task_status_);
  file_task_panel_.append(file_task_cancel_);
  file_task_panel_.append(file_task_exit_button_);
  file_task_cancel_.signal_clicked().connect(
      [this] { cancel_file_confirmation(); });
  file_task_exit_button_.signal_clicked().connect([this] {
    file_task_exit_ = !file_task_exit_;
    file_task_exit_button_.set_label(file_task_exit_ ? "Continuar no editor"
                                                     : "Sair ao terminar");
  });
  auto keys = Gtk::EventControllerKey::create();
  keys->set_propagation_phase(Gtk::PropagationPhase::CAPTURE);
  keys->signal_key_pressed().connect(
      [this](guint key, guint, Gdk::ModifierType mods) {
        const auto mask =
            static_cast<unsigned>(mods) &
            (GDK_CONTROL_MASK | GDK_ALT_MASK | GDK_SHIFT_MASK | GDK_SUPER_MASK);
        if (file_task_ && mask == GDK_CONTROL_MASK &&
            (key == GDK_KEY_q || key == GDK_KEY_Q)) {
          queue_file_confirmation_exit();
          return true;
        }
        return false;
      },
      false);
  add_controller(keys);
}
void MainWindow::queue_file_confirmation_exit() {
  file_task_exit_ = true;
  file_task_exit_button_.set_label("Continuar no editor");
}
void MainWindow::cancel_file_confirmation() {
  if (file_task_ && file_task_->cancel()) {
    file_task_cancelled_ = true;
    file_task_exit_ = false;
    file_task_cancel_.set_sensitive(false);
    file_task_status_.grab_focus();
    file_task_exit_button_.set_label("Sair ao terminar");
    file_task_status_.set_text(
        "Cancelando a operação; o trabalho será preservado.");
  }
}
void MainWindow::present_file_confirmation() {
  if (!file_task_)
    return;
  file_task_token_ = modal_host_.present_dialog(
      file_task_title_,
      "A edição está pausada durante a conferência. O trabalho permanece na "
      "área de recuperação.",
      file_task_panel_, {}, [this](int) {
        file_task_token_ = 0;
        cancel_file_confirmation();
        file_task_retry_ = Glib::signal_idle().connect(sigc::track_obj(
            [this] {
              file_task_retry_.disconnect();
              present_file_confirmation();
              return false;
            },
            *this));
      });
}
void MainWindow::start_file_confirmation(std::function<void()> next,
                                         bool exiting) {
  if (!project_file_ || file_task_ || modal_host_.has_dialog())
    return;
  try {
    const bool paragraph_focus =
        get_focus() &&
        get_focus()->get_name().raw().starts_with("writing-paragraph-");
    auto focus = std::shared_ptr<GWeakRef>(new GWeakRef{}, [](GWeakRef *ref) {
      g_weak_ref_clear(ref);
      delete ref;
    });
    g_weak_ref_init(focus.get(),
                    get_focus() ? G_OBJECT(get_focus()->gobj()) : nullptr);
    const bool stamp = !exiting && !next;
    file_task_next_ = [this, focus, paragraph_focus, next = std::move(next)] {
      if (paragraph_focus) {
        // Use the editor's guarded focus path. Direct GTK focus can select a
        // containing object, rebuild the paragraph and lose the caret.
        if (auto *editor = common_editor(writing_workspace_))
          editor->focus_text(-1);
      } else if (auto *object = g_weak_ref_get(focus.get())) {
        auto *widget = GTK_WIDGET(object);
        if (gtk_widget_get_mapped(widget) && gtk_widget_is_sensitive(widget))
          gtk_widget_grab_focus(widget);
        g_object_unref(object);
      }
      if (file_barrier_ready_ && !file_task_exit_ && next)
        next();
    };
    auto *session = project_file_.get();
    launch_file_task(
        "Salvando projeto",
        [session](auto &control) {
          session->save("Confirmar trabalho no editor", &control);
          control.report(Phase::Finishing);
          session->finish();
          return session->baseline().sequence;
        },
        true, stamp, exiting);
  } catch (...) {
    stop_file_confirmation();
    file_confirmation_failed(std::current_exception(), false);
  }
}
void MainWindow::start_file_operation(
    const std::string &title, project_file::ConfirmationTask::Work work,
    std::function<void(const project_file::ConfirmationResult &)> done,
    bool prepare, bool stamp) {
  if (file_task_ || modal_host_.has_dialog())
    return;
  file_task_next_ = {};
  file_task_done_ = std::move(done);
  launch_file_task(title, std::move(work), prepare, stamp, false);
}
void MainWindow::launch_file_task(const std::string &title,
                                  project_file::ConfirmationTask::Work work,
                                  bool prepare, bool stamp, bool exiting) {
  try {
    file_task_title_ = title;
    file_task_exit_ = exiting;
    file_task_cancelled_ = false;
    file_task_cancel_.set_label(title == "Salvando projeto"
                                    ? "Cancelar salvamento"
                                    : "Cancelar operação");
    file_task_cancel_.set_sensitive(true);
    file_task_exit_button_.set_label(exiting ? "Continuar no editor"
                                             : "Sair ao terminar");
    file_task_status_.set_text(prepare ? "Preparando a escrita e a recuperação…"
                                       : "Preparando a operação…");
    file_native_started_ = false;
    file_finish_announced_ = false;
    file_stamp_native_ = stamp;
    file_metadata_warning_.clear();
    if (prepare) {
      file_prepared_work_ = std::move(work);
      file_preparation_ = std::make_shared<project_file::Preparation>();
      auto preparation = file_preparation_;
      work = [preparation](auto &control) { return preparation->run(control); };
    }
    file_navigation_snapshot_.reset();
    if(service_.current())try{file_navigation_snapshot_=navigation_snapshot();}catch(const std::exception &){}
    auto observer = file_task_observe_;
    file_task_ = std::make_shared<project_file::ConfirmationTask>(
        std::move(work),
        [observer, title](Phase, project_file::OperationControl &control) {
          if (observer)
            observer(title, control);
        });
    // Present the pause BEFORE waiting for writers; no nested GTK loop.
    file_task_spinner_.start();
    present_file_confirmation();
    root_.set_sensitive(false);
    file_task_poll_ = Glib::signal_timeout().connect(
        sigc::track_obj([this] { return poll_file_confirmation(); }, *this),
        20);
  } catch (...) {
    const auto error = std::current_exception();
    auto done = std::move(file_task_done_);
    stop_file_confirmation();
    project_file::ConfirmationResult result;
    result.error = error;
    if (done)
      done(result);
    else
      file_confirmation_failed(error, exiting && !prepare);
  }
}
void MainWindow::advance_file_preparation() {
  if (!file_preparation_)
    return;
  try {
    if (!file_native_started_) {
      file_native_started_ = true;
    }
    if (!writing_workspace_.poll_project_flush())
      return;
    auto recovery = writing_workspace_.prepare_project_recovery();
    auto comic = comic_workspace_.prepare_project_save();
    auto objects = writing_workspace_.prepare_project_objects();
    // Capture GTK values here; all preferences/manifest I/O runs in work.
    UiPreferences preferences;
    try {
      preferences = capture_context_preferences();
    } catch (const std::exception &error) {
      // Context is an auxiliary preference, never a reason to lose/block the
      // authoring save. Keep its prior value and report the warning on success.
      file_metadata_warning_ = "Contexto não salvo: " + author::diagnostic(error.what());
    }
    auto metadata = project_file::prepare_metadata(
        service_, service_.current() ? project_preference_group(service_.current()->manifest().project_id) : "",
        std::move(preferences), file_stamp_native_);
    file_metadata_receipt_ = metadata.receipt;
    auto work = std::move(file_prepared_work_);
    file_preparation_->provide(
        [metadata = std::move(metadata.work), recovery = std::move(recovery), comic = std::move(comic),
         objects = std::move(objects), work = std::move(work)](auto &control) {
          metadata(control);
          if (recovery)
            recovery(control);
          if (comic) {
            control.checkpoint(Phase::Comic);
            comic();
            control.check();
          }
          if (objects) {
            control.checkpoint(Phase::Objects);
            objects();
            control.check();
          }
          return work(control);
        });
  } catch (...) {
    file_preparation_->fail(std::current_exception());
  }
  file_preparation_.reset();
}
bool MainWindow::poll_file_confirmation() {
  if (!file_task_)
    return false;
  if (!file_task_->ready()) {
    if (!file_task_cancelled_)
      advance_file_preparation();
    const bool cancellable = file_task_->cancellable();
    const bool focus_status = !cancellable && file_task_cancel_.is_focus();
    file_task_cancel_.set_sensitive(cancellable);
    if (focus_status)
      file_task_status_.grab_focus();
    if (!file_task_cancelled_) {
      switch (file_task_->phase()) {
      case Phase::Preparing:
        file_task_status_.set_text(
            "Aguardando a escrita e seus pontos de recuperação…");
        break;
      case Phase::Objects:
        file_task_status_.set_text("Conferindo e confirmando os objetos…");
        break;
      case Phase::LoadingProject:
        file_task_status_.set_text("Carregando as informações do projeto…");
        break;
      case Phase::Comic:
        file_task_status_.set_text("Conferindo e confirmando o comic…");
        break;
      case Phase::Metadata:
        file_task_status_.set_text("Guardando o contexto e as informações do projeto…");
        break;
      case Phase::Recovery:
        file_task_status_.set_text("Conferindo a recuperação do texto…");
        break;
      case Phase::Reading:
        file_task_status_.set_text("Lendo o conteúdo do projeto…");
        break;
      case Phase::Checking:
        file_task_status_.set_text("Conferindo o conteúdo…");
        break;
      case Phase::Writing:
        file_task_status_.set_text("Preparando o conteúdo da operação…");
        break;
      case Phase::Committing:
        file_task_status_.set_text(
            "Confirmando no arquivo. Aguarde o resultado…");
        break;
      case Phase::Finishing:
        file_task_status_.set_text("Finalizando e conferindo a recuperação…");
        break;
      case Phase::Done:
        break;
      }
    }
    return true;
  }
  if (!file_finish_announced_) {
    // Leave a main-loop turn for GTK to paint the handoff. The task and pause
    // still own the session; exit requests remain queued and editing is
    // blocked.
    file_finish_announced_ = true;
    const bool cancelled_focus = file_task_cancel_.is_focus();
    file_task_cancel_.set_sensitive(false);
    if (cancelled_focus)
      file_task_status_.grab_focus();
    file_task_status_.set_text("Recebendo o resultado e atualizando a folha…");
    return true;
  }
  auto result = file_task_->result();
  bool preparation_failed =
      bool(result.error) && (file_task_->phase() == Phase::Preparing ||
                            file_task_->phase() == Phase::Metadata ||
                            file_task_->phase() == Phase::Recovery ||
                            file_task_->phase() == Phase::Comic ||
                            file_task_->phase() == Phase::Objects);
  try {
    finish_file_metadata();
  } catch (...) {
    if (!result.error)
      result.error = std::current_exception();
    result.cancelled = false;
    preparation_failed = true;
  }
  try {
    comic_workspace_.finish_project_save();
  } catch (...) {
    if (!result.error)
      result.error = std::current_exception();
    result.cancelled = false;
  }
  try {
    if (file_native_started_)
      writing_workspace_.finish_project_flush();
  } catch (...) {
    if (!result.error)
      result.error = std::current_exception();
    result.cancelled = false;
  }
  file_preparation_.reset();
  file_prepared_work_ = {};
  file_native_started_ = false;
  const auto exiting = file_task_exit_;
  if (result.error)
    file_task_exit_ = false;
  auto done = std::move(file_task_done_);
  auto next = std::move(file_task_next_);
  file_task_.reset();
  file_task_retry_.disconnect();
  file_task_spinner_.stop();
  root_.set_sensitive(true);
  modal_host_.dismiss_dialog(file_task_token_);
  file_task_token_ = 0;
  resume_navigation_after_file_task();
  if (done) {
    bool completed = false;
    try {
      done(result);
      completed = true;
    } catch (const std::exception &e) {
      show_error("Operação do arquivo", e);
    }
    if (completed && !result.error && !result.cancelled && exiting)
      close();
    else if (completed && !result.error && !result.cancelled && !file_metadata_warning_.empty())
      status_bar_.set_text(status_bar_.get_text() + " — " + file_metadata_warning_);
    else if (result.cancelled) {
      if (auto *editor = common_editor(writing_workspace_))
        editor->focus_text(-1);
      status_bar_.set_text(
          "Operação cancelada. O projeto anterior e as áreas de trabalho foram "
          "preservados; confirmações anteriores continuam salvas.");
    }
    return false;
  }
  if (result.cancelled) {
    if (next)
      next();
    status_bar_.set_text(
        "Salvamento cancelado; o trabalho permanece na área de recuperação.");
  } else if (result.error) {
    if (next)
      next();
    // Before native receipts are confirmed, an exit claiming preserved work
    // could discard a buffer that only exists in memory. Keep the editor open.
    file_confirmation_failed(result.error, exiting && !preparation_failed);
  } else {
    preserve_file_work_ = false;
    status_bar_.set_text("Arquivo único confirmado — estado " +
                         std::to_string(result.sequence) +
                         (file_metadata_warning_.empty() ? "" : " — " + file_metadata_warning_));
    if (exiting) {
      if (next)
        next();
      file_exit_ready_ = true;
      close();
      return false;
    }
    if (next) {
      file_barrier_ready_ = true;
      try {
        next();
      } catch (const std::exception &e) {
        show_error("Após o salvamento", e);
      }
      file_barrier_ready_ = false;
    }
  }
  return false;
}
void MainWindow::stop_file_confirmation() {
  file_task_poll_.disconnect();
  file_task_retry_.disconnect();
  if (file_task_) {
    file_task_->cancel();
    file_task_->wait();
    file_task_.reset();
  }
  file_preparation_.reset();
  file_prepared_work_ = {};
  file_native_started_ = false;
  try {
    finish_file_metadata();
  } catch (...) {
  }
  try {
    comic_workspace_.finish_project_save();
  } catch (...) {
  }
  try {
    writing_workspace_.finish_project_flush();
  } catch (...) {
  }
  file_task_next_ = {};
  file_task_done_ = {};
  if (file_task_token_) {
    modal_host_.dismiss_dialog(file_task_token_);
    file_task_token_ = 0;
  }
  root_.set_sensitive(true);
  resume_navigation_after_file_task();
}
void MainWindow::file_confirmation_failed(std::exception_ptr error,
                                          bool exiting) {
  try {
    std::rethrow_exception(error);
  } catch (const std::exception &e) {
    if (!exiting) {
      show_error("Não foi possível confirmar o arquivo", e);
      return;
    }
    auto *d =
        new OverlayDialog("Gravação do arquivo não confirmada", *this, true);
    d->set_secondary_text(
        author::diagnostic(e.what()) +
        "\nO trabalho permanece em: " + project_file_->working().string() +
        "\nVocê pode voltar e tentar novamente ou encerrar mantendo essa área "
        "para a recuperação na próxima abertura.");
    d->add_button("Voltar ao editor", Gtk::ResponseType::CANCEL);
    d->add_button("Encerrar preservando o trabalho", Gtk::ResponseType::YES);
    d->signal_response().connect([this, d](int r) {
      d->hide();
      if (r == Gtk::ResponseType::YES) {
        preserve_file_work_ = true;
        close();
      }
    });
    d->present();
  }
}
} // namespace inde::ui

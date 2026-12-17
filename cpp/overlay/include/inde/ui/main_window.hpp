#include "focused_navigation.hpp"
#pragma once

#include "inde/application/project_service.hpp"
#include "inde/application/proofreading_service.hpp"
#include "inde/persistence/dictionary_store.hpp"
#include "inde/persistence/enchant_spelling_provider.hpp"
#include "inde/ui/cartography_workspace.hpp"
#include "inde/ui/editorial_structure_workspace.hpp"
#include "inde/ui/editorial_workspace.hpp"
#include "inde/ui/graphs_workspace.hpp"
#include "inde/ui/overlay_dialog.hpp"
#include "inde/ui/planning_workspace.hpp"
#include "inde/ui/proofreading_controller.hpp"
#include "inde/ui/workspace_shell.hpp"
#include "inde/ui/writing_workspace.hpp"
#include "inde/ui/review_workspace.hpp"
#include "inde/ui/keyboard_commands.hpp"

#include <gtkmm.h>
#include "publication_service.hpp"
namespace inde::project_file { class FileSession; class ConfirmationTask; class OperationControl; class Preparation; enum class RecoveryChoice; struct ConfirmationResult; struct Revision; struct MetadataReceipt; }
#include "comic_ui.hpp"
#include <optional>

namespace inde::ui {

class PublicationPage;
class MainWindow final : public Gtk::ApplicationWindow {
public:
  explicit MainWindow(
      std::optional<std::filesystem::path> initial_project = std::nullopt);
  ~MainWindow() override;
  void navigate_removal_use(const project::OperationPreview &, const project::RemovalUse &, std::function<void()> completed);

private:
  friend struct ComicWorkspaceProbe;
  friend struct ProjectFileTaskProbe;
  bool on_close_request() override;
  void setup_focused_navigation();
  void open_navigation();
  void close_navigation();
  void navigation_choose(const std::string &);
  void navigation_return();
  void apply_focused_pages();
  bool before_workspace_change(WorkspaceId);
  void load_navigation_memory();
  void append_navigation_preferences(std::map<std::string,std::string> &);
  std::string navigation_route() const;
  ViewState navigation_snapshot();
  void restore_navigation_snapshot(const ViewState &);
  FocusedNavigation navigation_menu_;
  std::uint64_t navigation_token_{};
  std::optional<ViewState> navigation_origin_,navigation_open_origin_,file_navigation_snapshot_;
  void resume_navigation_after_file_task();
  std::map<std::string,ViewState> navigation_memory_;
  std::string navigation_project_,navigation_destination_;
  bool navigation_restore_{};
  Glib::RefPtr<Gtk::EventControllerKey> navigation_keys_;
  GWeakRef navigation_focus_{};
  Glib::RefPtr<Gtk::TextBuffer> navigation_buffer_;
  int navigation_cursor_{},navigation_bound_{};
  Gtk::Label *navigation_hint_{};
  bool navigation_hint_delivered_{};
  void build_ui();
  void show_publication();
  void show_objects();
  bool guard_comic_project_change();
  void present_publication();
  void refresh_recents();
  void update_project_view();
  void create_project();
  void open_project();
  void choose_project_file(bool create);
  void open_project_file_at(const std::filesystem::path &, project_file::RecoveryChoice);
  void flush_project_file();
  void create_project_file_at(const std::filesystem::path &);
  void copy_project_file_to(const std::filesystem::path &, bool);
  void adopt_project_file(std::unique_ptr<project_file::FileSession>, application::PreparedProjectOpen &&);
  void rebind_project_file(application::PreparedProjectOpen &&);
  void project_file_open_failed(const std::filesystem::path &, std::exception_ptr);
  void present_file_history(std::vector<project_file::Revision>);
  void start_file_operation(const std::string &,
      std::function<std::int64_t(project_file::OperationControl &)>,
      std::function<void(const project_file::ConfirmationResult &)>, bool = false, bool = false);
  void choose_directory_import();
  void choose_import_destination(const std::filesystem::path &);
  void import_project_directory(const std::filesystem::path &, const std::filesystem::path &);
  void show_file_recovery();
  bool finish_project_file_close();
  void copy_project_file();
  void show_file_history();
  void setup_file_confirmation();
  void start_file_confirmation(std::function<void()> = {}, bool = false);
  void present_file_confirmation();
  void launch_file_task(const std::string &, std::function<std::int64_t(project_file::OperationControl &)>, bool, bool, bool);
  void advance_file_preparation();
  void cancel_file_confirmation();
  void queue_file_confirmation_exit();
  bool poll_file_confirmation();
  void stop_file_confirmation();
  std::map<std::string, std::string> capture_context_preferences();
  void finish_file_metadata();
  void file_confirmation_failed(std::exception_ptr, bool);
  void open_project_at(const std::filesystem::path &path);
  void save_project();
  void save_project_as();
  void close_project();
  void toggle_sidebar();
  void toggle_inspector();
  void refresh_workspace(WorkspaceId workspace);
  void show_workspace(WorkspaceId workspace);
  void setup_actions();
  void setup_menus();
  void setup_keyboard();
  void show_dictionaries();
  void show_about();
  void show_error(const Glib::ustring &title, const std::exception &error);
  void set_focus_mode(bool focused);
  void remember_context();
  [[nodiscard]] ViewState capture_context();
  void restore_context(const ViewState &);
  void manage_workspaces();
  void show_project_operations();
  void return_to_removal();
  struct RemovalReturn {
    ViewState context;
    project::OperationPreview preview;
    std::function<void()> completed;
  };
  std::vector<RemovalReturn> removal_returns_;
  Gtk::Button removal_return_{"Voltar à exclusão"};
  std::optional<ViewState> builder_return_context_;
  Gtk::Button builder_return_{"Voltar ao planejamento"};
  void update_builder_return();
  void restore_pending_view(WorkspaceId);
  bool restoring_context_{};
  std::string restored_project_id_;
  std::string context_warning_;
  std::map<std::string, ViewState> pending_views_;
  sigc::connection context_save_;

  sigc::connection maximize_idle_;
  application::ProjectService service_;
  std::unique_ptr<project_file::FileSession> project_file_;
  bool preserve_file_work_{};
  std::shared_ptr<project_file::ConfirmationTask> file_task_;
  std::function<void(const std::string &, project_file::OperationControl &)> file_task_observe_;
  std::function<void()> file_task_next_;
  std::function<void(const project_file::ConfirmationResult &)> file_task_done_;
  std::shared_ptr<project_file::Preparation> file_preparation_;
  std::shared_ptr<project_file::MetadataReceipt> file_metadata_receipt_;
  std::string file_metadata_warning_;
  std::function<std::int64_t(project_file::OperationControl &)> file_prepared_work_;
  bool file_native_started_{}, file_stamp_native_{}, file_finish_announced_{};
  std::string file_task_title_{"Salvando projeto"};
  sigc::connection file_task_poll_, file_task_retry_;
  std::uint64_t file_task_token_{};
  bool file_task_exit_{}, file_task_cancelled_{}, file_barrier_ready_{}, file_exit_ready_{};
  Gtk::Box file_task_panel_{Gtk::Orientation::VERTICAL};
  Gtk::Spinner file_task_spinner_;
  Gtk::Label file_task_status_;
  Gtk::Button file_task_cancel_{"Cancelar salvamento"};
  Gtk::Button file_task_exit_button_{"Sair após salvar"};
  publication::Service publication_service_{service_};
  ComicWorkspace comic_workspace_{publication_service_};
  std::unique_ptr<PublicationPage> publication_page_;
  std::uint64_t publication_token_{};
  sigc::connection publication_retry_;
  Gtk::Button publication_button_{"Publicação"};
  persistence::JsonDictionaryStore dictionary_store_;
  persistence::EnchantSpellingProvider spelling_provider_;
  application::ProofreadingService proofreading_service_;
  ProofreadingController proofreading_controller_;
  ModalOverlayHost modal_host_;
  Gtk::Box root_{Gtk::Orientation::VERTICAL};
  Gtk::HeaderBar header_;
  Gtk::Box header_heading_{Gtk::Orientation::VERTICAL};
  Gtk::Label header_title_{"INDE"};
  Gtk::Label header_subtitle_{"Ambiente de desenvolvimento narrativo"};
  Gtk::PopoverMenuBar menu_bar_;
  Gtk::MenuButton application_menu_;
  Gtk::MenuButton appearance_menu_;
  Gtk::Button commands_button_{"Comandos"};
  Gtk::ToggleButton focus_button_{"Foco"};
  bool focused_{};
  Gtk::Button sidebar_toggle_{"Filtros"};
  Gtk::Button inspector_toggle_{"Painel lateral"};
  Gtk::Button new_button_{"Novo"};
  Gtk::Button open_button_{"Abrir"};
  Gtk::Button save_button_{"Salvar"};
  Gtk::Button save_as_button_{"Salvar cópia"};
  Gtk::Button close_button_{"Fechar"};
  Gtk::Stack stack_;
  Gtk::Box welcome_{Gtk::Orientation::VERTICAL, 12};
  Gtk::Label welcome_title_{"INDE"};
  Gtk::Label welcome_subtitle_{"Integrated Narrative Development Environment"};
  Gtk::Label recent_title_{"Projetos recentes"};
  Gtk::ListBox recent_list_;
  Gtk::Box project_view_{Gtk::Orientation::VERTICAL, 12};
  WorkspaceShell workspace_shell_;
  PlanningWorkspace planning_workspace_{service_};
  // CatalogWorkspace is kept in editorial_workspace.hpp for compatibility
  // with the existing implementation; it is exposed as its own workspace.
  EditorialWorkspace catalog_workspace_{service_};
  WritingWorkspace writing_workspace_{service_};
  ReviewWorkspace review_workspace_{service_};
  GraphsWorkspace graphs_workspace_{service_};
  CartographyWorkspace cartography_workspace_{service_};
  EditorialStructureWorkspace editorial_workspace_{service_};
  Gtk::Label status_bar_{"Pronto"};
  std::unique_ptr<OverlayDialog> operations_dialog_;
  std::unique_ptr<KeyboardCommands> keyboard_;
};

} // namespace inde::ui

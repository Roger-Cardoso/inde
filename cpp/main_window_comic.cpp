#include "inde/ui/main_window.hpp"
#include "publication_ui.hpp"
#include "cartography/workspace_integration.hpp"
namespace inde::ui {
bool MainWindow::guard_comic_project_change() {
  if(file_task_)return false;
  if(!planning_workspace_.temporal_library_.navigation_ready()){status_bar_.set_text("Salve ou feche o formulário de Tempo antes de trocar ou fechar o Projeto.");return false;}
  if(!cartography_navigation_ready(cartography_workspace_)){status_bar_.set_text("Aplique ou cancele a edição do mapa antes de fechar ou trocar o Projeto.");return false;}
  if(stack_.get_visible_child_name()=="publication" && publication_page_ && !publication_page_->can_leave())return false;
  if (!planning_workspace_.projection_ready()) {
    show_workspace(WorkspaceId::Planning);
    status_bar_.set_text("Salve ou descarte as alterações da Projeção narrativa antes de fechar ou trocar o Projeto.");
    return false;
  }
  if(project_file_ && comic_workspace_.ready_for_project_save())return true;
  if (comic_workspace_.can_leave())
    return true;
  if (service_.current())
    show_workspace(WorkspaceId::Comic);
  status_bar_.set_text("Conclua a operação ou salve/descarte as alterações em "
                       "Comic antes de fechar ou trocar o Projeto.");
  return false;
}
} // namespace inde::ui

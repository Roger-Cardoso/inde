#include "inde/ui/main_window.hpp"
#include "publication_ui.hpp"
namespace inde::ui {
void MainWindow::show_publication(){
  if(!service_.current()||modal_host_.has_dialog())return;
  if(!writing_workspace_.publication_ready()){
    status_bar_.set_text("Aguarde o salvamento do Documento ou use Salvar antes de abrir Publicação. Nenhum salvamento foi solicitado pelo painel.");return;
  }
  try{
    if(!publication_page_)publication_page_=std::make_unique<PublicationPage>(publication_service_);
    if(!publication_page_->can_leave())return;
    publication_page_->refresh();
    status_bar_.set_text("Publicação web");
    present_publication();
  }catch(const std::exception &error){show_error("Publicação web",error);}
}
void MainWindow::present_publication(){
  if(!publication_page_||modal_host_.has_dialog())return;
  if(!publication_page_->get_parent())stack_.add(*publication_page_,"publication");
  publication_page_->show_page(publication_page_->page());
  stack_.set_visible_child("publication");
  apply_focused_pages();
}
}

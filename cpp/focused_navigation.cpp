#include "focused_navigation.hpp"
namespace inde::ui {
FocusedNavigation::FocusedNavigation():Gtk::Box(Gtk::Orientation::VERTICAL,14) {
  set_name("native-navigation-menu");set_margin(12);set_size_request(510,-1);
  heading_.set_name("native-navigation-heading");location_.set_name("native-navigation-location");
  location_.set_xalign(0);location_.add_css_class("dim-label");append(location_);
  heading_.set_xalign(0);heading_.add_css_class("title-2");append(heading_);
  // Keep the way back before the scrollable list, including with large fonts.
  resume_.set_name("native-navigation-resume");resume_.signal_clicked().connect([this]{if(activate)activate("resume");});append(resume_);
  choices_.set_column_homogeneous(true);choices_.set_column_spacing(10);choices_.set_row_spacing(8);append(choices_);
  instruments_button_.set_name("native-navigation-instruments");instruments_button_.signal_clicked().connect([this]{show("instruments");});append(instruments_button_);
  hint_.set_text("Números escolhem · Esc volta · F2 ou clique da roda fecha");hint_.set_xalign(0);hint_.set_wrap(true);hint_.add_css_class("dim-label");append(hint_);
}
std::vector<FocusedNavigation::Entry> FocusedNavigation::entries(const std::string &id) const {
  if(id.empty())return {{"catalog","Obras","Obras e universos/conjuntos"},{"planning","Planejar","História, relações, tempo e espaço",true},{"create","Criar","Biblioteca, Escrita e Comic",true},{"review","Revisar","Textos, comentários e pendências"},{"editorial","Manuscrito","Organização editorial"},{"publication","Publicar","Site, edições e publicação",true},{"project","Projeto","Arquivo e recuperação",true},{"inde","INDE","Preferências e ajuda",true}};
  if(id=="planning")return {{"planning/narrative","Plano narrativo",""},{"planning/explorer","Personagens e mundo",""},{"planning/relations","Relações",""},{"time","Tempo","",true},{"cartography","Mapas",""},{"growth","Dinâmica de atributos",""}};
  if(id=="time")return {{"planning/time","Tempo da história","Linhas e acontecimentos"},{"planning/temporal-library","Calendários, relógios e datas",""},{"graphs","Cronologia","Consulta e projeções"}};
  if(id=="create")return {{"writing/library","Biblioteca","Textos do projeto"},{"writing/editor","Escrita","Retomar o documento"},{"comic","Comic",""}};
  if(id=="publication")return {{"publication/0","Site",""},{"publication/1","Edição e fontes",""},{"publication/2","Catálogo do site",""},{"publication/3","Comentários",""},{"publication/4","Serviços",""},{"publication/5","GitHub",""}};
  if(id=="project")return {{"action/new-project","Novo projeto",""},{"action/open-project","Abrir projeto…",""},{"action/save-project","Salvar",""},{"action/save-project-as","Salvar uma cópia…",""},{"action/project-file-recovery","Recuperação…",""},{"action/project-file-history","Estados do arquivo…",""},{"action/project-operations","Histórico de alterações…",""},{"action/close-project","Fechar projeto",""}};
  if(id=="inde")return {{"action/manage-dictionaries","Dicionários…",""},{"appearance","Aparência","",true},{"action/keyboard-help","Teclado e comandos…",""},{"settings","Configurações","",true},{"action/author-vocabulary","Preferências…","Vocabulário da interface"},{"help","Ajuda","F2 e continuidade"},{"action/about","Informações do programa",""},{"action/quit","Sair do INDE",""}};
  if(id=="settings")return {{"action/saved-workspaces","Espaços de trabalho…",""},{"prediction-settings","Previsões da escrita…","Motor local e vocabulário"}};
  if(id=="appearance")return {{"action/theme-light","Tema claro",""},{"action/theme-dark","Tema escuro",""},{"action/theme-system","Acompanhar o sistema",""}};
  if(id=="instruments")return instruments_;
  if(id=="document")return {{"tools/organization","Organização do documento…",""},{"tools/export","Exportar documento…",""},{"tools/recovery","Recuperação de escrita…",""},{"tools/placement","Abrir unidade editorial",""},{"tools/delete","Excluir documento…",""}};
  return {};
}
void FocusedNavigation::reset(const std::string &project,const std::string &origin,bool resume,const std::vector<Entry> &instruments) {
  location_.set_text(project);can_resume_=resume;instruments_=instruments;
  resume_.set_label("0 · Retomar "+origin);resume_.set_visible(resume);instruments_button_.set_visible(!instruments.empty());show("");
}
void FocusedNavigation::show(const std::string &id) {
  branch_=id;while(auto *child=choices_.get_first_child())choices_.remove(*child);buttons_.clear();
  heading_.set_text(id.empty()?"Onde você quer trabalhar?":id=="planning"?"Planejar":id=="create"?"Criar":id=="publication"?"Publicar":id=="project"?"Projeto":id=="inde"?"INDE":id=="time"?"Tempo":id=="instruments"?"Instrumentos desta página":id=="document"?"Arquivo do documento":id=="settings"?"Configurações":"Aparência");
  const auto values=entries(id);
  for(std::size_t i=0;i<values.size();++i){const auto entry=values[i];auto *button=Gtk::make_managed<Gtk::Button>();
    button->set_name("native-navigation-choice-"+std::to_string(i+1));button->set_hexpand(true);
    auto *box=Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL,3);box->set_margin(8);
    auto *name=Gtk::make_managed<Gtk::Label>(std::to_string(i+1)+" · "+entry.label+(entry.branch?"  ›":""));name->set_xalign(0);name->set_wrap(true);box->append(*name);
    if(!entry.detail.empty()){auto *detail=Gtk::make_managed<Gtk::Label>(entry.detail);detail->set_xalign(0);detail->set_wrap(true);detail->add_css_class("dim-label");box->append(*detail);}
    button->set_child(*box);button->signal_clicked().connect([this,entry]{if(entry.branch)Glib::signal_idle().connect_once(sigc::track_obj([this,entry]{show(entry.id);},*this));else if(activate)activate(entry.id);});
    choices_.attach(*button,static_cast<int>(i%2),static_cast<int>(i/2));buttons_.push_back(button);
  }
  if(!buttons_.empty())buttons_.front()->grab_focus();
}
bool FocusedNavigation::key(guint key,Gdk::ModifierType modifiers) {
  if((static_cast<unsigned>(modifiers)&(GDK_CONTROL_MASK|GDK_ALT_MASK|GDK_SUPER_MASK))!=0)return false;
  if(key==GDK_KEY_Escape){if(branch_.empty()){if(dismiss)dismiss();}else show(branch_=="time"?"planning":(branch_=="appearance"||branch_=="settings")?"inde":branch_=="document"?"instruments":"");return true;}
  if(key==GDK_KEY_0 || key==GDK_KEY_KP_0){if(can_resume_&&activate)activate("resume");return true;}
  if(key==GDK_KEY_i || key==GDK_KEY_I){if(!instruments_.empty())show("instruments");return true;}
  int i=key>=GDK_KEY_1&&key<=GDK_KEY_8?static_cast<int>(key-GDK_KEY_1):key>=GDK_KEY_KP_1&&key<=GDK_KEY_KP_8?static_cast<int>(key-GDK_KEY_KP_1):-1;
  if(i>=0){const auto values=entries(branch_);if(static_cast<std::size_t>(i)<values.size()) {
    const auto entry=values[static_cast<std::size_t>(i)];
    if(entry.branch){branch_=entry.id;Glib::signal_idle().connect_once(sigc::track_obj([this,id=entry.id]{if(branch_==id)show(id);},*this));}
    else if(activate)activate(entry.id);
  }return true;}
  return false;
}
} // namespace inde::ui

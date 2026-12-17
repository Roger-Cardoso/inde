#include "region_authoring_ui.hpp"
#include "inde/ui/accessibility.hpp"
#include "inde/ui/overlay_dialog.hpp"
#include "inde/project/manifest.hpp"
#include <algorithm>
#include <fstream>

namespace inde::ui {
namespace {
void field(Gtk::Box &box,const char *name,Gtk::Widget &input) {
  auto *label=Gtk::make_managed<Gtk::Label>(name);
  label->set_xalign(0); box.append(*label); box.append(input);
  set_accessible_label(input,name);
}
void wrap(Gtk::Label &label) {
  label.set_wrap(true); label.set_xalign(0); label.set_max_width_chars(70);
}
void failure(Gtk::Window &owner,const std::string &message) {
  auto *dialog=new OverlayDialog(owner,message,false,Gtk::MessageType::ERROR,Gtk::ButtonsType::OK);
  dialog->show();
}
struct Guard {
  std::filesystem::path path;
  std::string id;
  explicit Guard(application::ProjectService &s) {
    if (!s.current()) throw std::runtime_error("Abra um Projeto antes de trabalhar a região.");
    path=s.current()->path(); id=s.current()->manifest().project_id;
  }
  void check(application::ProjectService &s) const {
    if (!s.current() || s.current()->path()!=path || s.current()->manifest().project_id!=id)
      throw std::runtime_error("O Projeto mudou. Reabra a preparação da região.");
  }
};
struct RegionForm:Gtk::Box {
  RegionForm():Gtk::Box(Gtk::Orientation::VERTICAL,8) {
    name.set_max_length(180);name.set_name("region-name");field(*this,"Nome da região",name);
    wrap(info); wrap(error); append(info);
    detach.set_label("Importar os nomes e a geometria sem vincular às entidades do outro Projeto");
    append(detach); append(error);
  }
  Gtk::Entry name;
  Gtk::Label info,error;
  Gtk::CheckButton detach;
};
auto filter() {
  auto f=Gtk::FileFilter::create(); f->set_name("Região do INDE (*.inde-regiao)");
  f->add_pattern("*.inde-regiao"); return f;
}
void return_focus(Gtk::Widget &button) {
  Glib::signal_idle().connect_once(sigc::track_object([&button]{
    if (button.get_mapped() && button.get_sensitive()) button.grab_focus();
  },button));
}
}

void confirm_region(Gtk::Window &owner,application::ProjectService &service,
                    carto::RegionPackage p,RegionAccept accept,const std::string &title) {
  const Guard guard(service);
  auto dialog=std::make_unique<OverlayDialog>(title,owner);
  auto *form=Gtk::make_managed<RegionForm>();
  form->name.set_text(p.region.name);
  form->info.set_text(carto::package_summary(p)+
      "\nA confirmação cria uma região independente neste Projeto. A referência acompanha o recorte; o acervo e o Projeto de origem são preservados.");
  const auto links=carto::narrative_links(p);
  form->detach.set_visible(links>0);
  dialog->get_content_area()->append(*form);
  dialog->add_button("Cancelar",Gtk::ResponseType::CANCEL);
  dialog->add_button("Criar região no Projeto",Gtk::ResponseType::ACCEPT);
  dialog->signal_response().connect(sigc::track_object(
    [form,current=dialog.get(),guard,&service,p=std::move(p),accept=std::move(accept),links](int response) mutable {
      if (response!=Gtk::ResponseType::ACCEPT) return;
      try {
        guard.check(service);
        if (links && !form->detach.get_active())
          throw std::runtime_error("Confirme como tratar os vínculos de origem. Nenhuma entidade narrativa será copiada ou ligada automaticamente.");
        p.region.name=form->name.get_text();
        accept(p,links>0);
      } catch (const std::exception &e) {form->error.set_text(e.what());current->keep_open_on_response();}
    },*form));
  dialog.release()->show();
}

void show_new_region(Gtk::Window &owner,application::ProjectService &service,RegionAccept accept) {
  const Guard guard(service);
  auto dialog=std::make_unique<OverlayDialog>("Nova região autoral",owner);
  auto *form=Gtk::make_managed<RegionForm>();
  form->detach.set_visible(false);
  auto *width=Gtk::make_managed<Gtk::SpinButton>();
  auto *height=Gtk::make_managed<Gtk::SpinButton>();
  for (auto *s:{width,height}) {s->set_range(1,2000);s->set_digits(3);s->set_increments(1,10);}
  width->set_value(120);height->set_value(84);
  width->set_name("region-new-width");height->set_name("region-new-height");
  field(*form,"Largura (km)",*width); field(*form,"Altura (km)",*height);
  form->info.set_text("Crie um referencial local vazio. Depois use Novo elemento para desenhar lugares, rios, caminhos e áreas. Nenhum personagem ou lugar narrativo é criado automaticamente.");
  dialog->get_content_area()->append(*form);
  dialog->add_button("Cancelar",Gtk::ResponseType::CANCEL);
  dialog->add_button("Criar região",Gtk::ResponseType::ACCEPT);
  dialog->signal_response().connect(sigc::track_object(
    [form,width,height,current=dialog.get(),guard,&service,accept=std::move(accept)](int response) {
      if (response!=Gtk::ResponseType::ACCEPT) return;
      try {
        guard.check(service);
        carto::RegionPackage p;
        p.region.id=project::new_uuid();p.region.name=form->name.get_text();
        p.region.width_m=width->get_value()*1000;p.region.height_m=height->get_value()*1000;
        p.region.source="Região autoral local; coordenadas em metros, sem origem no atlas.";
        p.zoom=std::clamp(35000000./std::max(p.region.width_m,p.region.height_m),.5,16384.);
        accept(p,false);
      } catch (const std::exception &e) {form->error.set_text(e.what());current->keep_open_on_response();}
    },*form));
  dialog.release()->show();
}

void choose_region_import(Gtk::Window &owner,Gtk::Widget &button,
                          application::ProjectService &service,RegionAccept accept) {
  const Guard guard(service);
  auto picker=Gtk::FileChooserNative::create("Trazer região para este Projeto",owner,
    Gtk::FileChooser::Action::OPEN,"Preparar região","Cancelar");
  picker->set_modal(true);picker->add_filter(filter());
  auto lifetime=std::make_shared<Glib::RefPtr<Gtk::FileChooserNative>>(picker);
  picker->signal_response().connect(sigc::track_object(
    [lifetime,&owner,&button,&service,guard,accept=std::move(accept)](int response) {
      const auto picker=std::exchange(*lifetime,{});
      return_focus(button);
      if (response!=Gtk::ResponseType::ACCEPT) return;
      try {
        guard.check(service);
        const auto file=picker->get_file();
        if (!file || !file->is_native()) throw std::runtime_error("Escolha um pacote local de região.");
        const std::filesystem::path path=file->get_path();
        if (!std::filesystem::is_regular_file(path) || std::filesystem::file_size(path)>32*1024*1024)
          throw std::runtime_error("Pacote ausente ou maior que 32 MiB.");
        std::ifstream stream(path,std::ios::binary);
        std::string bytes;char buffer[8192];
        while (stream.read(buffer,sizeof(buffer)) || stream.gcount()) {
          const auto count=static_cast<std::size_t>(stream.gcount());
          if (bytes.size()+count>32*1024*1024) throw std::runtime_error("Pacote excede 32 MiB.");
          bytes.append(buffer,count);
        }
        if (stream.bad()) throw std::runtime_error("Falha ao ler o pacote.");
        auto p=carto::decode_package(bytes);
        Glib::signal_idle().connect_once(sigc::track_object(
          [&owner,&service,guard,p=std::move(p),accept]() mutable {
            try {guard.check(service);confirm_region(owner,service,std::move(p),accept,"Importar região");}
            catch (const std::exception &e) {failure(owner,e.what());}
          },owner));
      } catch (const std::exception &e) {failure(owner,e.what());}
    },button));
  picker->show();
}

void choose_region_transfer(Gtk::Window &owner,Gtk::Widget &button,carto::RegionPackage p) {
  const auto payload=carto::encode_package(p);
  auto picker=Gtk::FileChooserNative::create("Guardar região para outro Projeto",owner,
    Gtk::FileChooser::Action::SAVE,"Guardar pacote","Cancelar");
  picker->set_modal(true);picker->set_current_name("regiao.inde-regiao");picker->add_filter(filter());
  auto lifetime=std::make_shared<Glib::RefPtr<Gtk::FileChooserNative>>(picker);
  picker->signal_response().connect(sigc::track_object([lifetime,&owner,&button,payload](int response) {
    const auto picker=std::exchange(*lifetime,{});
    return_focus(button);
    if (response!=Gtk::ResponseType::ACCEPT) return;
    try {
      const auto file=picker->get_file();
      if (!file || !file->is_native()) throw std::runtime_error("Escolha um destino local.");
      auto path=std::filesystem::path(file->get_path());
      if (path.extension()!=".inde-regiao") {
        path += ".inde-regiao";
        if (std::filesystem::exists(path)) throw std::runtime_error("O pacote com a extensão correta já existe. Selecione-o explicitamente para substituir.");
      }
      std::string etag;
      Gio::File::create_for_path(path.string())->replace_contents(payload,"",etag,false,
        Gio::File::CreateFlags::REPLACE_DESTINATION);
      auto *dialog=new OverlayDialog(owner,
        "Pacote de região guardado. Abra o Projeto de destino e use Importar região. O pacote leva geometria, nomes e origem; vínculos narrativos exigem decisão no destino.",
        false,Gtk::MessageType::INFO,Gtk::ButtonsType::OK);
      dialog->show();
    } catch (const std::exception &e) {failure(owner,e.what());}
  },button));
  picker->show();
}

void show_new_region_feature(Gtk::Window &owner,application::ProjectService &service,
    const carto::Region &r,carto::Coordinate center,double zoom,std::function<void(carto::Feature)> accept) {
  const Guard guard(service);
  auto dialog=std::make_unique<OverlayDialog>("Novo elemento da região",owner);
  auto *form=Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL,8);
  auto *name=Gtk::make_managed<Gtk::Entry>(); name->set_max_length(250);
  name->set_name("region-feature-name");
  auto *type=Gtk::make_managed<Gtk::ComboBoxText>();
  for (auto k:{carto::Kind::City,carto::Kind::River,carto::Kind::Bridge,carto::Kind::Ridge,
              carto::Kind::Road,carto::Kind::Territory,carto::Kind::Lake})
    type->append(std::to_string(static_cast<int>(k)),carto::kind_name(k));
  type->set_active(0);
  type->set_name("region-feature-kind");
  auto *entity=Gtk::make_managed<Gtk::ComboBoxText>();entity->append("","Sem vínculo narrativo");entity->set_active(0);
  entity->set_name("region-feature-entity");
  persistence::EntityQuery query;query.limit=200;
  for (;;) {
    const auto entities=service.narrative().entities(query);
    for (const auto &e:entities) entity->append(e.id,e.name);
    if (entities.size()<query.limit || query.offset>=2000) break;
    query.offset+=entities.size();
  }
  field(*form,"Nome do elemento",*name);field(*form,"Tipo de elemento",*type);
  field(*form,"Vínculo opcional no Projeto",*entity);
  auto *info=Gtk::make_managed<Gtk::Label>("O traçado inicial aparece no centro da região. Use Editar vértices no mapa, Inserir vértice e Remover vértice para ajustá-lo.");wrap(*info);form->append(*info);
  auto *error=Gtk::make_managed<Gtk::Label>();wrap(*error);form->append(*error);
  dialog->get_content_area()->append(*form);dialog->add_button("Cancelar",Gtk::ResponseType::CANCEL);
  dialog->add_button("Criar elemento",Gtk::ResponseType::ACCEPT);
  dialog->signal_response().connect(sigc::track_object(
    [name,type,entity,error,r,center,zoom,guard,&service,accept=std::move(accept),current=dialog.get()](int response) {
      if (response!=Gtk::ResponseType::ACCEPT) return;
      try {
        guard.check(service);
        carto::Feature f;f.name=name->get_text();f.entity_id=entity->get_active_id();
        f.kind=static_cast<carto::Kind>(std::stoi(type->get_active_id()));f.layer=carto::layer_for(f.kind);
        const double x=r.geographic?center.longitude:r.width_m/2,y=r.geographic?center.latitude:r.height_m/2;
        const double dx=r.geographic?std::clamp(10./zoom,.00001,.5):r.width_m*.1;
        const double dy=r.geographic?std::min(dx,85-std::abs(y)):r.height_m*.1;
        auto point=[&](double a,double b){return carto::Point{r.geographic?carto::normalize(a):a,b};};
        if (carto::point_kind(f.kind)) f.paths={{point(x,y)}};
        else if (carto::area_kind(f.kind)) f.paths={{point(x-dx,y-dy),point(x+dx,y-dy),point(x+dx,y+dy),point(x-dx,y+dy)}};
        else f.paths={{point(x-dx,y),point(x+dx,y)}};
        accept(std::move(f));
      } catch (const std::exception &e) {error->set_text(e.what());current->keep_open_on_response();}
    },*form));
  dialog.release()->show();
}
}

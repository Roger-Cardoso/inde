#include "unified_workspace.hpp"
#include "region_authoring_ui.hpp"
#include "inde/project/manifest.hpp"
#include <algorithm>

namespace inde::ui {
using namespace carto;
void UnifiedCartographyWorkspace::ensure_authoring_idle() const {
  if (!service_.current() || project_path_.empty() ||
      service_.current()->path()!=std::filesystem::path(project_path_) ||
      service_.current()->manifest().project_id!=project_id_)
    throw std::runtime_error("Abra um Projeto para criar ou importar uma região.");
  if (generation_ || ecology_recipe_ || hydro_recipe_ || hydro_patch_ ||
      insertion_ || brush_ || draft_feature_ || !compare_.empty())
    throw std::runtime_error("Conclua ou cancele a prévia e aguarde o mapa antes de trabalhar outra região.");
}
void UnifiedCartographyWorkspace::adopt_package(const RegionPackage &p,bool detach,std::int64_t epoch) {
  ensure_authoring_idle();
  const std::string destination=!p.region.geographic && world() && !world()->earth?world_id_:"";
  auto imported=Repository(project_path_).adopt_region(p.region,p.origin,destination,p.center,epoch,detach,p.source_project,p.heading,p.scale);
  show_project_map();
  world_id_=imported.world.id;placement_id_=imported.placement.id;
  selected_id_.clear();selected_.reset();undo_.clear();redo_.clear();
  view_={};view_.camera={p.center,p.zoom};view_.mask=all_layers;
  view_.mercator=p.region.geographic;view_.selected_placement=placement_id_;
  for (const auto &f:p.region.features) {
    view_.biomes=view_.biomes || f.kind==Kind::Biome || f.kind==Kind::Ecoregion;
    view_.relief=view_.relief || f.kind==Kind::Contour;
    view_.depths=view_.depths || f.kind==Kind::DepthContour;
  }
  Repository(project_path_).save_view(world_id_,view_);
  if (!imported.region.features.empty()) {
    const auto it=std::find_if(imported.region.features.begin(),imported.region.features.end(),
                             [](const auto &f){return f.kind!=Kind::Land;});
    selected_id_=it==imported.region.features.end()?imported.region.features.front().id:it->id;
  }
  queue(true);
  show_workspace_page("regions");
  status_.set_text("Região criada no Projeto. Use Novo elemento ou edite os vértices. Salvar confirma o arquivo .inde.");
}
void UnifiedCartographyWorkspace::new_region() {
  try {
    ensure_authoring_idle();
    auto *owner=dynamic_cast<Gtk::Window *>(get_root());if (!owner) return;
    const auto epoch=Repository(project_path_).catalog().epoch;
    show_new_region(*owner,service_,[this,epoch](const auto &p,bool detach){adopt_package(p,detach,epoch);});
  } catch (const std::exception &e) {report(e);}
}
void UnifiedCartographyWorkspace::import_region(Gtk::Widget &initiator) {
  try {
    ensure_authoring_idle();
    auto *owner=dynamic_cast<Gtk::Window *>(get_root());if (!owner) return;
    const auto epoch=Repository(project_path_).catalog().epoch;
    choose_region_import(*owner,initiator,service_,[this,epoch](const auto &p,bool detach){adopt_package(p,detach,epoch);});
  } catch (const std::exception &e) {report(e);}
}
void UnifiedCartographyWorkspace::transfer_region(Gtk::Widget &initiator) {
  try {
    ensure_authoring_idle();
    if (real_active_ || !region()) throw std::runtime_error("Selecione uma região do Projeto para transferir.");
    auto *owner=dynamic_cast<Gtk::Window *>(get_root());if (!owner) return;
    choose_region_transfer(*owner,initiator,package_region(project_path_,region()->id,view_.camera.center,view_.camera.zoom,placement()));
  } catch (const std::exception &e) {report(e);}
}
void UnifiedCartographyWorkspace::prepare_atlas_region() {
  try {
    ensure_authoring_idle();
    auto *owner=dynamic_cast<Gtk::Window *>(get_root());if (!owner || !reference_) return;
    auto p=reference_->prepare_cut();
    const auto epoch=Repository(project_path_).catalog().epoch;
    confirm_region(*owner,service_,std::move(p),[this,epoch](const auto &data,bool detach){adopt_package(data,detach,epoch);},
                   "Criar região a partir do atlas");
  } catch (const std::exception &e) {report(e);}
}
void UnifiedCartographyWorkspace::new_feature() {
  try {
    ensure_authoring_idle();
    if (!region() || region()->frozen) throw std::runtime_error("Selecione uma região editável.");
    auto *owner=dynamic_cast<Gtk::Window *>(get_root());if (!owner) return;
    const auto r=*region();
    show_new_region_feature(*owner,service_,r,view_.camera.center,view_.camera.zoom,
      [this,r](Feature f){
        ensure_authoring_idle();
        auto stored=Repository(project_path_).add_feature(r.id,r.revision,std::move(f));
        selected_id_=stored.id;selected_.reset();editing_.set_active(true);queue();
      });
  } catch (const std::exception &e) {report(e);}
}
void UnifiedCartographyWorkspace::insert_vertex() {
  try {
    ensure_authoring_idle();
    if (!selected_ || point_kind(selected_->kind)) throw std::runtime_error("Selecione um traçado ou uma área.");
    auto next=*selected_;auto &part=next.paths.at(part_index_);
    const auto a=part.at(vertex_index_), b=part.at((vertex_index_+1)%part.size());
    double dx=b.x-a.x;
    if (region()->geographic) dx=normalize(dx);
    const Point mid{region()->geographic?normalize(a.x+dx/2):a.x+dx/2,(a.y+b.y)/2};
    part.insert(part.begin()+static_cast<std::ptrdiff_t>(vertex_index_+1),mid);
    commit(*selected_,next);
  } catch (const std::exception &e) {report(e);}
}
void UnifiedCartographyWorkspace::remove_vertex() {
  try {
    ensure_authoring_idle();
    if (!selected_ || point_kind(selected_->kind)) throw std::runtime_error("Selecione um traçado ou uma área.");
    auto next=*selected_;auto &part=next.paths.at(part_index_);
    const std::size_t minimum=area_kind(next.kind)?3:2;
    if (part.size()<=minimum) throw std::runtime_error("O traçado precisa conservar sua quantidade mínima de vértices.");
    part.erase(part.begin()+static_cast<std::ptrdiff_t>(vertex_index_));vertex_index_=0;
    commit(*selected_,next);
  } catch (const std::exception &e) {report(e);}
}
}

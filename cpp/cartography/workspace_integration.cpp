#include "workspace_integration.hpp"

#include "inde/ui/cartography_workspace.hpp"
#include "regional_workspace.hpp"
#include "unified_workspace.hpp"
#include "region_authoring_ui.hpp"
#include "inde/ui/overlay_dialog.hpp"
#include "navigation_view_helpers.hpp"

#include <stdexcept>

namespace inde::ui {
namespace {
struct CartographyPages final : Gtk::Box {
  CartographyPages(application::ProjectService &service,
                   std::function<void(const std::string &)> open_entity)
      : Gtk::Box(Gtk::Orientation::VERTICAL, 8),
        source(service),
        regional(service, open_entity),
        composition(service, std::move(open_entity)) {
    set_vexpand(true);
    pages.set_vexpand(true);
    pages.set_hhomogeneous(false);
    pages.set_vhomogeneous(false);
    pages.add(composition, "composition", "Composição cartográfica");
    pages.add(regional, "regional", "Região vetorial");
    pages.add(legacy, "legacy", "Planeta clássico");
    actions.append(new_region);actions.append(import_region);actions.append(transfer_region);
    append(actions);
    new_region.signal_clicked().connect([this]{
      pages.set_visible_child(composition);composition.new_region();
    });
    import_region.signal_clicked().connect([this]{
      pages.set_visible_child(composition);composition.import_region(import_region);
    });
    transfer_region.signal_clicked().connect([this]{
      if (pages.get_visible_child()!=&regional) {composition.transfer_region(transfer_region);return;}
      try {
        const auto *map=regional.snapshot();
        if (!source.current() || !map) throw std::runtime_error("Selecione uma região para transferir.");
        const auto snapshot=inde::regional::Repository(source.current()->path()).load(map->id);
        if (snapshot.revision!=map->revision) throw std::runtime_error("A região mudou. Recarregue antes de transferir.");
        if (auto *owner=dynamic_cast<Gtk::Window *>(get_root()))
          choose_region_transfer(*owner,transfer_region,carto::package_regional(source.current()->path(),snapshot));
      } catch (const std::exception &e) {
        if (auto *owner=dynamic_cast<Gtk::Window *>(get_root())) {
          auto *message=new OverlayDialog(*owner,e.what(),false,Gtk::MessageType::ERROR,Gtk::ButtonsType::OK);
          message->show();
        }
      }
    });
    switcher.set_stack(pages);
    append(switcher);switcher.set_name("native-cartography-pages");
    append(pages);
  }
  ~CartographyPages() override { refresh_connection.disconnect(); }

  application::ProjectService &source;
  Gtk::Box actions{Gtk::Orientation::HORIZONTAL,6};
  Gtk::Button new_region{"Nova região…"},import_region{"Importar região…"},
      transfer_region{"Transferir região…"};
  Gtk::Box legacy{Gtk::Orientation::VERTICAL, 8};
  RegionalCartographyWorkspace regional;
  UnifiedCartographyWorkspace composition;
  Gtk::Stack pages;
  Gtk::StackSwitcher switcher;
  sigc::connection refresh_connection;
};

CartographyPages *attached(CartographyWorkspace &host) {
  return dynamic_cast<CartographyPages *>(host.get_first_child());
}
}

void install_cartography_pages(CartographyWorkspace &host,
                               application::ProjectService &service,
                               std::function<void(const std::string &)> open_entity) {
  auto *workspace = Gtk::make_managed<CartographyPages>(service, std::move(open_entity));
  while (auto *child = host.get_first_child()) {
    g_object_ref(child->gobj());
    host.remove(*child);
    workspace->legacy.append(*child);
    g_object_unref(child->gobj());
  }
  host.append(*workspace);
  workspace->refresh_connection = workspace->pages.property_visible_child().signal_changed().connect(
      sigc::mem_fun(host, &CartographyWorkspace::refresh));
}

bool legacy_cartography_visible(CartographyWorkspace &host) {
  const auto *workspace = attached(host);
  return !workspace || workspace->pages.get_visible_child() == &workspace->legacy;
}
ViewState capture_cartography_pages(CartographyWorkspace &host) {
  if(auto *w=attached(host))return ViewState::Object{{"page",w->pages.get_visible_child_name().raw()},
    {"composition",w->composition.capture_view()},{"regional",w->regional.capture_view()}};
  return ViewState::Object{};
}
void show_cartography_page(CartographyWorkspace &host,const std::string &id) {
  if(auto *w=attached(host)) {
    if(id!="composition"&&id!="regional"&&id!="legacy")throw std::runtime_error("Vista cartográfica inválida");
    w->pages.set_visible_child(id);w->switcher.set_visible(true);
  }
}
void restore_cartography_pages(CartographyWorkspace &host,const ViewState &v) {
  if(auto *w=attached(host);w&&v.as_object().contains("page")) {
    show_cartography_page(host,v.at("page").as_string());
    w->composition.restore_view(v.at("composition"));w->regional.restore_view(v.at("regional"));
  }
}
bool cartography_navigation_ready(CartographyWorkspace &host) {
  if(auto *pages=attached(host))return pages->composition.navigation_ready()&&pages->regional.navigation_ready();
  return true;
}
ViewState UnifiedCartographyWorkspace::capture_view() const {
  if(pending_navigation_)return *pending_navigation_;
  return ViewState::Object{{"world",world_id_},{"placement",placement_id_},{"selected",selected_id_},
    {"longitude",view_.camera.center.longitude},{"latitude",view_.camera.center.latitude},{"zoom",view_.camera.zoom},
    {"mask",static_cast<int>(view_.mask)},{"relief",view_.relief},{"depths",view_.depths},{"mercator",view_.mercator},
    {"biomes",view_.biomes},{"ecoregions",view_.ecoregions},{"page",workspace_page()},
    {"details",details_button_.get_active()},{"scroll",scroll_state(scroll_.get_vadjustment()->get_value())},
    {"real",real_active_}};
}
void UnifiedCartographyWorkspace::restore_view(const ViewState &v) {
  if(insertion_||draft_feature_||generation_||ecology_recipe_||hydro_recipe_)return;
  pending_navigation_=v;
  if(busy_)return;
  const auto world=v.at("world").as_string();
  if(!world.empty()&&world!=world_id_){switch_world(world);return;}
  restore_pending_navigation();
}
void UnifiedCartographyWorkspace::restore_pending_navigation() {
  if(!pending_navigation_)return;
  const auto v=*pending_navigation_;pending_navigation_.reset();
  view_.camera.center.longitude=navigation_number(v.at("longitude"),-180,180);
  view_.camera.center.latitude=navigation_number(v.at("latitude"),-90,90);view_.camera.zoom=navigation_number(v.at("zoom"),.01,100000);
  view_.mask=static_cast<unsigned>(view_offset(v.at("mask")));view_.relief=v.at("relief").as_boolean();view_.depths=v.at("depths").as_boolean();view_.mercator=v.at("mercator").as_boolean();
  view_.biomes=v.at("biomes").as_boolean();view_.ecoregions=v.at("ecoregions").as_boolean();
  placement_id_=v.at("placement").as_string();selected_id_=v.at("selected").as_string();
  show_workspace_page(v.at("page").as_string());show_details(v.at("details").as_boolean());
  navigation_scroll(*this,scroll_,view_scroll(v.at("scroll")));
  if(v.at("real").as_boolean())show_real_map();else queue();
}
ViewState RegionalCartographyWorkspace::capture_view() const {
  return ViewState::Object{{"map",map_?map_->id:std::string{}},{"x",camera_.x},{"y",camera_.y},{"zoom",camera_.zoom},
    {"selected",selected_id_},{"theme",themes_.get_active_id().raw()},{"part",static_cast<std::int64_t>(part_index_)},
    {"vertex",static_cast<std::int64_t>(vertex_index_)},{"scroll",scroll_state(scroll_.get_vadjustment()->get_value())}};
}
void RegionalCartographyWorkspace::restore_view(const ViewState &v) {
  if(draft_)return;
  if(!v.at("map").as_string().empty())maps_combo_.set_active_id(v.at("map").as_string());
  camera_={navigation_number(v.at("x"),-1e12,1e12),navigation_number(v.at("y"),-1e12,1e12),navigation_number(v.at("zoom"),.01,10000)};
  selected_id_=v.at("selected").as_string();themes_.set_active_id(v.at("theme").as_string());
  part_index_=view_offset(v.at("part"));vertex_index_=view_offset(v.at("vertex"));refresh_inspector();canvas_.queue_draw();
  navigation_scroll(*this,scroll_,view_scroll(v.at("scroll")));
}

bool refresh_cartography_page(CartographyWorkspace &host) {
  auto *workspace = attached(host);
  if (!workspace || workspace->pages.get_visible_child() == &workspace->legacy)
    return false;
  if (workspace->pages.get_visible_child() == &workspace->regional)
    workspace->regional.refresh();
  else
    workspace->composition.refresh();
  return true;
}

void reset_cartography_pages(CartographyWorkspace &host) {
  if (auto *workspace = attached(host)) {
    workspace->composition.reset();
    workspace->regional.reset();
  }
}

bool reveal_cartography_entity(CartographyWorkspace &host,
                               const std::string &id) {
  if (legacy_cartography_visible(host))
    return false;
  auto &workspace = *attached(host);
  if (workspace.pages.get_visible_child() == &workspace.regional &&
      workspace.regional.reveal(id))
    return true;
  if (workspace.source.current()) {
    auto &cartography = workspace.source.cartography();
    for (const auto &planet : cartography.planets()) {
      if (planet.generator != project::geo::generator_version ||
          !cartography.position(planet.id, id))
        continue;
      project::RemovalUse use;
      use.location_table = "cartographic_positions";
      use.location_id = id;
      use.map_id = planet.id;
      host.reveal_removal_use(use);
      return true;
    }
  }
  workspace.pages.set_visible_child(workspace.composition);
  workspace.composition.reveal(id);
  return true;
}

bool reveal_cartography_use(CartographyWorkspace &host,
                            const project::RemovalUse &use) {
  auto *attached_pages = attached(host);
  if (!attached_pages)
    return false;
  auto &workspace = *attached_pages;
  if (use.location_table == "cartographic_positions") {
    workspace.pages.set_visible_child(workspace.legacy);
    return false;
  }
  if (use.location_table == "regional_cartography_features") {
    workspace.pages.set_visible_child(workspace.regional);
    if (!workspace.regional.reveal(use.location_id, use.map_id))
      throw std::runtime_error("Feição da região vetorial indisponível.");
    return true;
  }
  if (use.location_table == "unified_features") {
    workspace.pages.set_visible_child(workspace.composition);
    workspace.composition.reveal(use.location_id);
    return true;
  }
  return false;
}
}

"""Reviewed visual reading-order and projection workspace hooks over the pinned base."""
def expand(name, text):
    def replace(old, new, count=1):
        nonlocal text
        if text.count(old)!=count: raise RuntimeError(f'Visual planning hook changed: {name}: {old[:85]!r}')
        text=text.replace(old,new,count)
    if name=='include/inde/application/contextual_planning.hpp':
        replace('#include <vector>', '#include <vector>\n#include <map>')
        replace('  bool expanded{};', '  bool expanded{};\n  std::map<std::string, std::array<std::int64_t,2>> route_points{};')
        replace('const std::vector<ContextualVisualItem> &);\n  std::string create_slot', 'const std::vector<ContextualVisualItem> &,\n                                 const std::map<std::string,std::string> &interior_revisions = {});\n  std::string create_slot')
    if name=='CMakeLists.txt':
        replace('    src/ui/contextual_canvas.cpp', '    src/ui/contextual_canvas.cpp\n    src/ui/contextual_canvas_routes.cpp')
        replace('    src/application/contextual_planning_visual.cpp', '    src/application/contextual_planning_visual.cpp\n    src/application/contextual_route_store.cpp')
    if name=='src/application/contextual_planning.cpp':
        replace('#include "contextual_planning_support.hpp"', '#include "contextual_planning_support.hpp"\n#include "inde/application/contextual_route_store.hpp"')
        replace('visual.column_integer(0)*1400 >', 'visual.column_integer(0)*1400 + contextual_route_detail::storage_budget(db,plan) >')
    if name=='src/application/contextual_planning_visual.cpp':
        replace('#include <algorithm>', '#include <algorithm>\n#include "inde/application/contextual_route_store.hpp"')
        replace('  q.run();\n}\n} // namespace', '  q.run();\n  contextual_route_detail::write(db,v);\n}\n} // namespace')
        replace('    s.visual.push_back(std::move(v));\n  }\n}', '    s.visual.push_back(std::move(v));\n  }\n  contextual_route_detail::load(db,s,proof);\n}')
        replace('    const std::vector<ContextualVisualItem> &items) {', '    const std::vector<ContextualVisualItem> &items,\n    const std::map<std::string,std::string> &interior_revisions) {')
        replace('  const auto &p = current(service_);\n  auto db = open(p);', '  const auto &p = current(service_);\n  auto db = open(p);\n  if (std::any_of(items.begin(),items.end(),[](const auto &v){return !v.route_points.empty();})) contextual_route_detail::ensure(db);')
        replace('  const auto s = check(db, p, expected);', '  const auto s = check(db, p, expected);\n  for(const auto &[plan,revision]:interior_revisions) if(read(db,p,plan).revision!=revision) throw std::runtime_error("O interior mudou durante o arrasto. Atualize; nenhum marco foi alterado.");')
        replace('    validate(v);\n    if (!ids.insert', '    validate(v);\n    contextual_route_detail::validate(s,v,db);\n    if (!ids.insert')
        replace('  budget(db, s.plan_id);', '  budget(db, s.plan_id);\n  contextual_route_detail::budget(db,s.plan_id);')
    if name=='src/persistence/project_operation_store.cpp':
        replace('{"contextual_visual_items", "Composição visual: disposição, faixas e marcos"},', '{"contextual_visual_items", "Composição visual: disposição, faixas e marcos"},\n      {"contextual_visual_points", "Posições dos marcos na face do trecho"},')
    if name=='src/ui/contextual_planning_page.cpp':
        replace('Arraste para organizar. Abra um trecho para desenvolver seu interior.', 'Selecione o trecho e arraste os marcos na face. Arraste o canto para redimensionar; abra o trecho para desenvolver o interior.')
    if name=='src/ui/contextual_planning_page.hpp':
        replace('const std::vector<application::ContextualVisualItem> &);', 'const std::vector<application::ContextualVisualItem> &,\n                     const std::map<std::string,std::string> &interior_revisions = {});')
        replace('  void refresh(const std::string &work);','  sigc::signal<void(const std::string &, const std::string &)> projection_requested;\n  void reading_order(bool interior);\n  void refresh(const std::string &work);')
        replace('  Gtk::Button fit_{', '  Gtk::Button reading_order_{"Ordem de leitura…"}, children_order_{"Ordem dos filhos…"};\n  Gtk::Button fit_{')
    if name=='src/ui/contextual_planning_visual.cpp':
        replace('  canvas_.committed.connect([this](const auto &items) {', '''  canvas_.route_committed.connect([this](const auto &items,const std::string &plan,const std::string &revision) {
    const auto values=items;
    try { commit_visual(snapshot_,values,{{plan,revision}}); status_.emit("Marco gravado na face do trecho; ordem de leitura preservada."); }
    catch(const std::exception &e) {status_.emit(e.what());}
    refresh(work_id_);
  });
  canvas_.committed.connect([this](const auto &items) {''')
        replace('  const std::vector<ContextMenuAction> actions = {','  const std::vector<ContextMenuAction> actions = {\n      {"Ordem dos filhos diretos…", [this] { reading_order(true); }, "", true, false, false,\n       [this] { return !selected_id_.empty() && !selected().contents_plan_id.empty(); }},')
        replace('    const std::vector<application::ContextualVisualItem> &items) {', '    const std::vector<application::ContextualVisualItem> &items,\n    const std::map<std::string,std::string> &interior_revisions) {')
        replace('service_.save_visual(expected, items);', 'service_.save_visual(expected, items, interior_revisions);')
        replace('  // Bounded one-level preview, never recursively expand shared paths.', '''  // Every shaped parent maps its direct children; expanded text previews stay bounded.
  std::map<std::string, std::vector<std::string>> route_plans;
  for (const auto &v : canvas_.items()) if (v.kind == "block" && v.shape != "box") {
    const auto p = std::find_if(snapshot_.participations.begin(), snapshot_.participations.end(),
        [&](const auto &p) { return p.id == v.participation_id; });
    if (p != snapshot_.participations.end() && !p->contents_plan_id.empty())
      route_plans[p->contents_plan_id].push_back(p->id);
  }
  for (const auto &[plan, parts] : route_plans) try {
    const auto children = service_.snapshot(plan);
    for (const auto &part : parts) canvas_.set_route(part, children);
  } catch (const std::exception &e) { status_.emit(e.what()); }
  // Bounded one-level preview, never recursively expand shared paths.''')
        replace('  expand_.set_visible(!selected_id_.empty() &&', '  children_order_.set_sensitive(!selected_id_.empty() && !selected().contents_plan_id.empty());\n  expand_.set_visible(!selected_id_.empty() &&', 2)
        replace('  set_accessible_label(*shape,', '  shape->set_name("contextual-route-shape");\n  set_accessible_label(*shape,')
        replace('Alturas dos cinco pontos — ajuste opcional por teclado','Perfil do traçado — controles geométricos, não marcos')
        replace('"Altura visual do ponto "','"Altura do controle geométrico "')
        start=text.index('  auto *grid = Gtk::make_managed<Gtk::Grid>();',text.index('void ContextualPlanningPage::visual_properties'))
        end=text.index('  auto *error = label("");',start)
        text=text[:start]+text[end:]
        replace('name, colour, shape, numbers, points, error, value, expected,', 'name, colour, shape, error, value, expected,')
        start=text.index('          value.x = numbers[0]->get_value_as_int();')
        end=text.index('          auto items = original;',start)
        text=text[:start]+text[end:]
        replace('Somente esta composição. Posição, extensão e curva são organização ', 'Nome, cor e aparência nesta composição. Arraste o trecho, seu canto e os marcos na face para editar a geometria. Essa organização ')
        replace('void ContextualPlanningPage::init_visual() {', '''void ContextualPlanningPage::init_visual() {
  reading_order_.set_name("contextual-reading-order");
  visual_bar_.append(reading_order_);
  selection_.append(children_order_);
  children_order_.signal_clicked().connect([this] { reading_order(true); });
  reading_order_.signal_clicked().connect([this] { reading_order(false); });''')
    if name=='src/ui/contextual_canvas.hpp':
        replace('#include <array>', '#include <array>\n#include "inde/application/contextual_routes.hpp"')
        replace('  void select_lane_contents();', '''  void set_route(const std::string &part, const application::ContextualSnapshot &s) {
    for (const auto &v : items_) if (v.participation_id == part)
      routes_[part] = application::contextual_route_points(s, v);
    route_contexts_[part]={s.plan_id,s.revision};
    queue_draw();
  }
  const auto &routes() const { return routes_; }
  void select_lane_contents();''')
        replace('private:\n  void draw(', '''private:
  bool begin_route_drag(const application::ContextualVisualItem &);
  void update_route_drag();
  std::map<std::string,std::pair<std::string,std::string>> route_contexts_;
  std::map<std::string,std::vector<application::ContextualRoutePoint>> routes_before_;
  std::string route_drag_child_,route_drag_visual_,route_drag_plan_,route_drag_revision_,route_active_parent_,route_active_child_;
  void draw(''')
        replace('  sigc::signal<void(const std::vector<application::ContextualVisualItem> &)>', '  sigc::signal<void(const std::vector<application::ContextualVisualItem> &, const std::string &, const std::string &)> route_committed;\n  sigc::signal<void(const std::vector<application::ContextualVisualItem> &)>')
        replace('  std::map<std::string, std::vector<std::string>> previews_;', '  std::map<std::string, std::vector<std::string>> previews_;\n  std::map<std::string, std::vector<application::ContextualRoutePoint>> routes_;')
    if name=='src/ui/contextual_canvas.cpp':
        replace('void ContextualCanvas::set_data(const application::ContextualSnapshot &s) {', 'void ContextualCanvas::set_data(const application::ContextualSnapshot &s) {\n  dragging_=false; route_drag_child_.clear(); route_drag_visual_.clear();')
        replace('\n      dragging_ = rubber_ = false;', '\n      dragging_ = rubber_ = false; set_cursor("default");')
        replace('\n    dragging_ = rubber_ = false;', '\n    dragging_ = rubber_ = false; set_cursor("default");')
        replace('  parts_.clear();', '  parts_.clear();\n  routes_.clear(); route_contexts_.clear();')
        replace('  before_ = items_;', '  before_ = items_;\n  routes_before_=routes_;route_drag_child_.clear();route_drag_visual_.clear();')
        replace('  drag_id_ = hit(start_x_, start_y_);', '  drag_id_ = hit(start_x_, start_y_);\n  const bool edit_route=!pan && !additive && selection_.size()==1 && selection_.contains(drag_id_);')
        replace('                  start_y_ > drawing(v.y) + drawing(v.height) - corner;', '                  start_y_ > drawing(v.y) + drawing(v.height) - corner;\n        if (!resize_ && edit_route) begin_route_drag(v);')
        replace('  } else if (rubber_) {', '  } else if (!route_drag_child_.empty()) {\n    update_route_drag();\n  } else if (rubber_) {')
        replace('      items_ = before_;', '      items_ = before_;\n      routes_=routes_before_;', 2)
        replace('  if (save)\n    committed.emit(items_);\n  else\n    notify();', '''  set_cursor("default");
  if (save && !route_drag_child_.empty()) route_committed.emit(items_,route_drag_plan_,route_drag_revision_);
  else if (save) committed.emit(items_);
  else { if (!pan_ && !rubber_) {items_=before_;routes_=routes_before_;} notify(); }
  route_drag_child_.clear();route_drag_visual_.clear();''')
        start=text.index('        if (!resize_ && v.kind == "block" &&')
        end=text.index('\n      }',start)
        text=text[:start]+text[end:]
        start=text.index('        if (v.shape != "box") {', text.index('void ContextualCanvas::draw'))
        end=text.index('\n        const auto caption =',start)
        text=text[:start]+'''        if (v.shape != "box") {
          const auto found = routes_.find(p.id);
          if (found != routes_.end() && !found->second.empty()) {
            const auto &nodes = found->second;
            const auto nx = [&](std::size_t i) { return drawing(v.x) + 16 + (drawing(v.width) - 32) * nodes[i].x; };
            const auto ny = [&](std::size_t i) { return drawing(v.y) + 44 + curve_height(v) * nodes[i].y; };
            color(cr, v.color); cr->set_line_width(2 / zoom_);
            cr->set_line_join(v.shape=="ecg"?Cairo::Context::LineJoin::MITER:Cairo::Context::LineJoin::ROUND);
            cr->move_to(nx(0), ny(0));
            for (std::size_t n = 1; n < nodes.size(); ++n) {
              if (v.shape == "wavy") cr->curve_to((nx(n-1)+nx(n))/2,ny(n-1),(nx(n-1)+nx(n))/2,ny(n),nx(n),ny(n));
              else cr->line_to(nx(n),ny(n));
            }
            cr->stroke();
            for (std::size_t n = 0; n < nodes.size(); ++n) {
              cr->arc(nx(n),ny(n),(chosen ? 5 : 3)/zoom_,0,6.2832); cr->fill();
              if (chosen && p.id==route_active_parent_ && nodes[n].participation_id==route_active_child_) {
                cr->arc(nx(n),ny(n),8/zoom_,0,6.2832);cr->stroke();
              }
              if (zoom_ >= .7 && (drawing(v.width)-32)*zoom_/static_cast<double>(nodes.size()) >= 22)
                text(std::to_string(n+1),nx(n)-7/zoom_,ny(n)+7/zoom_,28/zoom_,9);
            }
          } else text((p.contents_plan_id.empty() || found != routes_.end()) ? "Sem filhos diretos" : "Interior indisponível",drawing(v.x)+16,drawing(v.y)+44,drawing(v.width)-32,10);
        }'''+text[end:]
        replace('                             : p->second.title +', '''                             : p->second.title +''')
        replace('      } else\n        set_tooltip_text("Duplo clique:', '''        if (v != items_.end()) {
          const auto route = routes_.find(v->participation_id);
          if (route != routes_.end()) {
            std::string order = "\\nOrdem dos filhos diretos:";
            for (std::size_t n=0; n<std::min<std::size_t>(route->second.size(),12); ++n) {
              order += '\\n';
              order += std::to_string(n+1);
              order += " · ";
              order += route->second[n].title;
            }
            order += "\\nSelecione o trecho e arraste um marco na face. O canto redimensiona o trecho.";
            set_tooltip_text(get_tooltip_text().raw() + order);
          }
        }
      } else
        set_tooltip_text("Duplo clique:''')
    if name=='include/inde/ui/narrative_structure_workspace.hpp':
        replace('  ViewState capture_view() const;', '  bool projection_ready();\n  ViewState capture_view() const;')
    if name=='include/inde/ui/planning_workspace.hpp':
        replace('  [[nodiscard]] ViewState capture_view() const;', '  bool projection_ready() { return narrative_structure_workspace_.projection_ready(); }\n  [[nodiscard]] ViewState capture_view() const;')
    if name=='src/ui/narrative_structure_workspace_ui.cpp':
        replace('#include "contextual_projection.hpp"', '#include "contextual_projection.hpp"\n#include "inde/ui/narrative_projection_workspace.hpp"')
        replace('  header_actions_.set_max_children_per_line(4);','  header_actions_.set_max_children_per_line(6);')
        replace('  header_actions_.append(*contextual_button);','''  header_actions_.append(*contextual_button);
  auto *projection = Gtk::make_managed<NarrativeProjectionWorkspace>(service_);
  stack_.add(*projection, "narrative-projection");
  auto *projection_button = Gtk::make_managed<Gtk::Button>("Projeção narrativa");
  projection_button->set_name("narrative-projection-open");
  header_actions_.append(*projection_button);
  stack_.property_visible_child_name().signal_changed().connect([this,projection_button] {
    if (stack_.get_visible_child_name()=="narrative-projection") {
      projection_button->add_css_class("suggested-action"); library_button_.remove_css_class("suggested-action"); roles_button_.remove_css_class("suggested-action");
    } else projection_button->remove_css_class("suggested-action");
  });
  projection_button->signal_clicked().connect([this,projection] {
    projection->refresh(selected_work_id()); stack_.set_visible_child("narrative-projection");
  });
  contextual->projection_requested.connect([this,projection](const std::string &work,const std::string &plan) {
    projection->refresh(work,plan); stack_.set_visible_child("narrative-projection");
  });
  projection->open_part.connect([this,contextual](const std::string &work,const std::string &plan,const std::string &part) {
    contextual->reveal(work,plan,part); stack_.set_visible_child("contextual");
  });''')
        replace('  work_combo_.signal_changed().connect([this,contextual] {','  work_combo_.signal_changed().connect([this,contextual,projection] {')
        replace('    contextual->reset();', '''    if (!projection->can_leave()) {
      refreshing_works_ = true; work_combo_.set_active_id(projection->work()); refreshing_works_ = false;
      stack_.set_visible_child("narrative-projection"); return;
    }
    projection->reset();
    contextual->reset();''')
    if name=='src/ui/narrative_structure_workspace.cpp':
        replace('#include "contextual_planning_page.hpp"', '#include "contextual_planning_page.hpp"\n#include "inde/ui/narrative_projection_workspace.hpp"')
        replace('  refresh_works();\n  const auto structure', '''  refresh_works();
  if (stack_.get_visible_child_name() == "narrative-projection")
    dynamic_cast<NarrativeProjectionWorkspace *>(stack_.get_child_by_name("narrative-projection"))->refresh(selected_work_id());
  const auto structure''')
        replace('void NarrativeStructureWorkspace::reset() {', '''bool NarrativeStructureWorkspace::projection_ready() {
  auto *projection = dynamic_cast<NarrativeProjectionWorkspace *>(stack_.get_child_by_name("narrative-projection"));
  if (!projection->can_leave()) { stack_.set_visible_child("narrative-projection"); return false; }
  return true;
}
void NarrativeStructureWorkspace::reset() {
  dynamic_cast<NarrativeProjectionWorkspace *>(stack_.get_child_by_name("narrative-projection"))->reset();''')
    return text

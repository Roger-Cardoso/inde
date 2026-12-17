#include "main_window_smoke.hpp"
#include "semantic_choice.hpp"
#include <gtkmm/eventcontrollerlegacy.h>
#include "inde/project/document_paragraphs.hpp"
#include "inde/ui/main_window.hpp"
#include "object_native_probe.hpp"
#include "object_native_ui.hpp"
#include "inde/ui/application_theme.hpp"
#include "project_file_task.hpp"
#include "cartography/unified_workspace.hpp"
#include <thread>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <gdk/x11/gdkx.h>
#include <unistd.h>

namespace {
using V = inde::persistence::json::Value;
using O = V::Object;
template<class T> T *locate(Gtk::Widget &w) {
  if (auto *p = dynamic_cast<T *>(&w)) return p;
  for (auto *c=w.get_first_child();c;c=c->get_next_sibling())
    if (auto *p=locate<T>(*c)) return p;
  return nullptr;
}
}

namespace inde::ui {
struct ProjectFileTaskProbe {
  static std::string phase(project_file::OperationPhase p) {
    switch(p) {
      case project_file::OperationPhase::Preparing:return "preparing";
      case project_file::OperationPhase::Metadata:return "metadata";
      case project_file::OperationPhase::Recovery:return "recovery";
      case project_file::OperationPhase::Comic:return "comic";
      case project_file::OperationPhase::Objects:return "objects";
      case project_file::OperationPhase::LoadingProject:return "project-loading";
      case project_file::OperationPhase::Reading:return "reading";
      case project_file::OperationPhase::Checking:return "checking";
      case project_file::OperationPhase::Writing:return "writing";
      case project_file::OperationPhase::Committing:return "committing";
      case project_file::OperationPhase::Finishing:return "finishing";
      case project_file::OperationPhase::Done:return "done";
    }
    return "unknown";
  }
  static void attach(MainWindow &window,const std::filesystem::path &state) {
    const auto root=state.parent_path();
    window.file_task_observe_=[root](const std::string &title, project_file::OperationControl &control) {
      // Deterministic observation gates exist only in this explicit test host.
      // Normal applications never read these files or delay the worker.
      const auto hold=root/"file-task-hold";
      std::ifstream f(hold);std::string requested;std::getline(f,requested);
      std::string operation;std::getline(f,operation);
      if(requested!=phase(control.phase()) || (!operation.empty() && operation!=title))return;
      std::ofstream(root/"file-task-entered")<<requested;
      const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(12);
      while(std::filesystem::exists(hold)) {
        control.check();
        if(std::chrono::steady_clock::now()>=end)throw std::runtime_error("Tempo do gate de observação excedido");
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
      }
    };
  }
  static void open(MainWindow &window,const std::filesystem::path &path) {window.open_project_at(path);}
  static persistence::json::Value::Object observe(MainWindow &window) {
    persistence::json::Value::Object s{{"active",bool(window.file_task_)},{"operation",window.file_task_title_},
      {"exit_requested",window.file_task_exit_},{"message",window.status_bar_.get_text().raw()}};
    if(window.file_task_){s["phase"]=phase(window.file_task_->phase());s["cancellable"]=window.file_task_->cancellable();}
    return s;
  }
};
}

// Isolated input-test host. The probe observes widgets; all mutations in the
// driver come through X11 pointer/keyboard events, including focus and dialogs.
int run_object_usage_probe(const Glib::RefPtr<Gtk::Application> &app,
                          const std::filesystem::path &project,
                          const std::filesystem::path &state_file, bool open_existing) {
  if(!open_existing && std::filesystem::exists(project))
    throw std::runtime_error("O teste de uso exige um destino novo e descartável.");
  std::unique_ptr<inde::ui::MainWindow> main;
  sigc::connection poll;
  std::int64_t ticks{};
  app->signal_activate().connect([&] {
    main=std::make_unique<inde::ui::MainWindow>(std::nullopt);
    inde::ui::ProjectFileTaskProbe::attach(*main,state_file);
    if(open_existing)inde::ui::ProjectFileTaskProbe::open(*main,project);
    app->add_window(*main);main->unmaximize();main->set_default_size(1190,750);
    main->present();
    auto events=std::make_shared<std::ofstream>(state_file.parent_path()/"eventos-ponteiro.jsonl");
    auto controller=Gtk::EventControllerLegacy::create();
    controller->set_propagation_phase(Gtk::PropagationPhase::CAPTURE);
    controller->signal_event().connect([events](const Glib::RefPtr<const Gdk::Event> &event) {
      auto *raw=const_cast<GdkEvent *>(event->gobj());const auto type=gdk_event_get_event_type(raw);
      if(type==GDK_BUTTON_PRESS || type==GDK_BUTTON_RELEASE) {
        double x{},y{};gdk_event_get_position(raw,&x,&y);auto *surface=gdk_event_get_surface(raw);
        *events<<inde::persistence::json::serialize(O{{"type",type==GDK_BUTTON_PRESS?"press":"release"},
          {"button",static_cast<std::int64_t>(gdk_button_event_get_button(raw))},{"x",x},{"y",y},
          {"mask",static_cast<std::int64_t>(gdk_event_get_modifier_state(raw))},
          {"surface",static_cast<std::int64_t>(GDK_IS_X11_SURFACE(surface)?gdk_x11_surface_get_xid(surface):0)}})<<std::endl;
      }
      return false;
    },false);
    main->add_controller(controller);
    poll=Glib::signal_timeout().connect([&] {
      if(!main->gobj() || !GTK_IS_WINDOW(main->gobj()) || !main->get_visible())return false;
      O state{{"pid",static_cast<std::int64_t>(::getpid())},{"observer_tick",++ticks},
              {"file_task",inde::ui::ProjectFileTaskProbe::observe(*main)}};
      state["theme_dark"]=inde::ui::application_theme_is_dark();
      auto *main_surface=gtk_native_get_surface(GTK_NATIVE(main->gobj()));
      auto *seat=gdk_display_get_default_seat(gtk_widget_get_display(GTK_WIDGET(main->gobj())));
      auto *pointer=gdk_seat_get_pointer(seat);double px{},py{};GdkModifierType mask{};
      const bool over=gdk_surface_get_device_position(main_surface,pointer,&px,&py,&mask);
      double native_x{},native_y{};gtk_native_get_surface_transform(GTK_NATIVE(main->gobj()),&native_x,&native_y);
      auto *picked=gtk_widget_pick(GTK_WIDGET(main->gobj()),px-native_x,py-native_y,GTK_PICK_DEFAULT);
      V::Array pick_path;
      for(auto *w=picked;w;w=gtk_widget_get_parent(w)) {
        std::string caption;
        if(GTK_IS_BUTTON(w)){const auto *t=gtk_button_get_label(GTK_BUTTON(w));if(t)caption=t;}
        pick_path.emplace_back(O{{"name",gtk_widget_get_name(w)},{"label",caption}});
      }
      state["pointer"]=O{{"x",px},{"y",py},{"over",over},{"path",pick_path}};

      V::Array focus_path;
      for (auto *focus = gtk_root_get_focus(GTK_ROOT(main->gobj())); focus;
           focus = gtk_widget_get_parent(focus)) {
        focus_path.emplace_back(O{{"name",gtk_widget_get_name(focus)},
                                  {"type",G_OBJECT_TYPE_NAME(focus)}});
      }
      state["focus_path"] = std::move(focus_path);
      if (auto *native=gtk_widget_get_native(GTK_WIDGET(main->gobj()))) {
        auto *surface=gtk_native_get_surface(native);
        if(surface && GDK_IS_X11_SURFACE(surface))
          state["window"]=static_cast<std::int64_t>(gdk_x11_surface_get_xid(surface));
        double tx=0,ty=0;gtk_native_get_surface_transform(native,&tx,&ty);
        state["surface_offset_x"]=tx;state["surface_offset_y"]=ty;
      }
      state["viewport_pending"]=false;
      const bool fast_observer=g_strcmp0(g_getenv("INDE_PROBE_FAST"),"1")==0;
      if(fast_observer) {
        std::function<Gtk::TextView *(Gtk::Widget &)> source=[&](Gtk::Widget &w)->Gtk::TextView *{
          if(w.get_name()=="writing-text-editor")return dynamic_cast<Gtk::TextView *>(&w);
          for(auto *c=w.get_first_child();c;c=c->get_next_sibling())if(auto *v=source(*c))return v;
          return nullptr;
        };
        if(auto *view=source(*main)) {
          const auto b=view->get_buffer();state["content"]=b->get_text().raw();
          state["cursor"]=b->get_iter_at_mark(b->get_insert()).get_offset();
          state["bound"]=b->get_iter_at_mark(b->get_selection_bound()).get_offset();
        }
      }
      std::optional<graphene_rect_t> sheet_area;
      std::int64_t culled_units{},skipped_unmapped{};
      state["probe_fast"]=fast_observer;
      V::Array controls,labels;
      std::function<void(Gtk::Widget &)> visit=[&](Gtk::Widget &w) {
        if(fast_observer && !w.get_mapped()){++skipped_unmapped;return;}
        if(fast_observer && w.get_name()=="native-sheet-scroll") {
          graphene_rect_t b{};if(gtk_widget_compute_bounds(w.gobj(),GTK_WIDGET(main->gobj()),&b))sheet_area=b;
        }
        if(fast_observer && sheet_area && w.get_name().raw().starts_with("native-reading-unit-")) {
          graphene_rect_t b{};
          if(!w.get_mapped() || !gtk_widget_compute_bounds(w.gobj(),GTK_WIDGET(main->gobj()),&b) ||
              b.origin.y+b.size.height<sheet_area->origin.y || b.origin.y>sheet_area->origin.y+sheet_area->size.height){++culled_units;return;}
        }
        if(g_object_get_data(G_OBJECT(w.gobj()),"inde-view-preserving") || g_object_get_data(G_OBJECT(w.gobj()),"inde-view-revealing"))state["viewport_pending"]=true;
        std::string label;
        if(auto *message=dynamic_cast<Gtk::Label *>(&w);message && message->get_mapped() && !message->get_text().empty())labels.emplace_back(message->get_text().raw());
        if(auto *b=dynamic_cast<Gtk::Button *>(&w)) {
          label=b->get_label();
          if(!g_object_get_data(G_OBJECT(b->gobj()),"inde-probe-clicks-armed")) {
            g_object_set_data(G_OBJECT(b->gobj()),"inde-probe-clicks-armed",GINT_TO_POINTER(1));
            g_signal_connect(b->gobj(),"clicked",G_CALLBACK(+[](GtkButton *button,gpointer){
              const auto count=GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(button),"inde-probe-clicks"));
              g_object_set_data(G_OBJECT(button),"inde-probe-clicks",GUINT_TO_POINTER(count+1));
            }),nullptr);
          }

          if(label.empty()) {
            std::function<void(GtkWidget *)> text=[&](GtkWidget *v) {
              if(GTK_IS_LABEL(v) && label.empty())label=gtk_label_get_text(GTK_LABEL(v));
              for(auto *c=gtk_widget_get_first_child(v);c;c=gtk_widget_get_next_sibling(c))text(c);
            };
            text(w.gobj());
          }
        }
        if(auto *b=dynamic_cast<Gtk::CheckButton *>(&w))label=b->get_label();
        if(auto *b=dynamic_cast<Gtk::MenuButton *>(&w))label=b->get_label();
        if(auto *e=dynamic_cast<Gtk::Expander *>(&w))label=e->get_label();
        const auto name=w.get_name().raw();
        const bool popup_label=GTK_IS_LABEL(w.gobj()) && GTK_IS_POPOVER(gtk_widget_get_native(w.gobj()));
        if(popup_label)label=gtk_label_get_text(GTK_LABEL(w.gobj()));
        if(name.starts_with("native-") || name.starts_with("project-file-history-") || name.starts_with("growth-") || name.starts_with("comments-") || name.starts_with("narrative-"))if(auto *l=dynamic_cast<Gtk::Label *>(&w))label=l->get_text();
        if(!label.empty() || dynamic_cast<Gtk::Entry *>(&w) || dynamic_cast<Gtk::SpinButton *>(&w) ||
           dynamic_cast<Gtk::ComboBoxText *>(&w) || dynamic_cast<inde::ui::SemanticChoice *>(&w) || name.starts_with("native-") || name=="project-file-state" || name.starts_with("project-file-history-") ||
           name.starts_with("inline-") || name.starts_with("editor-") || name.starts_with("specialty-") || name.starts_with("narrative-") || name.starts_with("writing-paragraph-")) {
          graphene_rect_t bounds{};
          auto *coordinate_root=GTK_WIDGET(main->gobj());
          auto *native=gtk_widget_get_native(w.gobj());
          GdkSurface *popup_surface=nullptr;
          if(native && GTK_IS_POPOVER(native)) {
            coordinate_root=GTK_WIDGET(native);
            popup_surface=gtk_native_get_surface(native);
          }
          const bool placed=gtk_widget_compute_bounds(w.gobj(),coordinate_root,&bounds);
          O c{{"name",name},{"label",label},{"mapped",w.get_mapped()},
              {"sensitive",bool(gtk_widget_is_sensitive(w.gobj()))},
              {"focus",w.is_focus()},{"selected",w.has_css_class("inde-native-selected")}};
          if(GTK_IS_BUTTON(w.gobj()))c["clicks"]=static_cast<std::int64_t>(GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(w.gobj()),"inde-probe-clicks")));
          if(auto *scroll=dynamic_cast<Gtk::ScrolledWindow *>(&w)) {
            c["scroll_y"]=scroll->get_vadjustment()->get_value();c["scroll_x"]=scroll->get_hadjustment()->get_value();
            c["upper"]=scroll->get_vadjustment()->get_upper();c["page"]=scroll->get_vadjustment()->get_page_size();
          }
          GdkRGBA ink{};
#if GTK_CHECK_VERSION(4,10,0)
          gtk_widget_get_color(w.gobj(),&ink);
#else
          gtk_style_context_get_color(gtk_widget_get_style_context(w.gobj()),&ink);
#endif
          c["ink"]=V::Array{double(ink.red),double(ink.green),double(ink.blue),double(ink.alpha)};
          for (const auto *direction : {"before", "after", "left", "right"})
            if (w.has_css_class(std::string("reading-drop-")+direction)) c["drop"]=direction;
          if(name.starts_with("writing-paragraph-"))
            c["instance"]=std::to_string(reinterpret_cast<std::uintptr_t>(&w));
          if(auto *v=dynamic_cast<Gtk::TextView *>(&w)) {
            if(name=="native-comic-text" || name.starts_with("semantic-") || name.starts_with("inline-"))c["value"]=v->get_buffer()->get_text().raw();
            if(const auto *hint=static_cast<const char *>(g_object_get_data(G_OBJECT(v->gobj()),"inde-semantic-hover")))c["hover"]=std::string(hint);
            if(fast_observer && name.starts_with("writing-paragraph-") && placed) {
              Gdk::Rectangle last;v->get_iter_location(v->get_buffer()->end(),last);c["text_bottom"]=last.get_y()+last.get_height();c["local_scroll_y"]=v->get_vadjustment()->get_value();
              Gdk::Rectangle caret;v->get_iter_location(v->get_buffer()->get_iter_at_mark(v->get_buffer()->get_insert()),caret);
              int wx{},wy{};v->buffer_to_window_coords(Gtk::TextWindowType::WIDGET,caret.get_x(),caret.get_y(),wx,wy);
              c["caret"]=O{{"x",double(bounds.origin.x)+wx},{"y",double(bounds.origin.y)+wy},{"height",caret.get_height()}};
              v->get_iter_location(v->get_buffer()->begin(),caret);
              v->buffer_to_window_coords(Gtk::TextWindowType::WIDGET,caret.get_x(),caret.get_y(),wx,wy);
              c["origin_y"]=double(bounds.origin.y)+wy;
            }
            const auto j=v->get_justification();
            c["justification"]= j==Gtk::Justification::CENTER ? "center" :
                j==Gtk::Justification::RIGHT ? "right" : j==Gtk::Justification::FILL ? "justify" : "left";
          }
          if(auto *b=dynamic_cast<Gtk::ToggleButton *>(&w))c["active"]=b->get_active();
          if(auto *e=dynamic_cast<Gtk::Expander *>(&w)) {
            c["role"]="expander";c["active"]=e->get_expanded();
          }
          if(auto *entry=dynamic_cast<Gtk::Entry *>(&w)) {
            c["role"]="entry";c["value"]=entry->get_text().raw();
          }
          if(auto *spin=dynamic_cast<Gtk::SpinButton *>(&w)) {
            c["role"]="spin";c["value"]=spin->get_value();
          }
          if(auto *choice=dynamic_cast<inde::ui::SemanticChoice *>(&w)) {
            c["value"]=choice->get_active_id().raw();c["popup"]=choice->popup_visible();
            V::Array options;for(const auto &v:choice->options())options.emplace_back(O{{"label",v.label},{"id",v.id}});
            c["options"]=std::move(options);
          }
          if(auto *choice=dynamic_cast<Gtk::ComboBoxText *>(&w)) {
            c["value"]=choice->get_active_id().raw();
            c["popup"]=bool(choice->property_popup_shown().get_value());
            V::Array options;
            const auto model=choice->get_model();
            if(model)for(const auto &row:model->children()) {
              Glib::ustring caption,id;row.get_value(0,caption);row.get_value(1,id);
              options.emplace_back(O{{"label",caption.raw()},{"id",id.raw()}});
              if(options.size()>2000)break;
            }
            c["options"]=std::move(options);
          }
          if(placed) {
            double surface_x=0,surface_y=0;
            gtk_native_get_surface_transform(GTK_NATIVE(coordinate_root),&surface_x,&surface_y);
            if(popup_surface && GDK_IS_X11_SURFACE(popup_surface))
              c["window"]=static_cast<std::int64_t>(gdk_x11_surface_get_xid(popup_surface));
            auto *picked=gtk_widget_pick(coordinate_root,
                bounds.origin.x+bounds.size.width/2,
                bounds.origin.y+bounds.size.height/2,GTK_PICK_DEFAULT);
            c["hittable"]=bool(picked &&
                (picked==w.gobj() || gtk_widget_is_ancestor(picked,w.gobj()) ||
                 (popup_label && picked!=coordinate_root && gtk_widget_is_ancestor(w.gobj(),picked))));
            c["x"]=static_cast<std::int64_t>(std::lround(bounds.origin.x+surface_x));
            c["y"]=static_cast<std::int64_t>(std::lround(bounds.origin.y+surface_y));
            c["width"]=static_cast<std::int64_t>(std::lround(bounds.size.width));
            c["height"]=static_cast<std::int64_t>(std::lround(bounds.size.height));
          }
          controls.emplace_back(std::move(c));
        }
        if(name=="writing-text-editor") {
          const auto b=dynamic_cast<Gtk::TextView &>(w).get_buffer();
          state["content"]=b->get_text().raw();
          state["cursor"]=b->get_iter_at_mark(b->get_insert()).get_offset();
          state["bound"]=b->get_iter_at_mark(b->get_selection_bound()).get_offset();
        }
        if(name=="native-status")state["status"]=dynamic_cast<Gtk::Label &>(w).get_text().raw();
        for(auto *c=w.get_first_child();c;c=c->get_next_sibling())visit(*c);
      };
      visit(*main);
      if(auto *writing=locate<inde::ui::WritingWorkspace>(*main))
        state["composing"]=writing->composing_input();
      // Native file dialogs are separate GtkWindows, outside the app widget
      // tree. Observe their controls too, without setting chooser responses.
      auto *tops=gtk_window_get_toplevels();
      V::Array native_dialogs;
      for(guint n=0;n<g_list_model_get_n_items(tops);++n) {
        auto *top=GTK_WINDOW(g_list_model_get_item(tops,n));
        if(top!=GTK_WINDOW(main->gobj()) && gtk_widget_get_mapped(GTK_WIDGET(top))) {
          auto *surface=gtk_native_get_surface(GTK_NATIVE(top));
          const auto xid=GDK_IS_X11_SURFACE(surface)?gdk_x11_surface_get_xid(surface):0;
          auto *parent = gtk_window_get_transient_for(top);
          auto *parent_surface = parent ? gtk_native_get_surface(GTK_NATIVE(parent)) : nullptr;
          O dialog{
            {"window",static_cast<std::int64_t>(xid)},
            {"title",gtk_window_get_title(top) ? gtk_window_get_title(top) : ""},
            {"modal",bool(gtk_window_get_modal(top))},
            {"parent",static_cast<std::int64_t>(parent_surface && GDK_IS_X11_SURFACE(parent_surface)
                ? gdk_x11_surface_get_xid(parent_surface) : 0)}};
          if(GTK_IS_FILE_CHOOSER(top)) {
            const auto chooser=Glib::wrap(GTK_FILE_CHOOSER(top),true);
            if(const auto selected=chooser->get_file())
              dialog["selected_file"]=selected->get_path();
          }
          native_dialogs.emplace_back(std::move(dialog));
          std::function<void(GtkWidget *)> inspect=[&](GtkWidget *widget) {
            const char *caption=GTK_IS_BUTTON(widget)?gtk_button_get_label(GTK_BUTTON(widget)):nullptr;
            if(gtk_widget_get_mapped(widget) && ((caption && *caption) || GTK_IS_EDITABLE(widget))) {
              graphene_rect_t b{};
              if(gtk_widget_compute_bounds(widget,GTK_WIDGET(top),&b)) {
                double surface_x=0,surface_y=0;gtk_native_get_surface_transform(GTK_NATIVE(top),&surface_x,&surface_y);
                auto *hit=gtk_widget_pick(GTK_WIDGET(top),b.origin.x+b.size.width/2,b.origin.y+b.size.height/2,GTK_PICK_DEFAULT);
                O c{{"name",gtk_widget_get_name(widget)},{"label",caption?caption:""},
                    {"mapped",true},{"sensitive",bool(gtk_widget_is_sensitive(widget))},
                    {"focus",gtk_root_get_focus(GTK_ROOT(top)) == widget},
                    {"hittable",bool(hit && (hit==widget || gtk_widget_is_ancestor(hit,widget)))},
                    {"window",static_cast<std::int64_t>(xid)},
                    {"x",static_cast<std::int64_t>(std::lround(b.origin.x+surface_x))},
                    {"y",static_cast<std::int64_t>(std::lround(b.origin.y+surface_y))},
                    {"width",static_cast<std::int64_t>(std::lround(b.size.width))},
                    {"height",static_cast<std::int64_t>(std::lround(b.size.height))}};
                if(GTK_IS_EDITABLE(widget))c["value"]=gtk_editable_get_text(GTK_EDITABLE(widget));
                controls.emplace_back(std::move(c));
              }
            }
            for(auto *child=gtk_widget_get_first_child(widget);child;child=gtk_widget_get_next_sibling(child))inspect(child);
          };
          inspect(GTK_WIDGET(top));
        }
        g_object_unref(top);
      }
      state["native_dialogs"] = std::move(native_dialogs);
      if (auto *maps=locate<inde::ui::UnifiedCartographyWorkspace>(*main)) {
        O cartography{{"busy",maps->busy()},{"real",maps->real_map_visible()},
          {"selected",maps->selected_id()},{"placement",maps->placement_id()}};
        graphene_rect_t bounds{};
        if (gtk_widget_compute_bounds(GTK_WIDGET(maps->canvas().gobj()),GTK_WIDGET(main->gobj()),&bounds)) {
          cartography["canvas_x"]=static_cast<std::int64_t>(std::lround(bounds.origin.x));
          cartography["canvas_y"]=static_cast<std::int64_t>(std::lround(bounds.origin.y));
        }
        if (const auto *frame=maps->frame()) {
          cartography["error"]=frame->error;cartography["world"]=frame->world.id;
          cartography["longitude"]=frame->camera.center.longitude;
          cartography["latitude"]=frame->camera.center.latitude;
          cartography["zoom"]=frame->camera.zoom;
          for (const auto &item:frame->items)
            if (item.feature.id==maps->selected_id() && !item.screen_paths.empty() && !item.screen_paths[0].empty()) {
              cartography["vertex_x"]=item.screen_paths[0][0].x;
              cartography["vertex_y"]=item.screen_paths[0][0].y;
            }
        }
        state["cartography"]=std::move(cartography);
      }
      state["probe_culled_units"]=culled_units;state["probe_skipped_unmapped"]=skipped_unmapped;
      state["controls"]=std::move(controls);state["labels"]=std::move(labels);
      if(auto *objects=locate<inde::ui::ObjectDocumentEditor>(*main)) {
        state["document"]=inde::ui::ObjectNativeProbe::state(*objects).at("source_document");
        state["busy"]=inde::ui::ObjectNativeProbe::busy(*objects);
        state["tools_open"]=inde::ui::ObjectNativeProbe::tools_open(*objects);
        state["draft"]=inde::ui::ObjectNativeProbe::draft(*objects);
        state["error"]=inde::ui::ObjectNativeProbe::error(*objects);
        state["objects"]=inde::ui::ObjectNativeProbe::state(*objects);
        if(state.contains("cursor"))state["narrative"]=inde::ui::ObjectNativeProbe::narrative(*objects,static_cast<std::size_t>(state.at("cursor").as_integer()));
      }
      const auto tmp=state_file.string()+".tmp";
      {std::ofstream out(tmp);out<<inde::persistence::json::serialize(state)<<'\n';}
      std::filesystem::rename(tmp,state_file);
      return true;
    },100,Glib::PRIORITY_LOW);
  });
  const auto result=app->run();poll.disconnect();main.reset();return result;
}

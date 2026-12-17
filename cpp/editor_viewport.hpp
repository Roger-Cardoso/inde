#pragma once
#include <gtkmm.h>
#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <optional>
#include <vector>

namespace inde::ui {
// A reading anchor is a character in an identified paragraph, not a fraction
// of the document height. It survives reflow, headers and replaced widgets.
class EditorViewportContinuity final {
public:
  using Views=std::function<std::map<std::string,Gtk::TextView *>()>;
  struct Point {std::string id;int offset{};double y{};};
  struct Anchor {std::vector<Point> points;double x{},y{},top{};bool relative{};};
  using Lookup=std::function<Gtk::TextView *(const std::string &)>;
  EditorViewportContinuity(Gtk::Window &window,Gtk::ScrolledWindow &scroll,
                           Gtk::Widget &canvas,Views views,Lookup lookup)
      :window_(window),scroll_(scroll),canvas_(canvas),views_(std::move(views)),lookup_(std::move(lookup)) {
    changed_=scroll_.get_vadjustment()->signal_changed().connect([this]{
      if(!pending_ && !following_input_ && last_)start(*last_);
    });
    moved_=scroll_.get_vadjustment()->signal_value_changed().connect([this]{
      if(!pending_)if(auto value=capture())last_=std::move(value);
    });
    keys_=Gtk::EventControllerKey::create();keys_->set_propagation_phase(Gtk::PropagationPhase::CAPTURE);
    keys_->signal_key_pressed().connect([this](guint key,guint,Gdk::ModifierType mods){
      auto *focus=window_.get_focus();
      const bool text=focus && GTK_IS_TEXT_VIEW(focus->gobj()) && inside(focus->gobj());
      const bool navigation=key==GDK_KEY_Up || key==GDK_KEY_Down || key==GDK_KEY_Left || key==GDK_KEY_Right || key==GDK_KEY_Home || key==GDK_KEY_End || key==GDK_KEY_Page_Up || key==GDK_KEY_Page_Down;
      const auto command=mods&(Gdk::ModifierType::CONTROL_MASK|Gdk::ModifierType::ALT_MASK|Gdk::ModifierType::SUPER_MASK);
      if(text && (navigation || command==Gdk::ModifierType{} ||
          ((mods&Gdk::ModifierType::CONTROL_MASK)!=Gdk::ModifierType{} && (key==GDK_KEY_v || key==GDK_KEY_V))))navigate();
      else {following_input_=false;preserve();}
      return false;
    },false);window_.add_controller(keys_);
    pointer_=Gtk::GestureClick::create();pointer_->set_button(0);pointer_->set_propagation_phase(Gtk::PropagationPhase::CAPTURE);
    pointer_->signal_pressed().connect([this](int,double x,double y){
      auto *picked=gtk_widget_pick(GTK_WIDGET(window_.gobj()),x,y,GTK_PICK_DEFAULT);
      bool text=false,bar=false;
      for(auto *p=picked;p;p=gtk_widget_get_parent(p)) {
        if(GTK_IS_TEXT_VIEW(p) && inside(p))text=true;
        if(GTK_IS_SCROLLBAR(p) && gtk_widget_is_ancestor(p,GTK_WIDGET(scroll_.gobj())))bar=true;
      }
      if(bar){cancel();following_input_=false;last_.reset();}
      else if(text)navigate();else {following_input_=false;preserve();}
    });window_.add_controller(pointer_);
    wheel_=Gtk::EventControllerScroll::create();wheel_->set_flags(Gtk::EventControllerScroll::Flags::BOTH_AXES);
    wheel_->set_propagation_phase(Gtk::PropagationPhase::CAPTURE);
    wheel_->signal_scroll().connect([this](double,double){cancel();following_input_=false;return false;},false);
    scroll_.add_controller(wheel_);
  }
  ~EditorViewportContinuity() {
    cancel();changed_.disconnect();moved_.disconnect();
    if(window_.gobj() && GTK_IS_WINDOW(window_.gobj())){window_.remove_controller(keys_);window_.remove_controller(pointer_);}
    scroll_.remove_controller(wheel_);
  }
  void preserve() {if(!pending_ && !following_input_)if(auto value=capture())start(*value);}
  void navigate() {cancel();following_input_=true;}
  std::optional<Anchor> snapshot() const {
    auto result=pending_?pending_:capture();if(!result)result=last_;if(!result)return {};
    if(!result->relative) {
      for(auto &p:result->points)p.y-=result->top;
      result->relative=true;
    } else if(result->top==0) {
      graphene_rect_t area{};if(bounds(scroll_,area))result->top=area.origin.y;
    }
    return result;
  }
  void restore(const Anchor &value) {cancel();following_input_=false;start(value);}
  bool pending() const {return pending_.has_value();}
  bool follows_input() const {return following_input_;}
private:
  Gtk::Window &window_;Gtk::ScrolledWindow &scroll_;Gtk::Widget &canvas_;Views views_;Lookup lookup_;
  std::optional<Anchor> pending_,last_;
  sigc::connection changed_,moved_;
  Glib::RefPtr<Gtk::EventControllerKey> keys_;
  Glib::RefPtr<Gtk::GestureClick> pointer_;
  Glib::RefPtr<Gtk::EventControllerScroll> wheel_;
  guint tick_{};int frames_{},stable_{};bool following_input_{};
  bool inside(GtkWidget *w) const {return w==canvas_.gobj() || gtk_widget_is_ancestor(w,canvas_.gobj());}
  bool bounds(Gtk::Widget &w,graphene_rect_t &b) const {
    return window_.gobj() && GTK_IS_WINDOW(window_.gobj()) && w.get_mapped() &&
      gtk_widget_compute_bounds(w.gobj(),GTK_WIDGET(window_.gobj()),&b);
  }
  std::optional<Anchor> capture() const {
    graphene_rect_t area{};if(!bounds(scroll_,area) || area.size.height<=0)return {};
    struct Candidate {std::string id;Gtk::TextView *view;graphene_rect_t box;};std::vector<Candidate> candidates;
    for(const auto &[id,view]:views_()) {
      graphene_rect_t b{};if(!bounds(*view,b) || b.size.height<=0)continue;
      if(b.origin.y+b.size.height>area.origin.y && b.origin.y<area.origin.y+area.size.height &&
          b.origin.x+b.size.width>area.origin.x && b.origin.x<area.origin.x+area.size.width)candidates.push_back({id,view,b});
    }
    std::sort(candidates.begin(),candidates.end(),[](const auto &a,const auto &b){return a.box.origin.y<b.box.origin.y;});
    if(candidates.empty())return {};
    // Prefer an intact visible paragraph. For a paragraph taller than a page,
    // anchor the first visible character instead of its off-screen beginning.
    auto first=std::find_if(candidates.begin(),candidates.end(),[&](const auto &c){return c.box.origin.y>=area.origin.y+12;});
    if(first!=candidates.end())candidates.erase(candidates.begin(),first);
    Anchor result;result.top=area.origin.y;result.x=scroll_.get_hadjustment()->get_value();result.y=scroll_.get_vadjustment()->get_value();
    for(const auto &c:candidates) {
      int bx{},by{};c.view->window_to_buffer_coords(Gtk::TextWindowType::WIDGET,8,
          static_cast<int>(std::max(0.,double(area.origin.y)-c.box.origin.y+1)),bx,by);
      auto it=c.view->get_buffer()->begin();c.view->get_iter_at_location(it,bx,by);
      Gdk::Rectangle rect;c.view->get_iter_location(it,rect);
      int wx{},wy{};c.view->buffer_to_window_coords(Gtk::TextWindowType::WIDGET,rect.get_x(),rect.get_y(),wx,wy);
      result.points.push_back({c.id,it.get_offset(),double(c.box.origin.y)+wy});
      if(result.points.size()==3)break; // Adjacent identities survive removal of the first anchor.
    }
    return result;
  }
  static void set(const Glib::RefPtr<Gtk::Adjustment> &a,double value) {
    a->set_value(std::clamp(value,a->get_lower(),std::max(a->get_lower(),a->get_upper()-a->get_page_size())));
  }
  void cancel() {if(tick_){canvas_.remove_tick_callback(tick_);tick_=0;}pending_.reset();g_object_set_data(G_OBJECT(canvas_.gobj()),"inde-view-preserving",nullptr);}
  void start(const Anchor &anchor) {
    pending_=anchor;frames_=stable_=0;g_object_set_data(G_OBJECT(canvas_.gobj()),"inde-view-preserving",GINT_TO_POINTER(1));
    tick_=canvas_.add_tick_callback([this](const Glib::RefPtr<Gdk::FrameClock> &){
      if(!pending_ || !window_.gobj() || !GTK_IS_WINDOW(window_.gobj())){tick_=0;pending_.reset();g_object_set_data(G_OBJECT(canvas_.gobj()),"inde-view-preserving",nullptr);return false;}
      bool found=false;double delta=0;
      for(const auto &p:pending_->points) {
        auto *view=lookup_(p.id);if(!view)continue;
        graphene_rect_t b{};if(!bounds(*view,b) || b.size.height<=0 || b.size.width<=0)continue;
        const auto buffer=view->get_buffer();Gdk::Rectangle rect;
        view->get_iter_location(buffer->get_iter_at_offset(std::clamp(p.offset,0,buffer->get_char_count())),rect);
        graphene_rect_t area{};if(!bounds(scroll_,area))continue;
        const double wanted=p.y+(pending_->relative?area.origin.y:0.);
        int wx{},wy{};view->buffer_to_window_coords(Gtk::TextWindowType::WIDGET,rect.get_x(),rect.get_y(),wx,wy);
        delta=double(b.origin.y)+wy-wanted;found=true;break;
      }
      const auto a=scroll_.get_vadjustment();
      if(a->get_page_size()<=0){if(++frames_<60)return true;tick_=0;pending_.reset();g_object_set_data(G_OBJECT(canvas_.gobj()),"inde-view-preserving",nullptr);return false;}
      const auto before=a->get_value();set(a,found?before+delta:pending_->y);
      set(scroll_.get_hadjustment(),pending_->x);
      stable_=found && std::abs(a->get_value()-before)<.5?stable_+1:0;
      if(++frames_>=60 || (found && frames_>=(pending_->relative?6:3) && stable_>=3)) {
        tick_=0;pending_.reset();g_object_set_data(G_OBJECT(canvas_.gobj()),"inde-view-preserving",nullptr);last_=capture();return false;
      }
      return true;
    });
  }
};
} // namespace inde::ui

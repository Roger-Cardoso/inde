#pragma once
#include <gtkmm.h>
#include <algorithm>
#include <vector>
namespace inde::ui {
// A searchable choice inside the form: stable IDs without nested popup grabs.
class SemanticChoice final : public Gtk::Box {
public:
  struct Option {std::string id,label;};
  SemanticChoice():Gtk::Box(Gtk::Orientation::VERTICAL,4) {
    header_.set_hexpand(true);style_caption();append(header_);
    search_.set_placeholder_text("Pesquisar opções");body_.append(search_);
    scroll_.set_policy(Gtk::PolicyType::NEVER,Gtk::PolicyType::AUTOMATIC);
    scroll_.set_propagate_natural_height(true);scroll_.set_max_content_height(220);
    scroll_.set_child(rows_);body_.append(scroll_);
    pager_.append(previous_);pager_.append(count_);pager_.append(next_);body_.append(pager_);
    append(body_);body_.set_visible(false);
    header_.signal_toggled().connect([this]{
      const bool open=header_.get_active();body_.set_visible(open);
      g_object_set_data(G_OBJECT(gobj()),"inde-inline-choice-open",open?GINT_TO_POINTER(1):nullptr);
      if(open){page_=0;render();search_.grab_focus();}
    });
    search_.signal_search_changed().connect([this]{page_=0;render();});
    search_.signal_activate().connect([this]{if(!visible_.empty())accept(visible_.front());});
    previous_.signal_clicked().connect([this]{if(page_)--page_;render();});
    next_.signal_clicked().connect([this]{++page_;render();});
    auto keys=Gtk::EventControllerKey::create();keys->set_propagation_phase(Gtk::PropagationPhase::CAPTURE);
    keys->signal_key_pressed().connect([this](guint key,guint,Gdk::ModifierType mods){
      if((mods & (Gdk::ModifierType::CONTROL_MASK|Gdk::ModifierType::SHIFT_MASK|Gdk::ModifierType::ALT_MASK|Gdk::ModifierType::SUPER_MASK))!=Gdk::ModifierType{})return false;
      if(key==GDK_KEY_Escape && popup_visible()){header_.set_active(false);header_.grab_focus();return true;}
      if(key==GDK_KEY_Down && !popup_visible()){header_.set_active(true);return true;}
      if(!popup_visible() || buttons_.empty())return false;
      const auto at=std::find_if(buttons_.begin(),buttons_.end(),[](auto *b){return b->has_focus();});
      if(key==GDK_KEY_Down){if(at==buttons_.end())buttons_.front()->grab_focus();else if(at+1!=buttons_.end())(*(at+1))->grab_focus();return true;}
      if(key==GDK_KEY_Up && at!=buttons_.end()){if(at!=buttons_.begin())(*(at-1))->grab_focus();else search_.grab_focus();return true;}
      return false;
    },false);add_controller(keys);
  }
  void append(const Glib::ustring &id,const Glib::ustring &label){options_.push_back({id.raw(),label.raw()});}
  void remove_all(){header_.set_active(false);options_.clear();selected_=-1;header_.set_label("Escolher ▾");style_caption();}
  void set_active(int index){
    const bool changed=index!=selected_;selected_=index;
    header_.set_label(index>=0 && static_cast<std::size_t>(index)<options_.size()?options_[static_cast<std::size_t>(index)].label+" ▾":"Escolher ▾");
    style_caption();
    if(changed)changed_.emit();
  }
  bool set_active_id(const Glib::ustring &id){
    const auto at=std::find_if(options_.begin(),options_.end(),[&](const auto &v){return v.id==id.raw();});
    if(at==options_.end())return false;
    set_active(static_cast<int>(at-options_.begin()));return true;
  }
  Glib::ustring get_active_id() const{return selected_>=0 && static_cast<std::size_t>(selected_)<options_.size()?options_[static_cast<std::size_t>(selected_)].id:std::string();}
  const std::vector<Option> &options() const{return options_;}
  sigc::signal<void()> &signal_changed(){return changed_;}
  bool popup_visible() const{return header_.get_active();}
private:
  using Gtk::Box::append;
  std::vector<Option> options_;
  std::vector<Gtk::Button *> buttons_;
  std::vector<std::size_t> visible_;
  int selected_=-1;
  std::size_t page_{};
  Gtk::ToggleButton header_{"Escolher ▾"};
  Gtk::Box body_{Gtk::Orientation::VERTICAL,4},rows_{Gtk::Orientation::VERTICAL,2},pager_{Gtk::Orientation::HORIZONTAL,5};
  Gtk::SearchEntry search_;
  Gtk::ScrolledWindow scroll_;
  Gtk::Button previous_{"Anteriores"},next_{"Próximas"};
  Gtk::Label count_;
  sigc::signal<void()> changed_;
  void accept(std::size_t index){set_active(static_cast<int>(index));header_.set_active(false);header_.grab_focus();}
  void style_caption(){
    if(auto *label=dynamic_cast<Gtk::Label *>(header_.get_child())){
      label->set_wrap(true);label->set_wrap_mode(Pango::WrapMode::WORD_CHAR);label->set_max_width_chars(60);label->set_xalign(0);
    }
  }
  void render(){
    if(!popup_visible())return;
    // Move focus away from an old row before replacing a filtered page.
    if(std::any_of(buttons_.begin(),buttons_.end(),[](auto *b){return b->has_focus();}))search_.grab_focus();
    buttons_.clear();visible_.clear();while(auto *child=rows_.get_first_child())rows_.remove(*child);
    const auto query=search_.get_text().casefold();std::vector<std::size_t> found;
    for(std::size_t i=0;i<options_.size();++i)if(query.empty() || Glib::ustring(options_[i].label).casefold().find(query)!=Glib::ustring::npos)found.push_back(i);
    constexpr std::size_t limit=50;
    if(page_*limit>=found.size())page_=0;
    for(std::size_t at=page_*limit;at<std::min(found.size(),(page_+1)*limit);++at){
      const auto index=found[at];auto *button=Gtk::make_managed<Gtk::Button>(options_[index].label);
      auto *caption=Gtk::make_managed<Gtk::Label>(options_[index].label);
      caption->set_wrap(true);caption->set_wrap_mode(Pango::WrapMode::WORD_CHAR);caption->set_max_width_chars(60);caption->set_xalign(0);button->set_child(*caption);
      button->set_halign(Gtk::Align::FILL);if(static_cast<int>(index)==selected_)button->add_css_class("suggested-action");
      button->signal_clicked().connect([this,index]{accept(index);});
      rows_.append(*button);buttons_.push_back(button);visible_.push_back(index);
    }
    previous_.set_sensitive(page_>0);next_.set_sensitive((page_+1)*limit<found.size());
    count_.set_text(std::to_string(found.size())+" opções");pager_.set_visible(found.size()>limit);
    if(found.empty()){auto *label=Gtk::make_managed<Gtk::Label>("Nenhuma opção encontrada");rows_.append(*label);}
    int minimum{},natural{},baseline{},natural_baseline{};
    rows_.measure(Gtk::Orientation::VERTICAL,std::max(200,get_width()),minimum,natural,baseline,natural_baseline);
    scroll_.set_min_content_height(std::clamp(minimum,40,220));
  }
};
} // namespace inde::ui

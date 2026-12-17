#pragma once
#include "inde/application/project_service.hpp"
#include "inde/project/semantic_editor.hpp"
#include "inde/project/manifest.hpp"
#include "inde/ui/author_diagnostics.hpp"
#include "semantic_choice.hpp"
#include <gtkmm.h>
namespace inde::ui {
class SemanticNamePicker final : public Gtk::Box {
public:
  SemanticNamePicker(application::ProjectService &service, const std::string &key)
      : Gtk::Box(Gtk::Orientation::VERTICAL, 5), service_(service) {
    owner_=service_.current()?service_.current()->manifest().project_id:"";
    name_.set_name("semantic-name-"+key);
    alias_.set_name("semantic-new-alias-"+key);
    add_.set_name("semantic-add-alias-"+key);
    name_.set_hexpand(true);
    name_.signal_changed().connect([this]{if(!choosing_)changed_.emit();});
    auto *row=Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL,6);
    row->append(*Gtk::make_managed<Gtk::Label>("Nome nesta marcação"));row->append(name_);append(*row);
    alias_.set_placeholder_text("Novo pseudônimo deste elemento");alias_.set_hexpand(true);
    auto *line=Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL,6);
    line->append(alias_);line->append(add_);append(*line);
    message_.set_wrap(true);message_.set_xalign(0);append(message_);set_sensitive(false);
    add_.signal_clicked().connect([this] {
      try {
        guard();
        if(entity_.empty())throw std::runtime_error("Escolha o elemento primeiro");
        project::EntityAlias value;value.entity_id=entity_;value.name=alias_.get_text().raw();value.kind="nickname";
        const auto saved=service_.worldbuilding().save_alias(value);
        choose(entity_);name_.set_active_id(saved.id);alias_.set_text("");
        message_.set_text("Pseudônimo adicionado à ficha. O cadastro permanece mesmo se a marcação for cancelada.");
      }catch(const std::exception &e){message_.set_text(author::diagnostic(e.what()));}
    });
  }
  void choose(const std::string &entity,
              std::optional<project::SemanticEntityName> old={}) {
    guard();
    choosing_=true;
    entity_=entity;fallback_=std::move(old);name_.remove_all();
    const auto record=service_.narrative().entity(entity);
    if(!record)throw std::runtime_error("Elemento indisponível; identidade preservada");
    canonical_=record->name;
    name_.append("canonical",record->name+" · nome principal");
    bool found=false;
    for(const auto &a:service_.worldbuilding().aliases(entity)) {
      name_.append(a.id,a.name+" · pseudônimo / nome alternativo");
      found |= fallback_ && a.id==fallback_->alias;
    }
    if(fallback_ && !fallback_->alias.empty() && !found)
      name_.append(fallback_->alias,fallback_->label+" · nome preservado; retirado da ficha");
    name_.set_active_id(fallback_ && !fallback_->alias.empty()?fallback_->alias:"canonical");
    set_sensitive(true);message_.set_text("Identidade da ficha: "+record->name);choosing_=false;
  }
  sigc::signal<void()> &signal_choice_changed(){return changed_;}
  project::SemanticEntityName choice(const std::string &field) const {
    guard();
    const auto record=service_.narrative().entity(entity_);
    if(!record)throw std::runtime_error("Elemento removido; reabra a escolha");
    const auto alias=name_.get_active_id().raw();
    if(alias=="canonical")return {field,entity_,"",record->name};
    for(const auto &a:service_.worldbuilding().aliases(entity_))
      if(a.id==alias)return {field,entity_,a.id,a.name};
    if(fallback_ && fallback_->alias==alias)return {field,entity_,alias,fallback_->label};
    throw std::runtime_error("Nome alternativo indisponível; escolha novamente");
  }
private:
  application::ProjectService &service_;
  std::string entity_,canonical_,owner_;
  void guard() const {
    if(!service_.current() || service_.current()->manifest().project_id!=owner_)
      throw std::runtime_error("O Projeto mudou; reabra a escolha de nome");
  }
  std::optional<project::SemanticEntityName> fallback_;
  SemanticChoice name_;
  Gtk::Entry alias_;
  Gtk::Button add_{"Adicionar pseudônimo à ficha"};
  Gtk::Label message_;
  bool choosing_{};
  sigc::signal<void()> changed_;
};
} // namespace inde::ui

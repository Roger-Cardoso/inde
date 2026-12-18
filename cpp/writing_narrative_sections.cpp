#include "inde/ui/writing_workspace.hpp"
#include "inde/ui/overlay_dialog.hpp"
#include "inde/application/narrative_sections.hpp"
#include "inde/application/text_semantic_service.hpp"
#include "object_native_ui.hpp"
#include "inde/ui/application_theme.hpp"
#include <algorithm>
#include <memory>
#include <stdexcept>
#include <tuple>
namespace inde::ui {
namespace {
using Fields=std::array<project::NarrativeField,3>;
void dispose(OverlayDialog *dialog) {
  dialog->hide();
  Glib::signal_idle().connect_once([dialog]{delete dialog;});
}
Gtk::Label *note(Gtk::Box &box,const std::string &text) {
  auto *label=Gtk::make_managed<Gtk::Label>(text);
  label->set_xalign(0);label->set_wrap(true);label->set_max_width_chars(80);box.append(*label);return label;
}
}
void WritingWorkspace::build_narrative_sections() {
  narrative_bar_.set_orientation(Gtk::Orientation::VERTICAL);
  narrative_bar_.set_name("narrative-bar");
  narrative_context_.set_name("narrative-context");
  narrative_context_.set_xalign(0);narrative_context_.set_wrap(true);narrative_context_.set_selectable(true);
  narrative_context_.set_max_width_chars(95);
  narrative_bar_.append(narrative_context_);
  editor_page_.insert_child_after(narrative_bar_,editor_toolbar_);
  narrative_bar_.set_visible(false);
  // One idle refresh coalesces insert/delete/selection notifications. Pure
  // cursor motion reuses the index, with no body capture or database access.
  editor_.get_buffer()->signal_changed().connect([this]{narrative_index_.reset();refresh_narrative_sections();});
}
void WritingWorkspace::refresh_narrative_sections() {
  narrative_bar_.set_visible(false); // Context is edited in the document headers.
  if(!current_document_) {
    if(narrative_highlight_) {
      auto b=editor_.get_buffer();b->remove_tag(narrative_highlight_,b->begin(),b->end());
    }
    return;
  }
  if(narrative_idle_.connected()) return;
  narrative_idle_=Glib::signal_idle().connect(sigc::track_obj([this] {
    if(!current_document_ || loading_editor_ || restoring_undo_) return false;
    try {
      auto buffer=editor_.get_buffer();
      const bool rebuild=!narrative_index_ || narrative_document_!=current_document_->id || narrative_epoch_!=edit_epoch_ || narrative_revision_!=edit_revision_;
      if(rebuild) {
        narrative_index_.emplace(capture_anchors(),current_document_->semantics);
        narrative_document_=current_document_->id;narrative_epoch_=edit_epoch_;narrative_revision_=edit_revision_;
      }
      if(rebuild || narrative_highlight_visible_!=!editor_clean_reading_.get_active()) {
        narrative_highlight_visible_=!editor_clean_reading_.get_active();
        const bool has_passage=narrative_highlight_visible_ && std::any_of(
          narrative_index_->sections().begin(),narrative_index_->sections().end(),
          [](const auto &s){return s.passage && s.resolved && s.start<s.end;});
        // Ordinary sections need headers/rails, not a full-buffer tag change.
        // Avoid invalidating every paragraph's tag projection on every edit.
        if(has_passage || narrative_highlight_) {
        if(!narrative_highlight_) {
          narrative_highlight_=buffer->create_tag("inde-narrative-context");
          narrative_highlight_->property_background()=application_theme_is_dark()?"#58421d":"#FFE2A6";narrative_highlight_->property_foreground()=application_theme_is_dark()?"#fff0c2":"#382600";narrative_highlight_->set_priority(0);
        }
        buffer->remove_tag(narrative_highlight_,buffer->begin(),buffer->end());
        for(const auto &s:narrative_index_->sections()) if(narrative_highlight_visible_ && s.passage && s.resolved && s.start<s.end)
          buffer->apply_tag(narrative_highlight_,buffer->get_iter_at_offset(static_cast<int>(s.start)),buffer->get_iter_at_offset(static_cast<int>(s.end)));
        }
      }
      if(rebuild && object_editor_)object_editor_->set_narrative_sections(*narrative_index_);
      const auto position=static_cast<std::size_t>(buffer->get_iter_at_mark(buffer->get_insert()).get_offset());
      if(object_editor_)object_editor_->set_narrative_cursor(position);
      std::string text="Ctrl+Enter: nova seção · Ctrl+Alt+Enter: subseção · Ctrl+Shift+Enter: encerrar · Edite o cabeçalho diretamente";
      narrative_context_.set_text(text);
    } catch(const std::exception &e) {narrative_context_.set_text(e.what());}
    return false;
  },*this));
}
void WritingWorkspace::start_narrative_section(bool nested) {
  try {
    require_completed_composition();commit_undo_group();
    if(!active_visibility_id_.empty())throw std::runtime_error("Use a vista completa para iniciar uma seção.");
    apply_edit_transaction(application::start_narrative_section(capture_edit_state(),nested),"Iniciar seção pela escrita");
    narrative_index_.reset();refresh_narrative_sections();
    editor_clean_reading_.set_active(false);
    settle_common_sheet_focus(capture_edit_state().selection);
  }catch(const std::exception &e){signal_status_message_.emit(e.what());}
}
void WritingWorkspace::preview_narrative_structure(const std::string &id,bool merge) {
  try {
    require_completed_composition();commit_undo_group();
    if(!current_document_ || !active_visibility_id_.empty())throw std::runtime_error("Abra a vista completa para reorganizar as seções.");
    const auto before=capture_edit_state();
    if(before.selection.cursor!=before.selection.bound)throw std::runtime_error("Posicione o cursor sem selecionar texto antes de dividir ou unir.");
    const project::NarrativeIndex index(before.document.anchors,before.document.semantics);
    const auto it=std::find_if(index.sections().begin(),index.sections().end(),[&](const auto &s){return s.id==id;});
    if(it==index.sections().end())throw std::runtime_error("A seção foi retirada.");
    const auto first=*it;std::string second;
    if(merge) {
      std::vector<const project::NarrativeSection *> siblings;
      for(const auto &s:index.sections())if(s.parent==first.parent)siblings.push_back(&s);
      std::sort(siblings.begin(),siblings.end(),[](auto *a,auto *b){return std::tie(a->start,a->end,a->id)<std::tie(b->start,b->end,b->id);});
      const auto p=std::find(siblings.begin(),siblings.end(),&*it);
      if(p==siblings.end() || std::next(p)==siblings.end())throw std::runtime_error("Esta é a última seção deste nível.");
      second=(*std::next(p))->id;
    }
    auto *dialog=new OverlayDialog(merge?"Unir seções — prévia":"Dividir seção — prévia",*owner_window(),true);
    dialog->set_secondary_text("A prosa permanece idêntica. Revise o contexto antes de confirmar; Cancelar não altera o manuscrito.");
    dialog->add_button("Cancelar",Gtk::ResponseType::CANCEL);
    dialog->add_button("Confirmar organização",Gtk::ResponseType::ACCEPT);
    auto *box=dialog->get_content_area();
    auto *policy=Gtk::make_managed<Gtk::CheckButton>(merge?"Conservar o contexto da segunda como passagem interna":"Conservar o contexto nas duas partes");
    policy->set_name("narrative-structure-preserve");
    auto *alternative=Gtk::make_managed<Gtk::CheckButton>(merge?"Aplicar o contexto da primeira à segunda":"Segunda parte herda do pai");
    alternative->set_name("narrative-structure-inherit");alternative->set_group(*policy);
    policy->set_active(true);box->append(*policy);box->append(*alternative);
    auto *objects=Gtk::make_managed<Gtk::CheckButton>("Atribuir os objetos próprios à segunda parte");
    objects->set_name("narrative-split-objects");objects->set_visible(!merge && !first.objects.empty());box->append(*objects);
    auto *summary=note(*box,"");summary->set_name("narrative-structure-summary");
    const auto epoch=edit_epoch_,revision=edit_revision_;const auto document=before.document.id;
    const auto draft=[before,id,second,merge,policy,objects] {
      return merge?application::merge_narrative_sections(before.document,id,second,
        policy->get_active()?application::NarrativeMergePolicy::PreserveTransition:application::NarrativeMergePolicy::AdoptFirst):
        application::split_narrative_section(before.document,id,before.selection.cursor,policy->get_active(),objects->get_active());
    };
    const auto describe=[](const project::NarrativeIndex &in,const project::NarrativeSection &s) {
      std::array<std::string,3> values{};std::array<bool,3> set{};auto p=&s;
      while(p) {
        for(std::size_t i=0;i<3;++i)if(!set[i] && p->fields[i].local){values[i]=p->fields[i].text;set[i]=true;}
        const auto parent=std::find_if(in.sections().begin(),in.sections().end(),[&](const auto &v){return v.id==p->parent;});
        p=parent==in.sections().end()?nullptr:&*parent;
      }
      return "POV: "+values[0]+" · Tempo: "+values[1]+" · Lugar: "+values[2];
    };
    const auto refresh=[=] {
      try {
        const auto candidate=draft();const project::NarrativeIndex next(candidate.anchors,candidate.semantics);
        std::string text=first.name+"\nAntes: "+describe(index,first);
        if(merge) {
          const auto original=std::find_if(index.sections().begin(),index.sections().end(),[&](const auto &s){return s.id==second;});
          text+="\nSegunda seção: "+original->name+"\nAntes: "+describe(index,*original);
          text+=policy->get_active()?"\nDepois: uma seção com a segunda preservada como passagem interna. Valores herdados que mudariam serão fixados nessa passagem.":"\nDepois: o segundo agrupamento será retirado. Filhos e objetos passam à primeira; campos locais dos filhos permanecem.";
        }else text+=std::string("\nDepois: duas seções irmãs. O nome da primeira permanece; a segunda se chama Continuação. Filhos à direita passam à segunda.\nObjetos próprios: ")+std::to_string(first.objects.size())+(objects->get_active()?" na segunda parte.":" na primeira parte.");
        // Resolve against the candidate hierarchy, including a preserved passage.
        const auto c=next.at(first.start);
        const auto second_position=merge?std::find_if(index.sections().begin(),index.sections().end(),[&](const auto &s){return s.id==second;})->start:before.selection.cursor;
        const auto second_context=next.at(second_position);
        text+="\nContexto na primeira: "+c.values[0]+" · "+c.values[1]+" · "+c.values[2];
        text+="\nContexto no início da segunda parte: "+second_context.values[0]+" · "+second_context.values[1]+" · "+second_context.values[2];
        for(const auto &s:next.sections()) {
          const auto previous=std::find_if(index.sections().begin(),index.sections().end(),[&](const auto &v){return v.id==s.id;});
          if(previous!=index.sections().end() && describe(index,*previous)!=describe(next,s)) {
            text+="\nContexto alterado em “"+s.name+"”: "+describe(index,*previous)+" → "+describe(next,s);
          }
        }
        text+="\nDesfazer restaura os agrupamentos anteriores. Nenhum caractere ou posição gráfica é alterado.";
        summary->set_text(text);
      }catch(const std::exception &e){summary->set_text(e.what());}
    };
    policy->signal_toggled().connect(refresh);objects->signal_toggled().connect(refresh);refresh();
    dialog->signal_response().connect([=,this](int response) {
      if(response!=Gtk::ResponseType::ACCEPT){dialog->hide();return;}
      try {
        if(!current_document_ || current_document_->id!=document || edit_epoch_!=epoch || edit_revision_!=revision)
          throw std::runtime_error("O Documento mudou; cancele e refaça a prévia antes de aplicar.");
        auto after=before;after.document=draft();
        apply_edit_transaction(std::move(after),merge?"Unir Seções Narrativas":"Dividir Seção Narrativa");
        narrative_index_.reset();refresh_narrative_sections();dialog->hide();focus_common_sheet();
      }catch(const std::exception &e){summary->set_text(e.what());dialog->keep_open_on_response();}
    });
    dialog->present();
  }catch(const std::exception &e){signal_status_message_.emit(e.what());}
}
void WritingWorkspace::edit_narrative_section(bool passage,const std::string &id) {
  if(!current_document_) return;
  try {
    require_completed_composition();commit_undo_group();
    if(!active_visibility_id_.empty()) throw std::runtime_error("Escolha a vista completa para definir limites de uma seção.");
    const auto before=capture_edit_state();
    const project::NarrativeIndex index(before.document.anchors,before.document.semantics);
    const auto old=std::find_if(index.sections().begin(),index.sections().end(),[&](const auto &s){return s.id==id;});
    const auto start=std::min(before.selection.cursor,before.selection.bound),end=std::max(before.selection.cursor,before.selection.bound);
    if(passage && start==end) throw std::runtime_error("Selecione o trecho que deseja situar.");
    auto *dialog=new OverlayDialog(id.empty()?"Nova Seção Narrativa":"Editar contexto da seção",*owner_window(),true);
    dialog->set_secondary_text("Texto livre é uma opção permanente. Campos herdados conservam o texto já preenchido. Integrações serão opções adicionais.");
    dialog->add_button("Cancelar",Gtk::ResponseType::CANCEL);dialog->add_button("Aplicar seção",Gtk::ResponseType::ACCEPT);
    auto *box=dialog->get_content_area();
    note(*box,"Nome da seção ou passagem");
    auto *name=Gtk::make_managed<Gtk::Entry>();name->set_name("narrative-name");name->set_text(old==index.sections().end()?"":old->name);box->append(*name);
    auto *parent=Gtk::make_managed<Gtk::ComboBoxText>();parent->set_name("narrative-parent");parent->append("none","Sem seção superior");
    for(const auto &s:index.sections()) if(s.resolved) parent->append(s.id,s.name);
    auto context=index.at(start);
    parent->set_active_id(old!=index.sections().end()?(old->parent.empty()?"none":old->parent):context.path.empty()?"none":context.path.back());
    parent->set_sensitive(id.empty());note(*box,"Dentro de");box->append(*parent);
    std::array<Gtk::CheckButton *,3> local{};std::array<Gtk::Entry *,3> value{};
    const std::array<std::string,3> labels{"Ponto de vista","Tempo","Lugar"},keys{"pov","time","place"};
    for(std::size_t i=0;i<3;++i) {
      local[i]=Gtk::make_managed<Gtk::CheckButton>("Definir "+labels[i]+" aqui · texto livre");local[i]->set_name("narrative-local-"+keys[i]);
      value[i]=Gtk::make_managed<Gtk::Entry>();value[i]->set_name("narrative-value-"+keys[i]);value[i]->set_placeholder_text("Herdar quando a opção acima estiver desmarcada");
      if(old!=index.sections().end()) {local[i]->set_active(old->fields[i].local);value[i]->set_text(old->fields[i].text);}
      value[i]->set_sensitive(local[i]->get_active());
      local[i]->signal_toggled().connect([check=local[i],entry=value[i]]{entry->set_sensitive(check->get_active());});
      box->append(*local[i]);box->append(*value[i]);
    }
    auto *error=note(*box,"");error->set_name("narrative-error");
    name->signal_changed().connect([error]{error->set_text("");});
    for(std::size_t i=0;i<3;++i) {
      value[i]->signal_changed().connect([error]{error->set_text("");});
      local[i]->signal_toggled().connect([error]{error->set_text("");});
    }
    const auto epoch=edit_epoch_,revision=edit_revision_;const auto document=before.document.id;
    dialog->signal_response().connect([=,this](int response) {
      if(response!=Gtk::ResponseType::ACCEPT) {dialog->hide();return;}
      try {
        if(!current_document_ || current_document_->id!=document || edit_epoch_!=epoch || edit_revision_!=revision) throw std::runtime_error("O Documento mudou; reabra a seção.");
        Fields fields;
        for(std::size_t i=0;i<3;++i) fields[i]={local[i]->get_active(),value[i]->get_text()};
        auto after=id.empty()?application::create_narrative_section(before.document,name->get_text(),parent->get_active_id()=="none"?"":parent->get_active_id().raw(),start,end,fields,passage):application::update_narrative_section(before.document,id,name->get_text(),fields);
        apply_semantic_document(std::move(after),id.empty()?"Criar Seção Narrativa":"Editar contexto narrativo");
        narrative_index_.reset();refresh_narrative_sections();dialog->hide();
        if(object_editor_)object_editor_->focus_text(static_cast<int>(before.selection.cursor));else editor_.grab_focus();
      }catch(const std::exception &e){error->set_text(e.what());dialog->keep_open_on_response();}
    });
    dialog->present();name->grab_focus();
  }catch(const std::exception &e){signal_status_message_.emit(e.what());}
}
void WritingWorkspace::leave_narrative_section(const std::string &id) {
  try {
    require_completed_composition();commit_undo_group();const auto before=capture_edit_state();
    if(!active_visibility_id_.empty())throw std::runtime_error("Use a vista completa para encerrar uma passagem.");
    const project::NarrativeIndex index(before.document.anchors,before.document.semantics);
    const auto context=index.at(before.selection.cursor);
    if(id.empty() && context.path.empty()) throw std::runtime_error("O cursor está fora de uma seção.");
    apply_edit_transaction(application::leave_narrative_section(before,id.empty()?context.path.back():id),"Encerrar passagem e continuar fora");
    narrative_index_.reset();refresh_narrative_sections();
    settle_common_sheet_focus(capture_edit_state().selection);
  }catch(const std::exception &e){signal_status_message_.emit(e.what());}
}
void WritingWorkspace::show_narrative_sections() {
  if(!current_document_) return;
  try {
    require_completed_composition();
    if(!active_visibility_id_.empty())throw std::runtime_error("Escolha a vista completa para organizar ou redefinir os limites das seções.");
    commit_undo_group();
    const auto selection=capture_edit_state().selection;
    const auto d=capture_editor_state();const project::NarrativeIndex index(d.anchors,d.semantics);
    auto *dialog=new OverlayDialog("Seções Narrativas",*owner_window(),true);
    dialog->set_secondary_text("As seções organizam o mesmo manuscrito. Remover o agrupamento preserva o texto.");
    dialog->add_button("Fechar",Gtk::ResponseType::CLOSE);
    auto *list=Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL,8);
    for(const auto &s:index.sections()) {
      auto *row=Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL,6);
      auto *actions=Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL,6);
      note(*row,s.name+" · "+std::to_string(s.start)+"–"+std::to_string(s.end)+(s.resolved?"":" · limites precisam de revisão"));
      auto add=[&](const std::string &label,auto action){auto *b=Gtk::make_managed<Gtk::Button>(label);b->signal_clicked().connect(action);actions->append(*b);};
      add("Ir",[this,dialog,s]{dispose(dialog);auto b=editor_.get_buffer();b->place_cursor(b->get_iter_at_offset(static_cast<int>(s.start)));if(object_editor_)object_editor_->focus_text(static_cast<int>(s.start));});
      add("Editar",[this,dialog,id=s.id]{dispose(dialog);Glib::signal_idle().connect_once(sigc::track_obj([this,id]{edit_narrative_section(false,id);},*this));});
      add("Usar seleção como limites",[this,dialog,id=s.id,selection]{
        try {apply_semantic_document(application::TextSemanticService::reanchor(capture_editor_state(),id,std::min(selection.cursor,selection.bound),std::max(selection.cursor,selection.bound)),"Redefinir limites de seção");narrative_index_.reset();refresh_narrative_sections();dispose(dialog);}
        catch(const std::exception &e){signal_status_message_.emit(e.what());}
      });
      add("Retirar seção…",[this,dialog,id=s.id]{
        dispose(dialog);
        Glib::signal_idle().connect_once(sigc::track_obj([this,id]{
          auto *question=new OverlayDialog("Retirar agrupamento",*owner_window(),true);
          question->set_secondary_text("O texto será preservado. Escolha como tratar os valores que os filhos herdavam desta seção.");
          question->add_button("Cancelar",Gtk::ResponseType::CANCEL);
          question->add_button("Herdar do novo superior",1);question->add_button("Conservar contexto nos filhos",2);
          question->signal_response().connect([this,question,id](int r){
            try{if(r==1 || r==2){apply_semantic_document(application::remove_narrative_section(capture_editor_state(),id,r==2),"Retirar Seção Narrativa");narrative_index_.reset();refresh_narrative_sections();}question->hide();}
            catch(const std::exception &e){signal_status_message_.emit(e.what());question->hide();}
          });question->present();
        },*this));
      });
      row->append(*actions);list->append(*row);
    }
    if(index.sections().empty()) note(*list,"Nenhuma seção criada. Use Nova seção / subseção para começar, inclusive com o Documento vazio.");
    auto *scroll=Gtk::make_managed<Gtk::ScrolledWindow>();scroll->set_child(*list);scroll->set_min_content_height(220);dialog->get_content_area()->append(*scroll);
    dialog->signal_response().connect([dialog](int){dialog->hide();});dialog->present();
  }catch(const std::exception &e){signal_status_message_.emit(e.what());}
}
} // namespace inde::ui

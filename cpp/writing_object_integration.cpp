#include "inde/application/document_alternatives.hpp"
#include "inde/application/narrative_sections.hpp"
#include "inde/application/narrative_section_input.hpp"
#include "inde/application/text_semantic_service.hpp"
#include "inde/application/text_clipboard.hpp"
#include "inde/project/document_paragraphs.hpp"
#include "inde/project/document_state.hpp"
#include "inde/ui/writing_workspace.hpp"
#include "text_prediction_popup.hpp"
#include "object_native_ui.hpp"
#include "object_text_projection.hpp"
#include <stdexcept>
namespace inde::ui {
namespace {
bool object_specialty(const std::string &id) {
  return id == "composition" || id == "tables" || id == "formulas" ||
         id == "math";
}
} // namespace
void WritingWorkspace::build_object_specializations() {
  for (const auto &[id, name] :
       std::vector<std::pair<std::string, std::string>>{
           {"composition", "Composição"}})
    specialization_selector_.append(id, name);
  specialty_strip_.set_name("writing-specialty-strip");
  back_button_.set_name("writing-library");
  title_entry_.set_name("writing-title");
  undo_button_.set_name("writing-undo");
  redo_button_.set_name("writing-redo");
  for (const auto &[id, name] :
       std::vector<std::pair<std::string, std::string>>{
           {"text", "Texto"},
           {"semantic", "Semântica"},
           {"structure", "Estrutura"},
           {"composition", "Composição"}}) {
    auto *b = Gtk::make_managed<Gtk::ToggleButton>(name);
    b->set_name("specialty-" + id);
    b->set_tooltip_text("Abrir a especialidade " + name + " deste Documento");
    b->signal_clicked().connect([this, id] {
      if (changing_specialization_)
        return;
      set_editor_specialization(id);
      if (object_specialty(id) && editor_specialization_ == id &&
          object_editor_)
        object_editor_->show_tools(true);
    });
    specialty_strip_.append(*b);
  }
  build_narrative_sections();
  // Keep the old selector for saved view compatibility, with the strip as
  // access.
  specialization_selector_.set_visible(false);
  auto *scroll = Gtk::make_managed<Gtk::ScrolledWindow>();
  scroll->set_policy(Gtk::PolicyType::AUTOMATIC, Gtk::PolicyType::NEVER);
  scroll->set_child(specialty_strip_);
  editor_page_.insert_child_after(*scroll, editor_toolbar_);
  build_editor_chrome();
}
bool WritingWorkspace::objects_can_leave() const {
  return !object_editor_ || object_editor_->can_leave();
}
bool WritingWorkspace::request_objects_leave(const std::string &action,
                                            std::function<void()> resume) {
  return !object_editor_ || object_editor_->request_leave(action, std::move(resume));
}
void WritingWorkspace::show_document_objects() {
  set_editor_specialization("composition");
}
void WritingWorkspace::show_object_specialization(const std::string &id) {
  // Every specialty uses the same mixed sheet. Before a document is opened
  // there is deliberately no composition session to create or persist.
  if (!current_document_)
    return;
  if (!project::canonical_paragraphs(current_document_->paragraphs)) {
    document_surfaces_.set_visible_child("text");
    signal_status_message_.emit(
        "Documento legado preservado. Identifique seus parágrafos em Estrutura "
        "para usar a folha com objetos.");
    return;
  }
  if (!current_document_ || !owner_window())
    throw std::runtime_error("Abra um Documento na Escrita.");
  // Reconcile pending input without saving or replacing a stable sheet.
  if (!object_editor_) {
    object_editor_ = std::make_unique<ObjectDocumentEditor>(
        service_, *owner_window(), current_document_->id);
    mount_specialty_tools(true);
    object_editor_->mount_editor_chrome(&editor_native_commands_, &editor_file_commands_);
    object_editor_->show_document_structure(!editor_clean_reading_.get_active());
    object_editor_->set_document_navigation([this](const std::string &document){open_document(document);});
    object_editor_->history_changed=[this]{update_undo_actions();};
    object_editor_->set_specialty_panel(&specialty_tools_);
    object_editor_->paragraph_actions = [this] { return editor_actions_; };
    object_editor_->rename_narrative_section = [this](const std::string &id,const std::string &name)->std::string {
      try {
        require_completed_composition();commit_undo_group();
        if(!active_visibility_id_.empty())throw std::runtime_error("Use a vista completa para editar a seção.");
        const auto before=capture_editor_state();const project::NarrativeIndex index(before.anchors,before.semantics);
        const auto s=std::find_if(index.sections().begin(),index.sections().end(),[&](const auto &v){return v.id==id;});
        if(s==index.sections().end())throw std::runtime_error("Seção retirada; o nome não foi aplicado.");
        apply_semantic_document(application::update_narrative_section(before,id,name.empty()?"Seção sem título":name,s->fields),"Renomear seção no cabeçalho");
        narrative_index_.reset();refresh_narrative_sections();return {};
      }catch(const std::exception &e){return e.what();}
    };
    object_editor_->retire_narrative_section = [this](const std::string &id,bool restore) {
      try {
        require_completed_composition();commit_undo_group();
        if(!active_visibility_id_.empty())throw std::runtime_error("Use a vista completa para editar a seção.");
        auto d=capture_editor_state();const project::NarrativeIndex index(d.anchors,d.semantics);
        const auto s=std::find_if(index.sections().begin(),index.sections().end(),[&](const auto &v){return v.id==id;});
        if(s==index.sections().end())throw std::runtime_error("Seção retirada.");
        d=restore?application::TextSemanticService::reanchor(d,id,s->start,s->start):application::remove_narrative_section(d,id,false);
        apply_semantic_document(std::move(d),restore?"Restaurar seção vazia":"Remover seção e promover os filhos");narrative_index_.reset();refresh_narrative_sections();
      }catch(const std::exception &e){signal_status_message_.emit(e.what());}
    };
    object_editor_->edit_narrative_section = [this](const std::string &id){leave_narrative_section(id);};
    object_editor_->preview_narrative_structure = [this](const std::string &id,bool merge){preview_narrative_structure(id,merge);};
    object_editor_->narrative_insertion = [this] {
      const auto buffer=editor_.get_buffer();const auto position=static_cast<std::size_t>(buffer->get_iter_at_mark(buffer->get_insert()).get_offset());
      if(!current_document_ || !active_visibility_id_.empty())return std::pair<std::string,std::size_t>{{},position};
      const project::NarrativeIndex index(capture_anchors(),current_document_->semantics);const auto c=index.at(position);
      return std::pair<std::string,std::size_t>{c.ambiguous||c.path.empty()?"":c.path.back(),position};
    };
    object_editor_->navigate_narrative = [this](std::size_t position) {
      try {
        require_completed_composition();
        if(!active_visibility_id_.empty())throw std::runtime_error("Escolha a vista completa para navegar pelas seções.");
        const auto buffer=editor_.get_buffer();
        buffer->place_cursor(buffer->get_iter_at_offset(static_cast<int>(position)));
        if(object_editor_)object_editor_->focus_text(static_cast<int>(position));
      }catch(const std::exception &e){signal_status_message_.emit(e.what());}
    };
    object_editor_->narrative_input_view = [this](const std::string &id) -> Gtk::Widget * {
      const project::NarrativeIndex index(capture_anchors(),current_document_->semantics);
      const auto s=std::find_if(index.sections().begin(),index.sections().end(),[&](const auto &v){return v.id==id;});
      if(s==index.sections().end() || !s->resolved)return nullptr;
      auto *input=Gtk::make_managed<ObjectTextProjection>(editor_.get_buffer(),static_cast<int>(s->start),static_cast<int>(s->start));
      input->set_name("narrative-input-"+id);input->set_tooltip_text("Escreva nesta seção");
      input->editable=[this]{return objects_can_leave() || composing_input();};
      const std::weak_ptr<int> lifetime=clipboard_lifetime_;
      input->preedit=[this,lifetime,document=current_document_->id](const char *text){
        if(lifetime.expired() || !current_document_ || current_document_->id!=document)return;
        on_preedit_changed(text);if(!text || !*text)schedule_common_sheet();
      };
      auto accept=[this,id,lifetime,document=current_document_->id](const std::string &text,int command) {
        try {
          if(lifetime.expired() || !current_document_ || current_document_->id!=document || !active_visibility_id_.empty())return false;
          require_completed_composition();commit_undo_group();
          const auto before=capture_edit_state();
          auto after=command==3?application::DocumentEditState{application::remove_narrative_section(before.document,id,false),before.selection}:application::write_narrative_section(before,id,text);
          if(command==0 || command==1)after=application::start_narrative_section(after,command==1);
          else if(command==2)after=application::leave_narrative_section(after,id);
          const bool changed=apply_edit_transaction(after,"Escrever na seção escolhida");
          narrative_index_.reset();refresh_narrative_sections();schedule_common_sheet();
          settle_common_sheet_focus(after.selection);return changed;
        }catch(const std::exception &e){signal_status_message_.emit(e.what());return false;}
      };
      input->scoped_insert=[accept](const std::string &text){return accept(text,-1);};
      input->shortcut=[accept](guint key,Gdk::ModifierType mods){
        const auto mask=mods & (Gdk::ModifierType::CONTROL_MASK|Gdk::ModifierType::SHIFT_MASK|Gdk::ModifierType::ALT_MASK|Gdk::ModifierType::SUPER_MASK);
        if(key==GDK_KEY_BackSpace && mask==Gdk::ModifierType{}){accept("",3);return true;}
        if(key!=GDK_KEY_Return)return false;
        if(mask==Gdk::ModifierType::CONTROL_MASK){accept("\n",0);return true;}
        if(mask==(Gdk::ModifierType::CONTROL_MASK|Gdk::ModifierType::ALT_MASK)){accept("\n",1);return true;}
        if(mask==(Gdk::ModifierType::CONTROL_MASK|Gdk::ModifierType::SHIFT_MASK)){accept("\n",2);return true;}
        return false;
      };
      return input;
    };
    object_editor_->change_narrative_field = [this](const std::string &id,std::size_t field,
        const project::NarrativeField &expected,const project::NarrativeField &next) -> std::string {
      try {
        require_completed_composition();commit_undo_group();
        if(!active_visibility_id_.empty())throw std::runtime_error("Escolha a vista completa para editar o contexto.");
        const auto before=capture_editor_state();
        const project::NarrativeIndex index(before.anchors,before.semantics);
        const auto at=std::find_if(index.sections().begin(),index.sections().end(),[&](const auto &s){return s.id==id;});
        if(field>=3 || at==index.sections().end() || at->fields[field]!=expected)
          throw std::runtime_error("O contexto mudou; reabra o campo antes de aplicar.");
        auto fields=at->fields;fields[field]=next;
        apply_semantic_document(application::update_narrative_section(before,id,at->name,fields),"Editar campo de contexto narrativo");
        narrative_index_.reset();refresh_narrative_sections();return {};
      }catch(const std::exception &e){return e.what();}
    };
    object_editor_->tools_changed = [this](bool open) {
      tools_visible_ = open;
      if(open) refresh_text_tools();
    };
    object_editor_->save_document = [this] { flush_changes(); };
    object_editor_->text_composing = [this] { return composing_input(); };
    object_editor_->paragraph_view = [this](const std::string &paragraph) {
      return make_paragraph_view(paragraph);
    };
    object_editor_->visible_paragraphs =
        [this](const project::Document &document)
        -> std::optional<std::map<std::string, std::string>> {
      if (active_visibility_id_.empty())
        return std::nullopt;
      std::map<std::string, std::string> visible;
      const Glib::ustring body(document.content);
      for (const auto &row : document.paragraphs.rows) {
        if (row.start == row.end) {
          try {
            static_cast<void>(require_visible_interval(row.start, row.end));
            visible[row.id] = "";
          } catch (const std::exception &) {
          }
          continue;
        }
        const auto ranges = visible_ranges(row.start, row.end);
        if (ranges.empty())
          continue;
        std::string out;
        std::size_t previous = row.start;
        for (const auto &range : ranges) {
          if (previous < range.start)
            out += "…";
          out += body.substr(range.start, range.end - range.start).raw();
          previous = range.end;
        }
        if (previous < row.end)
          out += "…";
        visible[row.id] = std::move(out);
      }
      return visible;
    };
    object_editor_->editing_changed = [this](bool editing) {
      editor_toolbar_.set_sensitive(!editing);
      editor_format_commands_.set_sensitive(!editing);editor_context_commands_.set_sensitive(!editing);
      editor_native_commands_.set_sensitive(!editing);editor_insert_menu_.set_sensitive(!editing);
      // A specialty change can offer to keep or discard an unapplied draft.
      // Keeping these controls reachable avoids a silent, apparently frozen UI.
      specialty_strip_.set_sensitive(true);
      specialization_bar_.set_sensitive(true);
    };
    object_editor_->edit_paragraph = [this](const std::string &paragraph) {
      const auto row =
          std::find_if(current_document_->paragraphs.rows.begin(),
                       current_document_->paragraphs.rows.end(),
                       [&](const auto &p) { return p.id == paragraph; });
      if (row == current_document_->paragraphs.rows.end())
        return;
      const auto offset = row->start;
      object_editor_->focus_text(static_cast<int>(offset));
    };
    object_editor_->commit_document = [this](const project::Document &after) {
      committing_object_document_ = true;
      try {
        flush_changes();
        const auto result =
            apply_editorial_change(*service_.writing().document(after.id),
                                   after, "Mover na composição");
        committing_object_document_ = false;
        return result;
      } catch (...) {
        committing_object_document_ = false;
        throw;
      }
    };
    document_surfaces_.add(*object_editor_, "objects");
  }
  object_editor_->synchronize_document(capture_editor_state());
  object_editor_->set_specialty(id);
  document_surfaces_.set_visible_child("objects");
}
void WritingWorkspace::flush_document_objects() {
  if (!object_editor_ || !current_document_ || !service_.current())
    return;
  object_editor_->synchronize_document(capture_editor_state());
  object_editor_->save_for_project(service_.current()->path());
}
void WritingWorkspace::reset_document_objects() {
  common_sheet_idle_.disconnect();
  if (!object_editor_)
    return;
  document_surfaces_.set_visible_child("text");
  object_editor_->mount_editor_chrome(nullptr, nullptr);
  object_editor_->set_specialty_panel(nullptr);
  mount_specialty_tools(false);
  document_surfaces_.remove(*object_editor_);
  object_editor_.reset();
}

void WritingWorkspace::focus_common_sheet() {
  if (object_editor_ &&
      document_surfaces_.get_visible_child_name() == "objects") {
    const auto buffer = editor_.get_buffer();
    object_editor_->focus_text(
        buffer->get_iter_at_mark(buffer->get_insert()).get_offset(),false);
  } else
    editor_.grab_focus();
}

void WritingWorkspace::settle_common_sheet_focus(const application::TextSelection &selection) {
  if(!current_document_)return;
  const auto document=current_document_->id;
  const auto epoch=edit_epoch_,revision=edit_revision_;
  // A normal idle runs after queued GDK key events. Complete the accepted
  // paragraph/section transition before the next key can edit the old viewport.
  // Do not reconcile synchronously inside that viewport's key callback: it may
  // still be on the GTK stack when reconciliation removes obsolete widgets.
  Glib::signal_idle().connect_once(sigc::track_obj([this,selection,document,epoch,revision] {
    if(!current_document_ || current_document_->id!=document || edit_epoch_!=epoch ||
       edit_revision_!=revision || composing_input())return;
    try {
      common_sheet_idle_.disconnect();
      const auto buffer=editor_.get_buffer();
      buffer->select_range(buffer->get_iter_at_offset(static_cast<int>(selection.cursor)),
                           buffer->get_iter_at_offset(static_cast<int>(selection.bound)));
      if(object_editor_)object_editor_->synchronize_document(capture_editor_state());
      buffer->select_range(buffer->get_iter_at_offset(static_cast<int>(selection.cursor)),
                           buffer->get_iter_at_offset(static_cast<int>(selection.bound)));
      focus_common_sheet();
    }catch(const std::exception &e){signal_status_message_.emit(e.what());}
  },*this),Glib::PRIORITY_HIGH);
}

void WritingWorkspace::schedule_common_sheet() {
  if (file_flush_stage_ || !object_editor_ || common_sheet_idle_.connected())
    return;
  // Adopt accepted edits and visibility before GTK lays out the next frame.
  common_sheet_idle_ = Glib::signal_idle().connect([this] {
    common_sheet_idle_.disconnect();
    if (file_flush_stage_ || !object_editor_ || !current_document_)
      return false;
    if (composing_input() || !objects_can_leave()) {
      // Input-method ownership stays with GTK; no viewport is replaced while
      // it contains provisional text. The next mutation/explicit save retries.
      return false;
    }
    try {
      object_editor_->synchronize_document(capture_editor_state());
    } catch (const std::exception &e) {
      signal_status_message_.emit(e.what());
    }
    return false;
  }, Glib::PRIORITY_HIGH_IDLE);
}

Gtk::Widget *WritingWorkspace::make_paragraph_view(const std::string &id) {
  const auto row = std::find_if(current_document_->paragraphs.rows.begin(),
                                current_document_->paragraphs.rows.end(),
                                [&](const auto &p) { return p.id == id; });
  if (row == current_document_->paragraphs.rows.end())
    return nullptr;
  auto *view = Gtk::make_managed<ObjectTextProjection>(
      editor_.get_buffer(), static_cast<int>(row->start),
      static_cast<int>(row->end));
  view->set_name("writing-paragraph-" + id);
  auto input=Gtk::GestureClick::create();input->set_propagation_phase(Gtk::PropagationPhase::CAPTURE);input->signal_pressed().connect([this](int,double,double){position_restore_.disconnect();});view->add_controller(input);
  install_semantic_hover(*view,[view]{return static_cast<std::size_t>(view->source_interval().first);});
  view->editable = [this] { return objects_can_leave() || composing_input(); };
  view->preedit = [this, view, document = current_document_->id,
                   lifetime = std::weak_ptr<int>(clipboard_lifetime_)](const char *s) {
    if (lifetime.expired() || !current_document_ || current_document_->id != document)
      return;
    if(view->prediction_popup)view->prediction_popup->dismiss();
    on_preedit_changed(s);
    if (!s || !*s)
      schedule_common_sheet();
  };
  view->replace_selection = [this](const std::string &text) {
    try {
      auto before = capture_edit_state();
      const auto a = std::min(before.selection.cursor, before.selection.bound);
      const auto b = std::max(before.selection.cursor, before.selection.bound);
      if(!text.empty() && active_visibility_id_.empty())before.document=application::ensure_narrative_section(before.document,a);
      auto after =
          active_visibility_id_.empty()
              ? application::paste_leaf_fragment(before, a, b, {text, {}},
                                                 false, focused_resma_id_)
              : application::paste_visibility_fragment(
                    before, editor_projection_, a, b, {text, {}}, false);
      const bool changed = apply_edit_transaction(
          std::move(after), "Substituir seleção na folha");
      schedule_common_sheet();
      return changed;
    } catch (const std::exception &e) {
      signal_status_message_.emit(e.what());
      return false;
    }
  };
  view->navigate = [this](int offset, bool extend) {
    auto buffer = editor_.get_buffer();
    const auto at = buffer->get_iter_at_offset(
        std::clamp(offset, 0, buffer->get_char_count()));
    if (extend)
      buffer->select_range(
          at, buffer->get_iter_at_mark(buffer->get_selection_bound()));
    else
      buffer->place_cursor(at);
    schedule_common_sheet();
    Glib::signal_idle().connect_once(sigc::track_obj(
        [this, offset] {
          if (object_editor_)
            object_editor_->focus_text(offset);
        },
        *this));
  };
  view->prediction_popup=std::make_shared<TextPredictionPopup>(*view,prediction_engine_);
  view->prediction_popup->commands=[this,view](const std::string &before,int tail_start) {
    active_writing_popup_=view->prediction_popup;
    return inline_popup_actions(before,static_cast<std::size_t>(view->source_interval().first+tail_start));
  };
  view->prediction_popup->sources=prediction_vocabulary_source_;
  view->prediction_popup->vocabulary=[this]{return prediction_vocabulary_request();};
  view->prediction_popup->context=[this,view] {
    if(!current_document_ || composing_input() || loading_editor_ || restoring_undo_ ||
       !active_visibility_id_.empty() || !objects_can_leave() || view->pending_input() ||
       editor_.get_buffer()->get_has_selection())return std::string{};
    const auto [a,b]=view->source_interval();
    return current_document_->id+":"+std::to_string(edit_epoch_)+":"+std::to_string(edit_revision_)+":"+std::to_string(a)+":"+std::to_string(b)+":"+prediction_vocabulary_token();
  };
  view->prediction_popup->replace=[this,view](int a,int b,const std::string &text) {
    try {
      require_completed_composition();
      if(!active_visibility_id_.empty() || !objects_can_leave())return false;
      const auto before=capture_edit_state();const auto [start,end]=view->source_interval();
      if(a<0 || b<a || start+b>end || before.selection.cursor!=static_cast<std::size_t>(start+b) ||
         before.selection.bound!=before.selection.cursor)return false;
      const bool applied=apply_edit_transaction(application::replace_selection(before,
          static_cast<std::size_t>(start+a),static_cast<std::size_t>(start+b),text,focused_resma_id_),"Aceitar previsão de escrita");
      schedule_common_sheet();return applied;
    }catch(const std::exception &e){signal_status_message_.emit(e.what());return false;}
  };
  view->shortcut = [this,view](guint key, Gdk::ModifierType mods) {
    position_restore_.disconnect();
    if(view->prediction_popup && view->prediction_popup->key(key,mods))return true;
    if (ime_active_)
      return false;
    const auto modifiers=mods & (Gdk::ModifierType::CONTROL_MASK|Gdk::ModifierType::SHIFT_MASK|Gdk::ModifierType::ALT_MASK|Gdk::ModifierType::SUPER_MASK);
    if(active_visibility_id_.empty() && ((key==GDK_KEY_Return && modifiers==Gdk::ModifierType{}) ||
       ((key==GDK_KEY_Up || key==GDK_KEY_Down) && modifiers==Gdk::ModifierType::ALT_MASK))) {
      try {
        require_completed_composition();commit_undo_group();
        const auto before=capture_edit_state();
        const auto after=key==GDK_KEY_Return?application::insert_narrative_paragraph(before):application::move_narrative_block(before,key==GDK_KEY_Up?-1:1);
        apply_edit_transaction(after,key==GDK_KEY_Return?"Novo parágrafo na seção":"Reordenar bloco e contexto");
        narrative_index_.reset();refresh_narrative_sections();schedule_common_sheet();
        settle_common_sheet_focus(after.selection);
      }catch(const std::exception &e){signal_status_message_.emit(e.what());}
      return true;
    }
    if(key==GDK_KEY_BackSpace && (mods & (Gdk::ModifierType::CONTROL_MASK|Gdk::ModifierType::SHIFT_MASK|Gdk::ModifierType::ALT_MASK|Gdk::ModifierType::SUPER_MASK))==Gdk::ModifierType{} && !editor_clean_reading_.get_active()) {
      try {
        const auto before=capture_edit_state();
        if(active_visibility_id_.empty() && editor_.get_buffer()->get_iter_at_mark(editor_.get_buffer()->get_insert()).get_line_offset()==0) {
          const auto absorbed=application::absorb_narrative_block(before);
          if(absorbed){apply_edit_transaction(*absorbed,"Incorporar bloco à seção anterior");narrative_index_.reset();refresh_narrative_sections();schedule_common_sheet();Glib::signal_idle().connect_once(sigc::track_obj([this]{focus_common_sheet();},*this));return true;}
          const auto removed=application::remove_narrative_section_at_start(before);
          if(removed){apply_edit_transaction(*removed,"Remover seção no início da linha");narrative_index_.reset();refresh_narrative_sections();focus_common_sheet();return true;}
        }
      }catch(const std::exception &e){signal_status_message_.emit(e.what());return true;}
    }
    if ((mods & Gdk::ModifierType::CONTROL_MASK) == Gdk::ModifierType{} ||
        (mods & (Gdk::ModifierType::ALT_MASK |
                 Gdk::ModifierType::SUPER_MASK)) != Gdk::ModifierType{})
      return false;
    const bool shift =
        (mods & Gdk::ModifierType::SHIFT_MASK) != Gdk::ModifierType{};
    if (key == GDK_KEY_z || key == GDK_KEY_Z) {
      if (shift)
        redo();
      else
        undo();
    } else if (key == GDK_KEY_y || key == GDK_KEY_Y)
      redo();
    else if (key == GDK_KEY_c || key == GDK_KEY_C)
      copy_selection(shift);
    else if (key == GDK_KEY_x || key == GDK_KEY_X)
      copy_selection(false, true);
    else if (key == GDK_KEY_v || key == GDK_KEY_V)
      paste_clipboard(shift);
    else if (key == GDK_KEY_a || key == GDK_KEY_A) {
      auto buffer = editor_.get_buffer();
      buffer->select_range(buffer->end(), buffer->begin());
    } else if (key == GDK_KEY_b || key == GDK_KEY_B)
      apply_text_style(project::DocumentTextStyle::Bold);
    else if (key == GDK_KEY_i || key == GDK_KEY_I)
      apply_text_style(project::DocumentTextStyle::Italic);
    else if (key == GDK_KEY_u || key == GDK_KEY_U)
      apply_text_style(project::DocumentTextStyle::Underline);
    else if (key == GDK_KEY_f || key == GDK_KEY_F)
      open_find(false);
    else if (key == GDK_KEY_h || key == GDK_KEY_H)
      open_find(true);
    else
      return false;
    schedule_common_sheet();
    return true;
  };
  return view;
}
} // namespace inde::ui

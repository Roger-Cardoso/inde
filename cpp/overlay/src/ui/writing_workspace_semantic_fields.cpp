#include "semantic_name_picker.hpp"
#include "inde/ui/text_coordinates.hpp"
#include "inde/application/semantic_anchor_engine.hpp"
#include "inde/application/text_semantic_service.hpp"
#include "inde/ui/overlay_dialog.hpp"
#include "inde/ui/author_diagnostics.hpp"
#include "inde/ui/writing_workspace.hpp"
#include "ui/writing_semantic_ui_support.hpp"
#include <algorithm>
#include <memory>
#include <limits>
#include <set>
#include <stdexcept>
namespace inde::ui {
using namespace semantic_ui;
void WritingWorkspace::edit_semantic_fields(
    std::optional<std::string> annotation_id,
    std::optional<std::string> type_key, project::AnnotationScope scope) {
  if (!current_document_ || !owner_window())
    return;
  try {
    require_completed_composition();
    auto state = capture_edit_state();
    auto types = service_.writing().semantic_types();
    const auto all_types=types;
    std::erase_if(types,[&](const auto &t){const auto *latest=project::latest_annotation_type(all_types,t.key);return latest && latest->version>t.version;});
    std::erase_if(types, [](const auto &t){return t.key=="inde.author.narrative-section";});
    const project::TextAnnotation *annotation = nullptr;
    if (annotation_id) {
      auto a = std::find_if(state.document.semantics.annotations.begin(),
                            state.document.semantics.annotations.end(),
                            [&](auto &x) { return x.id == *annotation_id; });
      if (a == state.document.semantics.annotations.end())
        throw std::runtime_error("Anotação não encontrada");
      annotation = &*a;
      type_key = a->type_key;
      scope = a->scope;
    }
    auto start = std::min(state.selection.cursor, state.selection.bound),
         end = std::max(state.selection.cursor, state.selection.bound);
    if (!annotation && scope == project::AnnotationScope::Interval &&
        start == end)
      throw std::runtime_error("Selecione um trecho para marcar");
    auto ranges=visible_ranges(start,end,true);
    if(!annotation && scope==project::AnnotationScope::Interval && ranges.empty())
      throw std::runtime_error("Selecione texto exibido para marcar; omitidos não receberão marcação");
    if (!type_key) {
      auto *dialog =
          new OverlayDialog("Escolher tipo de marcação", *owner_window(), true);
      dialog->add_button("Cancelar", Gtk::ResponseType::CANCEL);
      dialog->add_button("Continuar", Gtk::ResponseType::ACCEPT);
      auto *select = Gtk::make_managed<SemanticChoice>();
      select->append("", "Escolha explicitamente um tipo");
      for (auto &t : types) {
        if(t.key=="inde.editor.review-state" || t.key=="inde.editor.suggestion")continue;
        select->append(t.version == 1 ? t.key
                                      : t.key + "@" + std::to_string(t.version),
                       author::annotation_label(t) + " — v" + std::to_string(t.version));
      }
      select->set_active(0);
      select->set_name("semantic-type");
      dialog->get_content_area()->append(*select);
      const auto chooser_epoch = edit_epoch_, chooser_revision = edit_revision_;
      const auto chooser_document = state.document.id;
      const auto chooser_selection = state.selection;
      dialog->signal_response().connect([this, dialog, select, chooser_epoch,
                                         chooser_revision,
                                         chooser_document, chooser_selection](int r) {
        if (r != Gtk::ResponseType::ACCEPT) {
          dialog->hide();
          return;
        }
        auto key = select->get_active_id().raw();
        try {
          if (!current_document_ || current_document_->id != chooser_document ||
              edit_epoch_ != chooser_epoch ||
              edit_revision_ != chooser_revision)
            throw std::runtime_error(
                "O contexto mudou; reabra a escolha de tipo de marcação");
          if (key.empty())
            throw std::runtime_error(
                "Escolha explicitamente um tipo de marcação");
          dialog->hide();
          const auto buffer = editor_.get_buffer();
          buffer->select_range(buffer->get_iter_at_offset(gtk_text_offset(chooser_selection.cursor)),
                               buffer->get_iter_at_offset(gtk_text_offset(chooser_selection.bound)));
          edit_semantic_fields({}, key);
        } catch (const std::exception &e) {
          dialog->set_secondary_text(author::diagnostic(e.what()));
          dialog->keep_open_on_response();
        }
      });
      dialog->present();
      return;
    }
    const auto *latest=project::latest_annotation_type(types,*type_key);
    std::uint32_t selected_version = latest?latest->version:1;
    if (!annotation) {
      auto pos = type_key->find('@');
      if (pos != std::string::npos) {
        const auto parsed_version = std::stoul(type_key->substr(pos + 1));
        if (parsed_version > std::numeric_limits<std::uint32_t>::max())
          throw std::runtime_error("Versão do tipo fora do limite suportado");
        selected_version = static_cast<std::uint32_t>(parsed_version);
        *type_key = type_key->substr(0, pos);
      }
    }
    if(*type_key=="inde.editor.review-state" || *type_key=="inde.editor.suggestion")
      throw std::runtime_error("Decisões editoriais são registradas em Revisar. Para propor uma alteração, selecione o trecho e use Sugerir alteração.");
    auto *t = project::find_annotation_type(types, *type_key, selected_version);
    if (!t)
      throw std::runtime_error("Tipo/versão indisponível; dados preservados");
    auto type = *t;
    auto *dialog =
        new OverlayDialog(scope == project::AnnotationScope::Document
                              ? "Ponto de vista do documento"
                          : annotation ? "Editar anotação: " + author::annotation_label(type)
                                       : "Marcar: " + author::annotation_label(type),
                          *owner_window(), true);
    dialog->set_secondary_text(
        "Campos obrigatórios vazios geram uma anotação INCOMPLETA, nunca uma escolha automática. Selecione elementos da história existentes; valores múltiplos são listas tipadas." +
        std::string(!annotation && scope==project::AnnotationScope::Interval && ranges.size()>1
          ? " A seleção exibida tem "+std::to_string(ranges.size())+" fragmentos: será criada uma marcação por fragmento, em uma operação reversível; o material oculto fica fora."
          : ""));
    dialog->add_button("Cancelar", Gtk::ResponseType::CANCEL);
    if(!annotation && scope==project::AnnotationScope::Interval)dialog->add_button("Voltar",1001);
    dialog->add_button("Salvar anotação", Gtk::ResponseType::ACCEPT);
    auto *box = dialog->get_content_area();
    if (scope == project::AnnotationScope::Document)
      label(*box,
            "Declaração global, sem trecho marcado ou cobertura artificial do texto. A perspectiva livre em Detalhes não é convertida. Intervalos podem declarar perspectiva própria; sobreposição continua explícita.");
    SemanticChoice *response_to=nullptr;
    std::string previous_response;
    if(type.key=="inde.semantic.dialogue") {
      label(*box,"Respondendo a — escolha uma fala, independentemente da classificação da interação");
      response_to=Gtk::make_managed<SemanticChoice>();response_to->set_name("semantic-response-to");
      response_to->append("","Sem conexão escolhida");
      for(const auto &a:state.document.semantics.annotations) {
        if(a.type_key!=type.key || a.status=="archived" || (annotation_id && a.id==*annotation_id))continue;
        const auto at=std::find_if(state.document.anchors.begin(),state.document.anchors.end(),[&](const auto &v){return v.id==a.anchor_id;});
        const auto evidence=std::find_if(state.document.semantics.anchors.begin(),state.document.semantics.anchors.end(),[&](const auto &v){return v.anchor_id==a.anchor_id;});
        if(at==state.document.anchors.end() || evidence==state.document.semantics.anchors.end() || evidence->state!=project::AnchorResolution::Resolved)continue;
        std::string speaker;
        if(const auto field=a.fields.find("speaker");field!=a.fields.end() && !field->second.values.empty())speaker=semantic_entity_name(a,"speaker",field->second.values.front())+": ";
        response_to->append(a.id,speaker+Glib::ustring(state.document.content).substr(at->start_offset,std::min<std::size_t>(60,at->end_offset-at->start_offset)).raw());
      }
      if(annotation_id)for(const auto &r:state.document.semantics.relations)
        if(r.source_annotation_id==*annotation_id && r.type_key=="inde.semantic.response-to" && previous_response.empty())previous_response=r.target_annotation_id;
      if(!response_to->set_active_id(previous_response) && !previous_response.empty()) {
        response_to->append(previous_response,"Conexão existente preservada (consulte o detalhe)");response_to->set_active_id(previous_response);
      }
      box->append(*response_to);
      label(*box,"Outras relações e alvos de outros documentos continuam disponíveis no detalhe da marcação.");
    }
    auto widgets = std::make_shared<std::vector<FieldWidget>>();
    for (auto &f : type.fields) {
      const auto field_name = author::field_label(type, f);
      FieldWidget w;
      w.definition = f;
      if(type.system && type.version==2 && f.key==project::semantic_names_field)continue;
      label(*box, field_name + (f.required ? " *" : "") +
                      (f.multiple ? " (múltiplo)" : ""));
      std::vector<std::string> old;
      if (annotation) {
        auto v = annotation->fields.find(f.key);
        if (v != annotation->fields.end())
          old = v->second.values;
      }
      if (f.kind == project::SemanticFieldKind::Entity) {
        w.entities = std::make_shared<std::vector<std::string>>(old);
        w.names = std::make_shared<std::map<std::string,project::SemanticEntityName>>();
        const bool supports_names=type.system && type.version==2 && std::any_of(type.fields.begin(),type.fields.end(),[](const auto &f){return f.key==project::semantic_names_field;});
        if(annotation)for(const auto &n:project::semantic_entity_names(*annotation))
          if(n.field==f.key)(*w.names)[n.entity]=n;
        auto chosen=w.entities;auto names=w.names;
        auto *selected=Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL,3);
        auto refresh=[this,selected,chosen,names] {
          while(auto *child=selected->get_first_child())selected->remove(*child);
          for(const auto &id:*chosen) {
            auto *row=Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL,5);
            const auto n=names->find(id);
            const auto canonical=entity_label(id);
            const auto display=n==names->end() || n->second.alias.empty()?canonical:n->second.label;
            auto *text=Gtk::make_managed<Gtk::Label>(display+(display==canonical?"":" · ficha: "+canonical));
            text->set_wrap(true);text->set_xalign(0);row->append(*text);selected->append(*row);
          }
          if(chosen->empty())label(*selected,"Nenhum elemento escolhido");
        };
        auto *picker=Gtk::make_managed<IncrementalSelector>(
          "Pesquisar elemento da história para "+field_name,
          [this,allowed=f.entity_type_keys](const std::string &s,std::size_t limit) {
            persistence::EntityQuery q;q.search=s;q.limit=limit;
            for(const auto &t:service_.narrative().entity_types())
              if(std::find(allowed.begin(),allowed.end(),t.key)!=allowed.end())q.entity_type_ids.push_back(t.id);
            if(!allowed.empty() && q.entity_type_ids.empty())return std::vector<IncrementalSelection>{};
            std::vector<IncrementalSelection> result;
            for(const auto &e:service_.narrative().entities(q))result.push_back({e.id,e.name,e.summary});
            return result;
          });
        picker->set_name("semantic-entity-"+f.key);box->append(*picker);
        auto *name=Gtk::make_managed<SemanticNamePicker>(service_,f.key);
        name->set_visible(supports_names);box->append(*name);box->append(*selected);
        name->signal_choice_changed().connect([picker,name,chosen,names,refresh,key=f.key,dialog] {
          try {
            if(auto id=picker->selected_id();id && std::find(chosen->begin(),chosen->end(),*id)!=chosen->end()) {
              (*names)[*id]=name->choice(key);refresh();
            }
          }catch(const std::exception &e){dialog->set_secondary_text(author::diagnostic(e.what()));}
        });
        picker->signal_selection_changed().connect([picker,name,names,dialog] {
          try {
            if(auto id=picker->selected_id()) {
              const auto old=names->find(*id);
              name->choose(*id,old==names->end()?std::nullopt:std::optional(old->second));
            }
          }catch(const std::exception &e){dialog->set_secondary_text(author::diagnostic(e.what()));}
        });
        auto *add=Gtk::make_managed<Gtk::Button>("Usar elemento e nome — "+field_name);
        add->set_name("semantic-use-"+f.key);box->append(*add);
        add->signal_clicked().connect([picker,name,chosen,names,refresh,multiple=f.multiple,key=f.key,supports_names,dialog] {
          try {
            const auto id=picker->selected_id();if(!id)throw std::runtime_error("Escolha um elemento nos resultados");
            const auto value=supports_names?std::optional(name->choice(key)):std::nullopt;
            if(!multiple){chosen->clear();names->clear();}
            if(std::find(chosen->begin(),chosen->end(),*id)==chosen->end())chosen->push_back(*id);
            if(value)(*names)[*id]=*value;
            refresh();
          }catch(const std::exception &e){dialog->set_secondary_text(author::diagnostic(e.what()));}
        });
        button(*box,"Limpar escolhas — "+field_name,[chosen,names,refresh]{chosen->clear();names->clear();refresh();});
        if(old.size()==1)picker->set_selected(old.front(),entity_label(old.front()));
        refresh();
      } else if ((f.kind == project::SemanticFieldKind::Enum ||
                  f.kind == project::SemanticFieldKind::Boolean) &&
                 f.multiple) {
        auto *row = Gtk::make_managed<Gtk::FlowBox>();
        row->set_selection_mode(Gtk::SelectionMode::NONE);row->set_min_children_per_line(2);row->set_max_children_per_line(3);row->set_column_spacing(8);
        box->append(*row);
        auto opts = f.kind == project::SemanticFieldKind::Boolean
                        ? std::vector<std::string>{"true", "false"}
                        : f.values;
        for (auto &v : opts) {
          auto *c = Gtk::make_managed<Gtk::CheckButton>(
              type.system ? value_label(v) : v);
          c->set_active(std::find(old.begin(), old.end(), v) != old.end());
          row->append(*c);
          w.options.push_back({v, c});
        }
      } else if (f.kind == project::SemanticFieldKind::Enum ||
                 f.kind == project::SemanticFieldKind::Boolean) {
        w.single = Gtk::make_managed<SemanticChoice>();
        w.single->append("", "Não informado");
        auto opts = f.kind == project::SemanticFieldKind::Boolean
                        ? std::vector<std::string>{"true", "false"}
                        : f.values;
        for (auto &v : opts)
          w.single->append(v, type.system ? value_label(v) : v);
        w.single->set_active(0);
        if (!old.empty())
          w.single->set_active_id(old.front());
        box->append(*w.single);
      } else {
        w.texts = std::make_shared<std::vector<Gtk::TextView *>>();
        auto entries = w.texts;
        auto add = [box, entries](const std::string &value) {
          auto *editor = Gtk::make_managed<Gtk::TextView>();
          editor->set_wrap_mode(Gtk::WrapMode::WORD_CHAR);
          editor->set_size_request(-1, 60);
          editor->get_buffer()->set_text(value);
          box->append(*editor);
          entries->push_back(editor);
        };
        if (old.empty())
          add("");
        else
          for (auto &s : old)
            add(s);
        if (f.multiple)
          button(*box, "Adicionar valor — " + field_name, [add, entries] {
            if (entries->size() < 128)
              add("");
          });
      }
      widgets->push_back(std::move(w));
    }
    const auto epoch = edit_epoch_, revision = edit_revision_;
    auto docid = state.document.id;
    dialog->signal_response().connect([this, dialog, widgets, type,
                                       annotation_id, epoch, revision, docid,
                                       start, end, scope, ranges, response_to, previous_response, selection=state.selection](int r) {
      if(r==1001) {
        try {
          if(!current_document_ || current_document_->id!=docid || edit_epoch_!=epoch || edit_revision_!=revision)
            throw std::runtime_error("O contexto mudou; reabra a seleção");
          auto buffer=editor_.get_buffer();buffer->select_range(buffer->get_iter_at_offset(gtk_text_offset(selection.cursor)),buffer->get_iter_at_offset(gtk_text_offset(selection.bound)));
          dialog->hide();edit_semantic_fields({}, {},scope);
        }catch(const std::exception &e){dialog->set_secondary_text(author::diagnostic(e.what()));dialog->keep_open_on_response();}
        return;
      }
      if (r != Gtk::ResponseType::ACCEPT) {
        dialog->hide();
        return;
      }
      bool applying{}, applied{};
      try {
        if (!current_document_ || current_document_->id != docid ||
            edit_epoch_ != epoch || edit_revision_ != revision)
          throw std::runtime_error(
              "O contexto de edição mudou; formulário não aplicado");
        std::map<std::string, project::SemanticFieldValue> fields;
        for (auto &w : *widgets) {
          std::vector<std::string> values;
          if (w.entities)
            values = *w.entities;
          else if (w.texts) {
            for (auto *editor : *w.texts) {
              auto s = editor->get_buffer()->get_text().raw();
              if (!s.empty())
                values.push_back(s);
            }
          } else if (w.text) {
            auto s = w.text->get_text().raw();
            if (!s.empty())
              values.push_back(s);
          } else if (w.single) {
            auto s = w.single->get_active_id().raw();
            if (!s.empty())
              values.push_back(s);
          } else
            for (auto &[v, c] : w.options)
              if (c->get_active())
                values.push_back(v);
          fields.emplace(w.definition.key,
                         project::SemanticFieldValue{w.definition.kind,
                                                     std::move(values)});
        }
        auto d = capture_editor_state();
        if(annotation_id)for(auto &a:d.semantics.annotations)if(a.id==*annotation_id)a.type_version=type.version;
        project::TextAnnotation names_value;names_value.type_key=type.key;names_value.type_version=type.version;names_value.fields=fields;
        std::vector<project::SemanticEntityName> names;
        for(const auto &w:*widgets)if(w.names)for(const auto &[id,n]:*w.names){(void)id;names.push_back(n);}
        project::set_semantic_entity_names(names_value,names);fields=std::move(names_value.fields);
        auto next =
            annotation_id ? application::TextSemanticService::update(
                                d, *annotation_id, fields,
                                service_.writing().semantic_types())
            : scope == project::AnnotationScope::Document
                ? application::TextSemanticService::create_document_perspective(
                      d, [&]{auto legacy=fields;legacy.erase(project::semantic_names_field);return legacy;}())
                : d;
        if(!annotation_id && scope==project::AnnotationScope::Interval)
          for(const auto &range:ranges)
            next=application::TextSemanticService::create(next,type,range.start,range.end,fields);
        if(!annotation_id && scope==project::AnnotationScope::Document) {
          auto &a=next.semantics.annotations.back();a.type_version=type.version;
          next=application::TextSemanticService::update(next,a.id,fields,service_.writing().semantic_types());
        }
        if(response_to) {
          const auto target=response_to->get_active_id().raw();
          if(target!=previous_response) {
            const auto source=annotation_id?*annotation_id:next.semantics.annotations.back().id;
            std::erase_if(next.semantics.relations,[&](const auto &v){return v.source_annotation_id==source && v.target_annotation_id==previous_response && v.type_key=="inde.semantic.response-to";});
            if(!target.empty()) {
              // Fragmented visible selections create multiple independent replies.
              const auto count=annotation_id?std::size_t(1):ranges.size();
              for(std::size_t i=0;i<count;++i)next=application::TextSemanticService::relate(next,annotation_id?source:next.semantics.annotations[next.semantics.annotations.size()-count+i].id,target,"inde.semantic.response-to");
            }
          }
        }
        applying = true;
        apply_semantic_document(std::move(next),
                                "Criar/editar marcação do texto");
        applied = true;
        dialog->hide();
        Glib::signal_idle().connect_once(sigc::track_obj([this,docid]{
          if(!current_document_ || current_document_->id!=docid || !owner_window())return;
          auto *host=find_modal_overlay(*owner_window());
          if(!host || !host->has_dialog())focus_common_sheet();
        },*this));
        if (tools_visible_ && active_tool_section_ == "semantics")
          show_semantic_layers(semantic_offset_);
        if(!annotation_id && type.key=="inde.semantic.temporal-context")
          edit_semantic_dates(current_document_->semantics.annotations.back().id);
      } catch (const std::exception &e) {
        // A successful edit increments revision before presentation work. Do
        // not offer a duplicate retry after mutation; keep local drafts only
        // when validation/context or a rolled-back application failed.
        if (applied || (applying && (edit_epoch_ != epoch || edit_revision_ != revision))) {
          dialog->hide();
          show_error("Confira a marcação antes de tentar novamente", e);
        } else {
          dialog->set_secondary_text(author::diagnostic(e.what()) +
              " Seu rascunho foi preservado. Se o contexto mudou, copie os campos antes de cancelar e reabrir.");
          dialog->keep_open_on_response();
        }
      }
    });
    dialog->present();
  } catch (const std::exception &e) {
    show_error("Não foi possível abrir campos semânticos", e);
  }
}

void WritingWorkspace::show_document_perspective() {
  if (!current_document_)
    return;
  auto d = capture_editor_state();
  auto a =
      std::find_if(d.semantics.annotations.begin(),
                   d.semantics.annotations.end(), [](auto &v) {
                     return v.scope == project::AnnotationScope::Document &&
                            v.type_key=="inde.semantic.perspective" &&
                            v.status != "archived";
                   });
  if (a != d.semantics.annotations.end())
    edit_semantic_fields(a->id);
  else
    edit_semantic_fields({}, "inde.semantic.perspective",
                         project::AnnotationScope::Document);
}

} // namespace inde::ui

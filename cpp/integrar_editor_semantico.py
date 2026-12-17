"""EDITOR-04: interação semântica na folha comum; base congelada intacta."""
from pathlib import Path


def expand(name, text):
    def replace(before, after):
        nonlocal text
        if text.count(before) != 1:
            raise RuntimeError('Editor semântico: base mudou: '+name+': '+before[:70])
        text = text.replace(before, after, 1)
    if name == 'src/project/semantic_registry.cpp':
        text = '#include "inde/project/semantic_editor.hpp"\n'+text
        replace('  return values;', '  static const auto expanded = editor_annotation_types(values);\n  return expanded;')
    elif name == 'src/project/semantic_validation.cpp':
        text = '#include "inde/project/semantic_editor.hpp"\n'+text
        replace('    require(a.fields.size() <= 32, "Campos excedidos");',
                '    (void)semantic_entity_names(a);\n    require(a.fields.size() <= 32, "Campos excedidos");')
        replace('a.type_key == "inde.semantic.perspective" && a.type_version == 1',
                'a.type_key == "inde.semantic.perspective" && a.type_version <= 2')
    elif name == 'src/application/text_semantic_service.cpp':
        replace('a.type_version != 1 ||', '(a.type_version != 1 && a.type_version != 2) ||')
    elif name == 'src/persistence/semantic_store.cpp':
        text = '#include "inde/project/semantic_editor.hpp"\n'+text
        replace('    for (auto &[key, v] : a.fields) {', '''    for(const auto &n:project::semantic_entity_names(a)) {
      if(n.alias.empty())continue;
      auto alias=db.prepare("SELECT entity_id FROM entity_aliases WHERE project_id=? AND id=?");
      alias.bind(1,p);alias.bind(2,n.alias);
      if(alias.step() && alias.column_text(0)!=n.entity)
        throw std::runtime_error("Pseudônimo pertence a outra identidade");
      // Removed aliases keep the saved author label; they never retarget UUIDs.
    }
    for (auto &[key, v] : a.fields) {''')
    elif name == 'src/ui/writing_semantic_ui_support.hpp':
        text = '#include "inde/project/semantic_editor.hpp"\nnamespace inde::ui { class SemanticChoice; }\n'+text
        replace('  Gtk::ComboBoxText *single{};', '  SemanticChoice *single{};')
        replace('  std::shared_ptr<std::vector<std::string>> entities;',
                '  std::shared_ptr<std::vector<std::string>> entities;\n  std::shared_ptr<std::map<std::string,project::SemanticEntityName>> names;')
        replace('  static const std::map<std::string, std::string> labels{', '''  static const std::map<std::string,std::string> more{
      {"narrative_scene","Cena"},{"ellipsis","Elipse"},{"flashforward","Avanço no tempo"},{"digression","Digressão"},
      {"sound","Som"},{"smell","Cheiro"},{"texture","Textura"},{"lighting","Iluminação"},{"atmosphere","Atmosfera"},
      {"signed","Língua de sinais"},{"recorded","Gravação"},{"radio","Rádio"},
      {"agreement","Concordância"},{"disagreement","Discordância"},{"clarification","Esclarecimento"},
      {"negotiation","Negociação"},{"consolation","Consolo"},{"provocation","Provocação"},
      {"evasion","Evasiva"},{"resumption","Retomada da conversa"},{"closing","Encerramento"},
      {"doubt","Dúvida"},{"fear","Medo"},{"desire","Desejo"},{"suspicion","Suspeita"},{"realization","Descoberta"},
      {"revelation","Revelação"},{"turning_point","Virada"},{"conflict","Conflito"},{"worldbuilding","Construção do mundo"},
      {"research","Pesquisar"},{"continuity","Conferir continuidade"},{"dream","Sonho"},{"vision","Visão"},
      {"simultaneous","Simultaneidade"},{"hypothesis","Hipótese"}};
  if(auto i=more.find(key);i!=more.end())return i->second;
  static const std::map<std::string, std::string> labels{''')
    return text


def ui(name, text):
    def replace(before, after):
        nonlocal text
        if text.count(before) != 1:
            raise RuntimeError('UI semântica: base mudou: '+name+': '+before[:70])
        text = text.replace(before, after, 1)
    if name == 'src/ui/overlay_dialog.cpp':
        replace('if(GTK_IS_POPOVER(focus->gobj()) || g_object_get_data(G_OBJECT(focus->gobj()),"inde-preedit-active"))return false;',
          'if(GTK_IS_POPOVER(focus->gobj()) || g_object_get_data(G_OBJECT(focus->gobj()),"inde-preedit-active") || (keyval==GDK_KEY_Escape && g_object_get_data(G_OBJECT(focus->gobj()),"inde-inline-choice-open")))return false;')
    elif name == 'include/inde/ui/writing_workspace.hpp':
        replace('  bool semantic_tooltip(', '''  std::string semantic_hint_at(std::size_t);
  std::string semantic_entity_name(const project::TextAnnotation &,const std::string &,const std::string &) const;
  void install_semantic_hover(Gtk::TextView &,std::function<std::size_t()>);
  bool semantic_tooltip(''')
    elif name == 'src/ui/writing_workspace_clipboard.cpp':
        text='#include "ui/writing_semantic_ui_support.hpp"\n'+text
        replace('"Adicionar elemento da história à seleção…"', '"Novo elemento"')
        replace('    editor_actions[i].visible=[this,group]{return group=="all" || group==editor_specialization_;};', '''    editor_actions[i].visible=[this,group,i]{return i==13 || i==14 || i==17 || group=="all" || group==editor_specialization_;};
    if(i==13 || i==14 || i==17)editor_actions[i].available=[this]{Gtk::TextIter a,b;return current_document_ && editor_.get_buffer()->get_selection_bounds(a,b);};''')
        replace('  editor_actions_ = editor_actions;', '''  editor_actions.push_back({"Marcações neste trecho…",[this]{
    try {
      auto d=capture_editor_state();const auto state=capture_edit_state();
      const auto begin=std::min(state.selection.cursor,state.selection.bound),end=std::max(state.selection.cursor,state.selection.bound);
      std::vector<project::TextAnnotation> found;
      for(const auto &a:d.semantics.annotations) {
        if(a.status=="archived" || a.type_key=="inde.author.narrative-section")continue;
        const auto at=std::find_if(d.anchors.begin(),d.anchors.end(),[&](const auto &v){return v.id==a.anchor_id;});
        if(at!=d.anchors.end() && (begin==end?(begin>=at->start_offset && begin<at->end_offset):(begin<at->end_offset && end>at->start_offset)))found.push_back(a);
      }
      if(found.empty()){signal_status_message_.emit("Não há marcações neste trecho.");return;}
      auto *dialog=new OverlayDialog("Marcações neste trecho",*owner_window(),true);dialog->add_button("Fechar",Gtk::ResponseType::CANCEL);
      auto *box=dialog->get_content_area();const auto types=service_.writing().semantic_types();
      for(const auto &a:found) {
        const auto *type=project::find_annotation_type(types,a.type_key,a.type_version);
        std::string title=type?author::annotation_label(*type):a.type_key;
        if(auto speaker=a.fields.find("speaker");speaker!=a.fields.end() && !speaker->second.values.empty())title+=" · "+semantic_entity_name(a,"speaker",speaker->second.values.front());
        semantic_ui::button(*box,title,[this,dialog,id=a.id,doc=d.id]{
          semantic_ui::retire(dialog);if(current_document_ && current_document_->id==doc)show_semantic_annotation(id);
        });
      }
      dialog->signal_response().connect([dialog](int){dialog->hide();});dialog->present();
    }catch(const std::exception &e){show_error("Não foi possível consultar as marcações",e);}
  },"dialog-information-symbolic"});
  editor_actions_ = editor_actions;''')
    elif name == 'src/ui/writing_workspace_interaction.cpp':
        text='#include "semantic_name_picker.hpp"\n'+text
        replace('      summary = entry(box, "Resumo / informação do Projeto");', '      summary = entry(box, "Resumo / informação do Projeto");\n      name->set_name("semantic-new-element-name");')
        replace('      type->set_active(0);', '      type->set_active(0);\n      type->set_name("semantic-new-element-type");')
        replace('    Gtk::ComboBoxText *type{};', '    SemanticChoice *type{};')
        replace('      type = Gtk::make_managed<Gtk::ComboBoxText>();', '      type = Gtk::make_managed<SemanticChoice>();')
        replace('auto *purpose = Gtk::make_managed<Gtk::ComboBoxText>();', 'auto *purpose = Gtk::make_managed<SemanticChoice>();')
        replace('    IncrementalSelector *picker{};', '    IncrementalSelector *picker{};\n    SemanticNamePicker *display_name{};')
        replace('      box.append(*picker);', '''      box.append(*picker);
      display_name=Gtk::make_managed<SemanticNamePicker>(service_,"target");box.append(*display_name);''')
        replace('[this, picker, chosen, preview, types] {','[this, picker, chosen, preview, types, display_name] {')
        replace('            preview->set_text(', '            if(*chosen)display_name->choose((**chosen).id);\n            preview->set_text(')
        replace('                                       as_materialization, purpose,', '                                       as_materialization, purpose, display_name,')
        replace('        if (create)\n          commit_text_entity(c, std::move(d), plan);', '''        if(!create && display_name) {
          const auto name=display_name->choice("target");
          for(auto &a:d.semantics.annotations) {
            if(a.type_key!=(mat?"inde.semantic.materialization":"inde.semantic.entity-mention"))continue;
            const auto at=std::find_if(d.anchors.begin(),d.anchors.end(),[&](const auto &v){return v.id==a.anchor_id;});
            const auto target=a.fields.find("target");
            if(at!=d.anchors.end() && at->start_offset==c.range.start && at->end_offset==c.range.end && target!=a.fields.end() && target->second.values==std::vector<std::string>{entity.id}) {
              a.type_version=2;project::set_semantic_entity_names(a,{name});
            }
          }
        }
        if (create)
          commit_text_entity(c, std::move(d), plan);''')
        start=text.index('void WritingWorkspace::show_text_entity(')
        end=text.find('\nvoid WritingWorkspace::',start+10)
        if end<0:end=len(text)
        part=text[start:end]
        before='        dialog->hide();\n      } catch (const std::exception &e) {'
        after='''        dialog->hide();
        Glib::signal_idle().connect_once(sigc::track_obj([this,document=c.state.document.id]{
          if(!current_document_ || current_document_->id!=document || !owner_window())return;
          auto *host=find_modal_overlay(*owner_window());
          if(!host || !host->has_dialog())focus_common_sheet();
        },*this));
      } catch (const std::exception &e) {'''
        if part.count(before)!=1:raise RuntimeError('Entity success focus changed')
        text=text[:start]+part.replace(before,after)+text[end:]
    elif name == 'src/ui/writing_workspace_semantics.cpp':
        replace('  editor_.set_has_tooltip(true);\n  editor_.signal_query_tooltip().connect(\n      sigc::mem_fun(*this, &WritingWorkspace::semantic_tooltip), false);',
                '  install_semantic_hover(editor_,[]{return std::size_t(0);});')
    elif name == 'src/ui/writing_workspace_semantic_fields.cpp':
        text = '#include "semantic_name_picker.hpp"\n'+text
        replace('auto *select = Gtk::make_managed<Gtk::ComboBoxText>();', 'auto *select = Gtk::make_managed<SemanticChoice>();')
        replace('w.single = Gtk::make_managed<Gtk::ComboBoxText>();', 'w.single = Gtk::make_managed<SemanticChoice>();')
        replace('      select->set_active(0);', '      select->set_active(0);\n      select->set_name("semantic-type");')
        replace('    auto types = service_.writing().semantic_types();', '''    auto types = service_.writing().semantic_types();
    std::erase_if(types,[&](const auto &t){const auto *latest=project::latest_annotation_type(types,t.key);return latest && latest->version>t.version;});''')
        # Avoid using erase_if's moving vector as its own source of definitions.
        text=text.replace('std::erase_if(types,[&](const auto &t){const auto *latest=project::latest_annotation_type(types,t.key);return latest && latest->version>t.version;});',
          'const auto all_types=types;\n    std::erase_if(types,[&](const auto &t){const auto *latest=project::latest_annotation_type(all_types,t.key);return latest && latest->version>t.version;});')
        replace('    std::uint32_t selected_version = annotation ? annotation->type_version : 1;',
                '    const auto *latest=project::latest_annotation_type(types,*type_key);\n    std::uint32_t selected_version = latest?latest->version:1;')
        replace('      label(*box, field_name + (f.required ? " *" : "") +',
                '      if(type.system && type.version==2 && f.key==project::semantic_names_field)continue;\n      label(*box, field_name + (f.required ? " *" : "") +')
        replace('auto *row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 2);',
          'auto *row = Gtk::make_managed<Gtk::FlowBox>();\n        row->set_selection_mode(Gtk::SelectionMode::NONE);row->set_min_children_per_line(2);row->set_max_children_per_line(3);row->set_column_spacing(8);')
        start=text.index('        w.entities = std::make_shared<')
        end=text.index('      } else if ((f.kind', start)
        text=text[:start]+Path(__file__).with_name('semantic_entity_field.inc').read_text()+text[end:]
        replace('    dialog->add_button("Salvar anotação", Gtk::ResponseType::ACCEPT);', '''    if(!annotation && scope==project::AnnotationScope::Interval)dialog->add_button("Voltar",1001);
    dialog->add_button("Salvar anotação", Gtk::ResponseType::ACCEPT);''')
        replace('    auto widgets = std::make_shared<std::vector<FieldWidget>>();', '''    SemanticChoice *response_to=nullptr;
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
    auto widgets = std::make_shared<std::vector<FieldWidget>>();''')
        replace('                                       start, end, scope, ranges](int r) {',
                '                                       start, end, scope, ranges, response_to, previous_response, selection=state.selection](int r) {')
        replace('\n      if (r != Gtk::ResponseType::ACCEPT) {', '''
      if(r==1001) {
        try {
          if(!current_document_ || current_document_->id!=docid || edit_epoch_!=epoch || edit_revision_!=revision)
            throw std::runtime_error("O contexto mudou; reabra a seleção");
          auto buffer=editor_.get_buffer();buffer->select_range(buffer->get_iter_at_offset(gtk_text_offset(selection.cursor)),buffer->get_iter_at_offset(gtk_text_offset(selection.bound)));
          dialog->hide();edit_semantic_fields({}, {},scope);
        }catch(const std::exception &e){dialog->set_secondary_text(author::diagnostic(e.what()));dialog->keep_open_on_response();}
        return;
      }
      if (r != Gtk::ResponseType::ACCEPT) {''')
        # The chooser callback also has a response check; target the form only.
        # The exact indentation distinguishes chooser (8 spaces) from form (6).
        replace('        auto d = capture_editor_state();', '''        auto d = capture_editor_state();
        if(annotation_id)for(auto &a:d.semantics.annotations)if(a.id==*annotation_id)a.type_version=type.version;
        project::TextAnnotation names_value;names_value.type_key=type.key;names_value.type_version=type.version;names_value.fields=fields;
        std::vector<project::SemanticEntityName> names;
        for(const auto &w:*widgets)if(w.names)for(const auto &[id,n]:*w.names){(void)id;names.push_back(n);}
        project::set_semantic_entity_names(names_value,names);fields=std::move(names_value.fields);''')
        replace('                      d, fields)', '''                      d, [&]{auto legacy=fields;legacy.erase(project::semantic_names_field);return legacy;}())''')
        replace('        applied = true;\n        dialog->hide();', '''        applied = true;
        dialog->hide();
        Glib::signal_idle().connect_once(sigc::track_obj([this,docid]{
          if(!current_document_ || current_document_->id!=docid || !owner_window())return;
          auto *host=find_modal_overlay(*owner_window());
          if(!host || !host->has_dialog())focus_common_sheet();
        },*this));''')
        replace('        applying = true;', '''        if(!annotation_id && scope==project::AnnotationScope::Document) {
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
        applying = true;''')
    elif name == 'src/ui/writing_workspace_semantic_detail.cpp':
        replace('    for (auto &[key, v] : a.fields) {','    for (auto &[key, v] : a.fields) {\n      if(t && t->system && a.type_version==2 && key==project::semantic_names_field)continue;')
        replace('entity_label(v.values[i])','semantic_entity_name(a,key,v.values[i])')
        replace('v.kind == project::SemanticFieldKind::Enum', 'v.kind == project::SemanticFieldKind::Enum && t && t->system')
        text='#include "inde/project/semantic_editor.hpp"\n'+text
    return text

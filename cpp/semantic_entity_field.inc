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

application::ProjectService *project_service{};
Gtk::ComboBoxText editorial_selector;
Gtk::Box editorial_tree{Gtk::Orientation::VERTICAL, 3};
editorial::Snapshot editorial_snapshot;
bool rebuilding_editorial{};
inline static std::map<std::string, std::string> editorial_choices;
std::string editorial_view;
const editorial::Organization *current_organization() const {
  for (const auto &org : editorial_snapshot.organizations)
    if (org.structure == editorial_view)
      return &org;
  return nullptr;
}
void build_editorial_navigation(application::ProjectService &service) {
  project_service = &service;
  label(navigation, "Manuscrito").add_css_class("heading");
  editorial_selector.set_name("editorial-view-selector");
  for(auto *cell:editorial_selector.get_cells())if(auto *text=dynamic_cast<Gtk::CellRendererText *>(cell)) {
    text->property_ellipsize()=Pango::EllipsizeMode::MIDDLE;
    text->property_width_chars()=24;text->property_max_width_chars()=24;
  }
  navigation.append(editorial_selector);
  button(navigation, "Organizar manuscrito…", "editorial-manage",
         [this] { editorial_manager(); });
  navigation.append(editorial_tree);
  editorial_selector.signal_changed().connect([this] {
    if (rebuilding_editorial)
      return;
    editorial_view = editorial_selector.get_active_id();
    editorial_choices[project_path.string()] = editorial_view;
    rebuild_editorial_tree();
  });
  refresh_editorial_navigation();
}
void refresh_editorial_navigation() {
  if (!project_service)
    return;
  guard([this] {
    editorial_snapshot = editorial::read(*project_service);
    rebuilding_editorial = true;
    editorial_selector.remove_all();
    if (editorial_view.empty())
      editorial_view = editorial_choices[project_path.string()];
    if (!current_organization()) {
      editorial_view.clear();
      for (const auto &org : editorial_snapshot.organizations)
        if (org.principal) {
          editorial_view = org.structure;
          break;
        }
      // Initially show the principal of the work containing this document.
      for (const auto &org : editorial_snapshot.organizations)
        if (org.principal)
          for (const auto &p : org.placements)
            if (p.document == source_document.id)
              editorial_view = org.structure;
    }
    for (const auto &org : editorial_snapshot.organizations) {
      std::string work;
      for (const auto &w : project_service->catalog().works)
        if (w.id == org.work)
          work = w.title;
      editorial_selector.append(org.structure,
                                work + " · " + org.name +
                                    (org.principal ? " · principal" : ""));
    }
    editorial_selector.set_active_id(editorial_view);
    rebuilding_editorial = false;
    rebuild_editorial_tree();
  });
  rebuilding_editorial = false;
}
void rebuild_editorial_tree() {
  clear(editorial_tree);
  const auto *org = current_organization();
  auto doc_button = [this](Gtk::Box &box, const project::DocumentSummary &d) {
    auto &b =
        button(box, d.title, "editor-document-" + d.id, [this, id = d.id] {
          if (document_navigation) {
            const auto callback = document_navigation;
            defer_action([callback, id] { callback(id); });
          }
        });
    if (d.id == source_document.id)
      b.add_css_class("editor-current");
    if (auto *l = dynamic_cast<Gtk::Label *>(b.get_child())) {
      l->set_xalign(0);
      l->set_max_width_chars(23);
      l->set_ellipsize(Pango::EllipsizeMode::END);
    }
  };
  if (!org) {
    for (const auto &d : editorial_snapshot.documents)
      doc_button(editorial_tree, d);
    return;
  }
  std::set<std::string> placed, visited;
  std::function<void(Gtk::Box &, const std::optional<std::string> &,
                     std::size_t)>
      add;
  add = [&](Gtk::Box &box, const std::optional<std::string> &parent,
            std::size_t depth) {
    if (depth > 128)
      throw std::runtime_error(
          "A árvore editorial excedeu a profundidade segura.");
    for (const auto &n : org->nodes)
      if (n.parent_id == parent) {
        if (!visited.insert(n.id).second)
          throw std::runtime_error("Ciclo na árvore editorial.");
        auto *e = Gtk::make_managed<Gtk::Expander>(
            (n.designator.empty() ? "" : n.designator + " · ") + n.title);
        e->set_name("editorial-node-" + n.id);
        e->set_expanded(true);
        auto *children =
            Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 3);
        children->set_margin_start(10);
        e->set_child(*children);
        box.append(*e);
        for (const auto &p : org->placements)
          if (p.node && *p.node == n.id)
            for (const auto &d : editorial_snapshot.documents)
              if (d.id == p.document) {
                doc_button(*children, d);
                placed.insert(d.id);
              }
        add(*children, n.id, depth + 1);
      }
  };
  add(editorial_tree, {}, 0);
  auto *outside =
      Gtk::make_managed<Gtk::Expander>("Sem posição nesta estrutura");
  outside->set_expanded(false);
  auto *unplaced = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 3);
  outside->set_child(*unplaced);
  editorial_tree.append(*outside);
  for (const auto &d : editorial_snapshot.documents)
    if (!placed.contains(d.id))
      doc_button(*unplaced, d);
}
void editorial_manager() {
  refresh_editorial_navigation();
  begin_editor("Organização do manuscrito");
  label(
      editor,
      "Cada organização referencia os mesmos documentos. A estrutura principal "
      "é a escolha inicial; a seleção do Manuscrito não muda a principal.");
  const auto *org = current_organization();
  auto &works = choice("ed-work", "Obra", {}, org ? org->work : "");
  for (const auto &w : project_service->catalog().works)
    works.append(w.id, w.title);
  if (org)
    works.set_active_id(org->work);
  else
    works.set_active(0);
  entry("ed-name", "Nome de uma nova organização", "");
  button(editor, "Criar organização", "editorial-create", [this] {
    guard([this] {
      const auto created = project_service->structures().create_editorial(
          chosen("ed-work"), field("ed-name"));
      editorial_view = created.id;
      finish();
      refresh_editorial_navigation();
    });
  });
  if (org) {
    const auto structure = org->structure;
    button(editor, "Duplicar organização e suas referências",
           "editorial-duplicate", [this, structure] {
             guard([this, structure] {
               const auto created =
                   project_service->structures().duplicate_editorial(
                       structure, field("ed-name"), false);
               editorial::copy_placements(
                   *project_service, structure, created.id,
                   editorial::read(*project_service).revision);
               editorial_view = created.id;
               finish();
               refresh_editorial_navigation();
             });
           });
    button(editor, "Definir esta organização como principal",
           "editorial-principal",
           [this, structure] {
             guard([this, structure] {
               project_service->structures().activate_editorial(structure);
               finish();
               refresh_editorial_navigation();
             });
           })
        .set_sensitive(!org->principal);
    auto &docs = choice("ed-document", "Documento", {}, source_document.id);
    for (const auto &d : editorial_snapshot.documents)
      docs.append(d.id, d.title);
    docs.set_active_id(source_document.id);
    auto &nodes = choice("ed-node", "Colocar em",
                         {{"", "Sem posição nesta estrutura"}}, "");
    for (const auto &n : org->nodes)
      nodes.append(n.id, (n.designator.empty() ? "" : n.designator + " · ") +
                             n.title);
    for (const auto &p : org->placements)
      if (p.document == source_document.id && p.node)
        nodes.set_active_id(*p.node);
    entry("ed-position", "Ordem do documento dentro do elemento", "1000");
    button(editor, "Aplicar posição", "editorial-place", [this, structure] {
      guard([this, structure] {
        const auto node = chosen("ed-node");
        const auto order = number("ed-position");
        if (!std::isfinite(order) || order < 0 || order > 1e12 ||
            std::floor(order) != order)
          throw std::runtime_error(
              "Use uma ordem inteira entre 0 e 1.000.000.000.000.");
        editorial::place(*project_service,
                         {structure, chosen("ed-document"),
                          node.empty() ? std::nullopt : std::optional{node},
                          static_cast<std::int64_t>(order)},
                         editorial_snapshot.revision);
        finish();
        refresh_editorial_navigation();
      });
    });
    auto &parents = choice("ed-parent", "Pai do novo elemento",
                           {{"", "Raiz da estrutura"}}, "");
    for (const auto &n : org->nodes)
      parents.append(n.id, n.title);
    auto &types = choice("ed-type", "Tipo do elemento", {}, "");
    for (const auto &t : project_service->structural_element_types())
      types.append(t.id, t.name);
    types.set_active(0);
    entry("ed-node-name", "Título do novo elemento", "");
    button(editor, "Criar elemento nesta organização", "editorial-create-node",
           [this, structure] {
             guard([this, structure] {
               const auto *current = current_organization();
               if (!current || current->structure != structure)
                 throw std::runtime_error("A seleção editorial mudou.");
               const auto parent = chosen("ed-parent");
               static_cast<void>(project_service->create_structural_node(
                   current->work,
                   parent.empty() ? std::nullopt : std::optional{parent},
                   chosen("ed-type"), "", field("ed-node-name"), structure));
               finish();
               refresh_editorial_navigation();
             });
           });
  }
  for (bool redo : {false, true})
    button(editor, redo ? "Refazer colocação" : "Desfazer colocação",
           redo ? "editorial-redo" : "editorial-undo",
           [this, redo] {
             guard([this, redo] {
               editorial::step_history(*project_service, redo,
                                       editorial_snapshot.revision);
               finish();
               refresh_editorial_navigation();
             });
           })
        .set_sensitive(redo ? editorial_snapshot.can_redo
                            : editorial_snapshot.can_undo);
  footer([this] { finish(); }, "Fechar organização");
}

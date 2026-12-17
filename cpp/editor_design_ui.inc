std::string design_display_ink(const editor::Properties &p) const {
  const auto fill = editor::text(p, "fill"), ink = editor::text(p, "ink");
  const Gdk::RGBA background(
      fill == "transparent"
          ? (application_theme_is_dark() ? "#1a2028" : "#ffffff")
          : fill);
  const auto readable = readable_ink(
      Gdk::RGBA(ink == "transparent"
                    ? (application_theme_is_dark() ? "#e5e9ef" : "#20252b")
                    : ink),
      background);
  const auto hex = [](double value) {
    const char *digits = "0123456789abcdef";
    const auto byte =
        static_cast<unsigned>(std::clamp(value, 0., 1.) * 255 + .5);
    return std::string{digits[byte / 16], digits[byte % 16]};
  };
  return "#" + hex(readable.get_red()) + hex(readable.get_green()) +
         hex(readable.get_blue());
}
mutable std::optional<editor::Design> design_cache;
mutable std::int64_t design_cache_revision{-1};
const editor::Design &current_design() const {
  const auto revision = state.at("revision").as_integer();
  if (!design_cache || design_cache_revision != revision) {
    design_cache = editor::decode(state.at("design"));
    design_cache_revision = revision;
  }
  return *design_cache;
}
Glib::RefPtr<Gtk::CssProvider> design_theme_css = Gtk::CssProvider::create();
sigc::connection design_theme_changed;
std::map<std::string, std::string> design_classes;
void refresh_design_theme() {
  if(viewport)viewport->preserve();
  if (!life->alive)
    return;
  std::string css = ".editor-has-behind "
                    ".inde-native-item:not(.design-custom),.editor-has-behind "
                    ".inde-native-text,.editor-has-behind .inde-native-text "
                    "text{background:transparent;}";
  const auto &d = current_design();
  for (const auto &[id, klass] : design_classes)
    if (cards.contains(id)) {
      auto properties = editor::resolve(d, id);
      properties["ink"] = design_display_ink(properties);
      css += "." + klass + "{" + editor::css(properties, false) + "}." + klass +
             " textview,." + klass +
             " textview text{color:" + editor::text(properties, "ink") +
             ";background:transparent;}";
    }
  design_theme_css->load_from_data(css);
  canvas.queue_draw();
}
void commit_design(editor::Design design, std::function<void()> after = {}) {
  editor::validate(design);
  command("edit_design", {{"value", editor::encode(design)}}, "composition",
          [this, after](const V &) {
            if (after)
              after();
          });
}
void update_design_surface() {
  auto design = current_design();
  std::map<Gtk::Widget *, editor::Properties> values;
  // Reconciliation already indexes the canvas unit and its members. Reusing
  // that index avoids probing every card for every paragraph in long sheets.
  for (const auto &[key, widget] : rendered_units) {
    const auto members = rendered_members.find(key);
    if (widget->get_parent() == &canvas && members != rendered_members.end() &&
        members->second.size() == 1 && design.objects.contains(members->second.front()))
      values[widget] = editor::resolve(design, members->second.front());
  }
  bool behind = false;
  for (const auto &[id, p] : design.objects) {
    (void)p;
    const auto props = editor::resolve(design, id);
    behind = behind || (editor::text(props, "mode") != "flow" &&
                        editor::text(props, "wrap") == "behind");
  }
  if (behind)
    canvas.add_css_class("editor-has-behind");
  else
    canvas.remove_css_class("editor-has-behind");
  canvas.set_design(std::move(design), std::move(values));
  refresh_design_theme();
}
void apply_design(const std::string &id, Gtk::Box &body, std::string &css) {
  const auto &d = current_design();
  const auto p = editor::resolve(d, id);
  if (!d.objects.contains(id))
    return;
  const auto klass = "design-" + std::to_string(design_css_counter++);
  body.add_css_class(klass);
  body.add_css_class("design-custom");
  design_classes[id] = klass;
  auto display = p;
  display["ink"] = design_display_ink(p);
  auto text_style = display;
  for (const auto *key : {"fill", "stroke"})
    text_style[key] = "transparent";
  for (const auto *key :
       {"stroke_width", "radius", "padding", "shadow_opacity", "glow_size"})
    text_style[key] = 0;
  text_style["opacity"] = 1;
  css += "." + klass + "{" + editor::css(display, false) + "}." + klass +
         " textview,." + klass + " textview text{" +
         editor::css(text_style, false) + "}";
  const auto *paragraph = find(state, "paragraphs", id);
  if (paragraph) {
    const auto at = paragraph_views.find(text(*paragraph, "paragraph"));
    if (at != paragraph_views.end()) {
      auto *view = at->second;
      view->set_left_margin(
          static_cast<int>(editor::number(p, "p_indent_left")));
      view->set_right_margin(
          static_cast<int>(editor::number(p, "p_indent_right")));
      view->set_indent(static_cast<int>(editor::number(p, "p_first_line")));
      const auto align = editor::text(p, "p_align");
      if (align != "inherit")
        view->set_justification(align == "center"  ? Gtk::Justification::CENTER
                                : align == "right" ? Gtk::Justification::RIGHT
                                : align == "justify"
                                    ? Gtk::Justification::FILL
                                    : Gtk::Justification::LEFT);
      view->set_paragraph_line_height(
          static_cast<float>(editor::number(p, "p_line")));
      Pango::TabArray tabs(1, true);
      tabs.set_tab(0, Pango::TabAlign::LEFT,
                   static_cast<int>(editor::number(p, "p_tab")));
      view->set_tabs(tabs);
    }
  }
  auto drag = Gtk::GestureDrag::create();
  drag->set_button(1);
  drag->set_propagation_phase(Gtk::PropagationPhase::CAPTURE);
  auto *gesture = drag.get();
  struct Motion {
    bool enabled{}, resize{};
    double x{}, y{}, width{}, height{}, screen_x{}, screen_y{};
    std::int64_t revision{};
  };
  auto motion = std::make_shared<Motion>();
  drag->signal_drag_begin().connect([this, id, &body, motion,
                                     gesture](double x, double y) {
    const auto d = current_design();
    const auto p = editor::resolve(d, id);
    const auto mods = gesture->get_current_event_state();
    const bool alt =
        (mods & Gdk::ModifierType::CONTROL_MASK) != Gdk::ModifierType{};
    motion->enabled = alt && !busy && !draft && !editor::flag(p, "locked") &&
                      editor::text(p, "mode") != "flow";
    if (!motion->enabled) {
      gesture->set_state(Gtk::EventSequenceState::DENIED);
      return;
    }
    motion->resize =
        (mods & Gdk::ModifierType::SHIFT_MASK) != Gdk::ModifierType{};
    motion->x = editor::number(p, "x");
    motion->y = editor::number(p, "y");
    motion->width = editor::number(p, "width") > 0 ? editor::number(p, "width")
                                                   : body.get_width();
    motion->height = editor::number(p, "height") > 0
                         ? editor::number(p, "height")
                         : body.get_height();
    motion->revision = state.at("revision").as_integer();
    if (const auto event = gesture->get_current_event())
      event->get_position(motion->screen_x, motion->screen_y);
    selected = id;
    // A claimed drag bypasses TextView default focus. Keep Escape and object
    // history on this native object even after the previous view was rebuilt.
    body.grab_focus();
    (void)x;
    (void)y;
    gesture->set_state(Gtk::EventSequenceState::CLAIMED);
  });
  const auto offset = [gesture, motion](double &dx, double &dy) {
    if (const auto event = gesture->get_current_event()) {
      double x{}, y{};
      if (event->get_position(x, y)) {
        dx = x - motion->screen_x;
        dy = y - motion->screen_y;
      }
    }
  };
  drag->signal_drag_update().connect([this, id, motion, offset](double dx,
                                                                double dy) {
    if (!motion->enabled)
      return;
    offset(dx, dy);
    const auto &d = current_design();
    auto p = editor::resolve(d, id);
    if (motion->resize) {
      const auto width =
          std::max(40., editor::snap_coordinate(motion->width + dx, d.grid, {},
                                                5, d.snap));
      p["width"] = width;
      p["height"] = editor::flag(p, "proportional")
                        ? motion->height * width / motion->width
                        : std::max(32., motion->height + dy);
    } else {
      p["x"] = editor::snap_coordinate(motion->x + dx, d.grid,
                                       d.vertical_guides, 6, d.snap);
      p["y"] = editor::snap_coordinate(motion->y + dy, d.grid,
                                       d.horizontal_guides, 6, d.snap);
    }
    auto preview = [this](const std::string &key,
                          editor::Properties properties) {
      const auto at = cards.find(key);
      if (at == cards.end())
        return;
      auto *root = at->second;
      while (root->get_parent() && root->get_parent() != &canvas)
        root = root->get_parent();
      if (root->get_parent() == &canvas)
        canvas.preview(*root, std::move(properties));
    };
    preview(id, p);
    const auto group = editor::text(p, "group");
    if (!motion->resize && !group.empty())
      for (const auto &[other, props] : d.objects) {
        (void)props;
        if (other == id)
          continue;
        auto q = editor::resolve(d, other);
        if (editor::text(q, "group") == group) {
          q["x"] = editor::number(q, "x") + editor::number(p, "x") - motion->x;
          q["y"] = editor::number(q, "y") + editor::number(p, "y") - motion->y;
          preview(other, std::move(q));
        }
      }
    status.set_text(
        motion->resize
            ? "Tamanho: " + numeric_text(editor::number(p, "width")) + " × " +
                  numeric_text(editor::number(p, "height"))
            : "Posição: " + numeric_text(editor::number(p, "x")) + ", " +
                  numeric_text(editor::number(p, "y")));
  });
  drag->signal_cancel().connect([this, motion](Gdk::EventSequence *) {
    if (motion->enabled) {
      motion->enabled = false;
      update_design_surface();
      status.set_text("Movimento cancelado.");
    }
  });
  drag->signal_drag_end().connect([this, id, motion, offset](double dx,
                                                             double dy) {
    if (!motion->enabled)
      return;
    motion->enabled = false;
    offset(dx, dy);
    update_design_surface();
    guard([this, id, motion, dx, dy] {
      if (state.at("revision").as_integer() != motion->revision)
        throw std::runtime_error(
            "O documento mudou durante o arraste. Repita o movimento.");
      auto d = current_design();
      auto &p = d.objects[id];
      const auto resolved = editor::resolve(d, id);
      if (motion->resize) {
        const auto width =
            std::max(40., editor::snap_coordinate(motion->width + dx, d.grid,
                                                  {}, 5, d.snap));
        const auto height =
            std::max(32., editor::snap_coordinate(motion->height + dy, d.grid,
                                                  {}, 5, d.snap));
        p["width"] = width;
        p["height"] = editor::flag(resolved, "proportional")
                          ? motion->height * width / motion->width
                          : height;
      } else {
        const auto nx = editor::snap_coordinate(motion->x + dx, d.grid,
                                                d.vertical_guides, 6, d.snap),
                   ny = editor::snap_coordinate(motion->y + dy, d.grid,
                                                d.horizontal_guides, 6, d.snap);
        const auto group = editor::text(resolved, "group");
        if (!group.empty())
          for (auto &[other, props] : d.objects)
            if (other != id &&
                editor::text(editor::resolve(d, other), "group") == group) {
              const auto q = editor::resolve(d, other);
              props["x"] = editor::number(q, "x") + nx - motion->x;
              props["y"] = editor::number(q, "y") + ny - motion->y;
            }
        p["x"] = nx;
        p["y"] = ny;
      }
      commit_design(std::move(d));
    });
  });
  auto keys = Gtk::EventControllerKey::create();
  keys->set_propagation_phase(Gtk::PropagationPhase::CAPTURE);
  keys->signal_key_pressed().connect(
      [this, motion](guint key, guint, Gdk::ModifierType) {
        if (key != GDK_KEY_Escape || !motion->enabled)
          return false;
        motion->enabled = false;
        update_design_surface();
        status.set_text("Movimento cancelado.");
        return true;
      },
      false);
  body.add_controller(keys);
  body.add_controller(drag);
}
std::size_t design_css_counter{};
void design_editor(bool paragraph_only = false) {
  if (selected.empty())
    return;
  const auto id = selected;
  const auto design = current_design();
  const auto p = editor::resolve(design, id);
  begin_editor(paragraph_only ? "Parágrafo · " + title(id)
                              : "Aparência e posição · " + title(id));
  auto &style = choice("design-style", "Estilo do bloco", {{"", "Sem estilo"}},
                       editor::text(p, "style"));
  for (const auto &[key, s] : design.styles)
    style.append(key, s.name);
  style.set_active_id(editor::text(p, "style"));
  std::vector<std::string> numbers, strings, flags;
  auto n = [&](const char *key, const char *caption) {
    entry(std::string("design-") + key, caption,
          numeric_text(editor::number(p, key)));
    numbers.emplace_back(key);
  };
  auto str = [&](const char *key, const char *caption) {
    entry(std::string("design-") + key, caption, editor::text(p, key));
    strings.emplace_back(key);
  };
  auto flag = [&](const char *key, const char *caption) {
    check(std::string("design-") + key, caption, editor::flag(p, key));
    flags.emplace_back(key);
  };
  if (!paragraph_only) {
    choice("design-mode", "Posicionamento",
           {{"flow", "No fluxo"},
            {"anchor", "Flutuante, junto ao ponto na sequência"},
            {"free", "Livre na folha"}},
           editor::text(p, "mode"));
    choice("design-wrap", "Relação com o texto",
           {{"top_bottom", "Reservar acima e abaixo"},
            {"square", "Ao redor do retângulo, por bloco"},
            {"front", "Sobrepor à frente"},
            {"behind", "Atrás do conteúdo"}},
           editor::text(p, "wrap"));
    choice("design-reference", "Origem das medidas",
           {{"container", "Folha de trabalho"},
            {"anchor", "Ponto de inserção na sequência"}},
           editor::text(p, "reference"));
    label(editor, "Medidas em pixels da área de trabalho. Ctrl+arrastar move; "
                  "Ctrl+Shift+arrastar redimensiona. Em linhas lado a lado, "
                  "volte à coluna única antes de flutuar um objeto.");
    n("x", "Posição horizontal");
    n("y", "Posição vertical");
    n("width", "Largura (0 = automática)");
    n("height", "Altura mínima (0 = automática)");
    n("rotation", "Rotação em graus");
    n("z", "Camada");
    flag("proportional", "Preservar proporção no arraste");
    flag("locked", "Bloquear arraste");
    flag("flip_x", "Espelhar horizontalmente");
    flag("flip_y", "Espelhar verticalmente");
    str("group", "Grupo de movimento");
    str("fill", "Preenchimento (#RRGGBB ou transparent)");
    str("stroke", "Cor da borda");
    n("stroke_width", "Espessura da borda");
    n("radius", "Cantos arredondados");
    n("padding", "Espaço interno");
    n("opacity", "Opacidade (0 a 1)");
    choice("design-border_style", "Traçado",
           {{"solid", "Contínuo"},
            {"dashed", "Tracejado"},
            {"dotted", "Pontilhado"},
            {"double", "Duplo"}},
           editor::text(p, "border_style"));
    str("shadow_color", "Cor da sombra");
    n("shadow_opacity", "Intensidade da sombra (0 a 1)");
    n("shadow_x", "Sombra horizontal");
    n("shadow_y", "Sombra vertical");
    n("shadow_blur", "Desfoque da sombra");
    str("glow_color", "Cor do brilho");
    n("glow_size", "Tamanho do brilho");
    if (find(state, "figures", id)) {
      n("crop_left", "Recorte à esquerda (%)");
      n("crop_right", "Recorte à direita (%)");
      n("crop_top", "Recorte acima (%)");
      n("crop_bottom", "Recorte abaixo (%)");
      n("reflection", "Intensidade do reflexo (0 a 1)");
      n("reflection_gap", "Distância do reflexo");
    }
    flag("text_shadow", "Aplicar sombra também aos caracteres");
  }
  label(editor, "Texto e parágrafo").add_css_class("heading");
  str("font_family", "Família tipográfica (vazio = padrão)");
  n("font_size", "Tamanho da fonte em pontos (0 = padrão)");
  str("ink", "Cor dos caracteres (transparent = tema)");
  flag("bold", "Negrito de apresentação");
  flag("italic", "Itálico de apresentação");
  choice("design-p_align", "Alinhamento do parágrafo",
         {{"inherit", "Padrão do objeto"},
          {"left", "Esquerda"},
          {"center", "Centro"},
          {"right", "Direita"},
          {"justify", "Justificado"}},
         editor::text(p, "p_align"));
  n("p_before", "Espaço antes");
  n("p_after", "Espaço depois");
  n("p_indent_left", "Recuo esquerdo");
  n("p_indent_right", "Recuo direito");
  n("p_first_line", "Primeira linha (negativo = suspenso)");
  n("p_line", "Entrelinhas (fator)");
  n("p_tab", "Intervalo de tabulação");
  flag("include_output", "Incluir na saída");
  flag("page_before", "Começar em nova página na impressão");
  flag("keep_next", "Manter com o seguinte na impressão");
  flag("keep_lines", "Manter linhas juntas na impressão");
  flag("widow_orphan", "Evitar linhas órfãs e viúvas");
  auto edited = [this, id, p, numbers, strings, flags, paragraph_only] {
    auto d = current_design();
    auto &props = d.objects[id];
    props["style"] = chosen("design-style");
    for (const auto &k : numbers)
      if (number("design-" + k) != editor::number(p, k))
        props[k] = number("design-" + k);
    for (const auto &k : strings)
      if (field("design-" + k) != editor::text(p, k))
        props[k] = field("design-" + k);
    for (const auto &k : flags)
      if (checks.at("design-" + k)->get_active() != editor::flag(p, k))
        props[k] = checks.at("design-" + k)->get_active();
    const auto keys =
        paragraph_only ? std::vector<std::string>{"p_align"}
                       : std::vector<std::string>{"mode", "wrap", "reference",
                                                  "border_style", "p_align"};
    for (const auto &k : keys)
      if (chosen("design-" + k) != editor::text(p, k))
        props[k] = chosen("design-" + k);
    if (props.contains("mode") && props.at("mode").as_string() != "flow")
      for (const auto &r : state.at("rows").as_array())
        for (const auto &member : r.at("children").as_array())
          if (member.as_string() == id)
            throw std::runtime_error("Volte este objeto à coluna única antes "
                                     "de torná-lo flutuante.");
    return d;
  };
  if (!paragraph_only) {
    choice("design-group-action", "Alinhamento do grupo",
           {{"left", "Alinhar à esquerda"},
            {"center", "Alinhar centros horizontais"},
            {"right", "Alinhar à direita"},
            {"top", "Alinhar acima"},
            {"middle", "Alinhar centros verticais"},
            {"bottom", "Alinhar abaixo"},
            {"horizontal", "Distribuir horizontalmente"},
            {"vertical", "Distribuir verticalmente"}},
           "left");
    button(editor, "Aplicar alinhamento ao grupo", "design-align-group",
           [this, id, edited] {
             guard([this, id, edited] {
               auto d = edited();
               align_design_group(d, id, chosen("design-group-action"));
               commit_design(std::move(d), [this] { finish(); });
             });
           });
  }
  entry("design-style-name", "Nome para guardar como novo estilo", "");
  button(editor, "Guardar aparência como estilo", "design-create-style",
         [this, id, edited] {
           guard([this, id, edited] {
             auto d = edited();
             auto properties = editor::resolve(d, id);
             for (const auto *k :
                  {"style", "group", "x", "y", "z", "mode", "wrap", "reference",
                   "locked", "width", "height", "rotation", "flip_x", "flip_y"})
               properties.erase(k);
             const auto key = project::new_uuid();
             d.styles.emplace(key,
                              editor::Style{key, field("design-style-name"), "",
                                            properties});
             for (const auto &[property, value] : properties) {
               (void)value;
               d.objects[id].erase(property);
             }
             d.objects[id]["style"] = key;
             commit_design(std::move(d), [this] { finish(); });
           });
         });
  button(editor, "Atualizar estilo escolhido para os objetos vinculados",
         "design-update-style", [this, id, edited] {
           guard([this, id, edited] {
             auto d = edited();
             const auto key = chosen("design-style");
             if (key.empty())
               throw std::runtime_error("Escolha um estilo para atualizar.");
             auto properties = editor::resolve(d, id);
             for (const auto *k :
                  {"style", "group", "x", "y", "z", "mode", "wrap", "reference",
                   "locked", "width", "height", "rotation", "flip_x", "flip_y"})
               properties.erase(k);
             d.styles.at(key).properties = properties;
             for (const auto &[k, v] : properties) {
               (void)v;
               d.objects[id].erase(k);
             }
             commit_design(std::move(d), [this] { finish(); });
           });
         });
  button(editor, "Excluir estilo mantendo a aparência", "design-delete-style",
         [this] {
           guard([this] {
             auto d = current_design();
             const auto key = chosen("design-style");
             if (key.empty())
               throw std::runtime_error("Escolha um estilo para excluir.");
             const auto removed = d.styles.at(key);
             for (auto &[id, properties] : d.objects)
               if (properties.contains("style") &&
                   properties.at("style").as_string() == key) {
                 auto resolved = editor::resolve(d, id);
                 resolved.erase("style");
                 properties = std::move(resolved);
               }
             for (auto &[id, style] : d.styles)
               if (id != key && style.parent == key) {
                 auto properties = removed.properties;
                 for (const auto &[name, value] : style.properties)
                   properties[name] = value;
                 style.properties = std::move(properties);
                 style.parent = removed.parent;
               }
             d.styles.erase(key);
             commit_design(std::move(d), [this] { finish(); });
           });
         });
  button(editor, "Limpar ajustes locais e seguir apenas o estilo",
         "design-clear-local", [this, id] {
           guard([this, id] {
             auto d = current_design();
             d.objects[id] = {{"style", chosen("design-style")}};
             commit_design(std::move(d), [this] { finish(); });
           });
         });
  footer(
      [this, edited] {
        guard(
            [this, edited] { commit_design(edited(), [this] { finish(); }); });
      },
      "Aplicar aparência e parágrafo");
}
void align_design_group(editor::Design &d, const std::string &id,
                        const std::string &operation) {
  const auto group = editor::text(editor::resolve(d, id), "group");
  if (group.empty())
    throw std::runtime_error(
        "Defina o mesmo grupo nos objetos que deseja alinhar.");
  struct Rect {
    std::string id;
    double x, y, w, h;
  };
  std::vector<Rect> members;
  double left = 1e10, right = -1e10, top = 1e10, bottom = -1e10;
  for (const auto &[key, props] : d.objects) {
    (void)props;
    const auto p = editor::resolve(d, key);
    if (editor::text(p, "group") != group)
      continue;
    if (editor::text(p, "mode") == "flow" ||
        editor::text(p, "reference") != "container")
      throw std::runtime_error(
          "Para alinhar um grupo, use objetos flutuantes com origem na folha.");
    const double x = editor::number(p, "x"), y = editor::number(p, "y"),
                 w = editor::number(p, "width") > 0 ? editor::number(p, "width")
                     : cards.contains(key)          ? cards.at(key)->get_width()
                                                    : 200,
                 h = editor::number(p, "height") > 0
                         ? editor::number(p, "height")
                     : cards.contains(key) ? cards.at(key)->get_height()
                                           : 100;
    members.push_back({key, x, y, w, h});
    left = std::min(left, x);
    right = std::max(right, x + w);
    top = std::min(top, y);
    bottom = std::max(bottom, y + h);
  }
  if (members.size() < 2)
    throw std::runtime_error("O grupo precisa de pelo menos dois objetos.");
  const bool horizontal = operation == "horizontal",
             vertical = operation == "vertical";
  if (horizontal || vertical) {
    std::sort(members.begin(), members.end(),
              [horizontal](const auto &a, const auto &b) {
                return horizontal ? a.x < b.x : a.y < b.y;
              });
    double used = 0;
    for (const auto &m : members)
      used += horizontal ? m.w : m.h;
    const double gap = ((horizontal ? right - left : bottom - top) - used) /
                       static_cast<double>(members.size() - 1);
    double position = horizontal ? left : top;
    for (const auto &m : members) {
      d.objects[m.id][horizontal ? "x" : "y"] = position;
      position += (horizontal ? m.w : m.h) + gap;
    }
    return;
  }
  for (const auto &m : members) {
    auto &p = d.objects[m.id];
    if (operation == "left")
      p["x"] = left;
    else if (operation == "right")
      p["x"] = right - m.w;
    else if (operation == "center")
      p["x"] = (left + right - m.w) / 2;
    else if (operation == "top")
      p["y"] = top;
    else if (operation == "bottom")
      p["y"] = bottom - m.h;
    else if (operation == "middle")
      p["y"] = (top + bottom - m.h) / 2;
  }
}
void guides_editor() {
  const auto d = current_design();
  begin_editor("Réguas, grade e guias");
  check("guide-ruler", "Mostrar réguas", d.ruler);
  check("guide-visible", "Mostrar guias", d.guides);
  check("guide-snap", "Encaixar na grade e nas guias", d.snap);
  entry("guide-grid", "Passo da grade (px)", numeric_text(d.grid));
  auto text = [](const auto &values) {
    std::string s;
    for (auto v : values) {
      if (!s.empty())
        s += "; ";
      s += numeric_text(v);
    }
    return s;
  };
  entry("guide-x", "Guias verticais, separadas por ponto e vírgula",
        text(d.vertical_guides));
  entry("guide-y", "Guias horizontais, separadas por ponto e vírgula",
        text(d.horizontal_guides));
  label(editor, "Clique na régua superior ou lateral para acrescentar uma "
                "guia. Coordenadas são da folha, não de páginas impressas.");
  footer([this] {
    guard([this] {
      auto d = current_design();
      d.ruler = checks.at("guide-ruler")->get_active();
      d.guides = checks.at("guide-visible")->get_active();
      d.snap = checks.at("guide-snap")->get_active();
      d.grid = number("guide-grid");
      auto parse = [this](const std::string &name) {
        std::vector<double> values;
        const auto s = field(name);
        std::size_t start = 0;
        while (start < s.size()) {
          const auto end = s.find(';', start);
          auto part = s.substr(start, end == s.npos ? s.npos : end - start);
          const auto a = part.find_first_not_of(' '),
                     b = part.find_last_not_of(' ');
          if (a != part.npos)
            values.push_back(parse_number(part.substr(a, b - a + 1)));
          if (end == s.npos)
            break;
          start = end + 1;
        }
        return values;
      };
      d.vertical_guides = parse("guide-x");
      d.horizontal_guides = parse("guide-y");
      commit_design(std::move(d), [this] { finish(); });
    });
  });
}

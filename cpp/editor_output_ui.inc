std::optional<EditorViewportContinuity::Anchor> output_reading_anchor;
Gtk::Box output_page{Gtk::Orientation::VERTICAL, 6},
    output_actions{Gtk::Orientation::HORIZONTAL, 6},
    output_pages{Gtk::Orientation::VERTICAL, 18};
Gtk::ScrolledWindow output_scroll;
std::shared_ptr<editor::PaperOutput> prepared_paper;
V prepared_composition;
std::string prepared_html;
std::vector<std::filesystem::path> html_preview_files;
Gtk::Label output_diagnostics;
void build_output_view() {
  output_page.set_margin(10);
  output_page.append(output_actions);
  output_page.append(output_diagnostics);
  output_diagnostics.set_wrap(true);
  output_diagnostics.set_xalign(0);
  output_diagnostics.set_name("editor-output-diagnostics");
  output_scroll.set_vexpand(true);
  output_scroll.set_child(output_pages);
  output_page.append(output_scroll);
  stack.add(output_page, "output");
  button(output_actions, "Voltar à escrita", "editor-output-close",
         [this] {
           stack.set_visible_child("document");
           if(viewport && output_reading_anchor)viewport->restore(*output_reading_anchor);
           output_reading_anchor.reset();owner.focus_text(-1,false);
         });
  button(output_actions, "Preparar impressão", "editor-paper-view",
         [this] { output_view(false); });
  button(output_actions, "Preparar HTML", "editor-html-view",
         [this] { output_view(true); });
  button(output_actions, "Página e saída…", "editor-output-profile",
         [this] { output_profile_editor(); });
  button(output_actions, "Gravar PDF…", "editor-output-pdf",
         [this] { export_output(false); });
  button(output_actions, "Gravar HTML…", "editor-output-html",
         [this] { export_output(true); });
}
void output_view(bool html) {
  guard([this, html] {
    if (busy || draft || choosing_image)
      throw std::runtime_error(
          "Conclua a edição aberta antes de preparar a saída.");
    if(stack.get_visible_child_name()=="document" && viewport)output_reading_anchor=viewport->snapshot();
    {
      std::lock_guard lock(runtime->mutex);
      prepared_composition = runtime->session->output_snapshot();
    }
    const auto design = current_design();
    prepared_html =
        editor::prepare_html(source_document, prepared_composition, design);
    clear(output_pages);
    if (html) {
      prepared_paper.reset();
      output_diagnostics.set_text(
          "Preparação HTML · o arquivo usa fluxo responsivo. A conferência "
          "exata da leitura pode ser aberta no navegador.");
      auto &heading = label(output_pages, source_document.title);
      heading.add_css_class("title-1");
      auto &summary =
          label(output_pages,
                "Largura de leitura: " + numeric_text(design.html.width) +
                    " px · fonte: " + design.html.font + " · texto: " +
                    design.html.ink + " · fundo: " + design.html.background);
      summary.set_name("editor-html-profile-summary");
      for (const auto &identity :
           prepared_composition.at("author_order").as_array()) {
        const auto id = identity.as_string();
        const auto properties = editor::resolve(design, id);
        if (!editor::flag(properties, "include_output"))
          continue;
        const V *block = nullptr;
        for (const auto &b : prepared_composition.at("blocks").as_array())
          if (text(b, "id") == id)
            block = &b;
        if (!block)
          continue;
        const auto kind = text(*block, "kind");
        if (kind == "text") {
          auto markup = editor::paragraph_html(
              source_document,
              static_cast<std::size_t>(block->at("start").as_integer()),
              static_cast<std::size_t>(block->at("end").as_integer()));
          for (const auto &[from, to] :
               std::vector<std::pair<std::string, std::string>>{
                   {"<p>", ""},
                   {"</p>", ""},
                   {"<strong>", "<b>"},
                   {"</strong>", "</b>"},
                   {"<em>", "<i>"},
                   {"</em>", "</i>"}}) {
            std::size_t pos = 0;
            while ((pos = markup.find(from, pos)) != markup.npos) {
              markup.replace(pos, from.size(), to);
              pos += to.size();
            }
          }
          auto &paragraph = label(output_pages, "");
          paragraph.set_markup(markup);
          paragraph.set_selectable(true);
          paragraph.set_max_width_chars(
              static_cast<int>(std::clamp(design.html.width / 9., 25., 140.)));
        } else if (kind == "image") {
          const auto data = Glib::Base64::decode(text(*block, "data"));
          auto texture = Gdk::Texture::create_from_bytes(
              Glib::Bytes::create(data.data(), data.size()));
          auto *image = Gtk::make_managed<EditorImage>(texture, properties,
                                                       text(*block, "alt"));
          output_pages.append(*image);
          label(output_pages, text(*block, "caption"));
        } else if (kind == "equation") {
          auto *math = Gtk::make_managed<MathPreview>();
          math->set_source(text(*block, "source"),
                           text(*block, "mode") == "inline");
          output_pages.append(*math);
        } else if (kind == "table") {
          label(output_pages, text(*block, "title")).add_css_class("heading");
          auto *grid = Gtk::make_managed<Gtk::Grid>();
          grid->set_column_homogeneous(true);
          grid->set_column_spacing(12);
          grid->set_row_spacing(6);
          int row = 0;
          for (const auto &r : block->at("row_ids").as_array()) {
            int col = 0;
            for (const auto &c : block->at("column_ids").as_array()) {
              for (const auto &cell : block->at("cells").as_array())
                if (cell.at("row").as_string() == r.as_string() &&
                    cell.at("column").as_string() == c.as_string()) {
                  auto *value =
                      Gtk::make_managed<Gtk::Label>(text(cell, "text"));
                  value->set_wrap(true);
                  value->set_xalign(0);
                  value->set_selectable(true);
                  grid->attach(*value, col, row);
                }
              ++col;
            }
            ++row;
          }
          output_pages.append(*grid);
        } else if (kind == "result")
          label(output_pages, text(*block, "text")).set_selectable(true);
      }
      button(output_pages, "Conferir HTML no navegador",
             "editor-html-browser-preview", [this] {
               guard([this] {
                 const auto path =
                     std::filesystem::temp_directory_path() /
                     ("inde-previa-" + project::new_uuid() + ".html");
                 std::ofstream out(path, std::ios::binary);
                 out << prepared_html;
                 out.close();
                 if (!out)
                   throw std::runtime_error(
                       "Não foi possível preparar a prévia HTML.");
                 html_preview_files.push_back(path);
                 Gio::AppInfo::launch_default_for_uri(
                     Gio::File::create_for_path(path.string())->get_uri());
               });
             });

    } else {
      prepared_paper = std::make_shared<editor::PaperOutput>(
          editor::prepare_paper(source_document, prepared_composition, design));
      std::string diagnostics = std::to_string(prepared_paper->pages.size()) +
                                " página(s) · mesma composição usada no PDF";
      std::set<std::string> unique(prepared_paper->diagnostics.begin(),
                                   prepared_paper->diagnostics.end());
      for (const auto &message : unique)
        diagnostics += "\n" + message;
      output_diagnostics.set_text(diagnostics);
      for (const auto &surface : prepared_paper->pages) {
        auto *page = Gtk::make_managed<Gtk::DrawingArea>();
        page->set_name("editor-paper-page");
        const double width = design.paper.width, height = design.paper.height;
        page->set_content_width(static_cast<int>(width));
        page->set_content_height(static_cast<int>(height));
        page->set_halign(Gtk::Align::CENTER);
        page->set_draw_func(
            [surface, width, height](const Cairo::RefPtr<Cairo::Context> &cr,
                                     int w, int h) {
              const auto scale = std::min(w / width, h / height);
              cairo_save(cr->cobj());
              cairo_scale(cr->cobj(), scale, scale);
              cairo_set_source_surface(cr->cobj(), surface.get(), 0, 0);
              cairo_paint(cr->cobj());
              cairo_restore(cr->cobj());
            });
        output_pages.append(*page);
      }
    }
    stack.set_visible_child("output");
  });
}
void export_output(bool html) {
  guard([this, html] {
    if (busy || draft || choosing_image)
      throw std::runtime_error("Conclua a edição aberta antes de exportar.");
    if(stack.get_visible_child_name()=="document" && viewport)output_reading_anchor=viewport->snapshot();
    {
      std::lock_guard lock(runtime->mutex);
      prepared_composition = runtime->session->output_snapshot();
    }
    const auto design = current_design();
    prepared_html =
        editor::prepare_html(source_document, prepared_composition, design);
    if (!html)
      prepared_paper = std::make_shared<editor::PaperOutput>(
          editor::prepare_paper(source_document, prepared_composition, design));
    chooser_response.disconnect();
    choosing_image = true;
    if (owner.editing_changed)
      owner.editing_changed(true);
    chooser = Gtk::FileChooserNative::create(
        html ? "Exportar HTML" : "Exportar PDF", window,
        Gtk::FileChooser::Action::SAVE, "Gravar", "Cancelar");
    chooser->set_current_name(html ? "Documento.html" : "Documento.pdf");
    chooser->set_modal(true);
    chooser_response =
        chooser->signal_response().connect([this, html](int response) {
          choosing_image = false;
          chooser->hide();
          if (owner.editing_changed)
            owner.editing_changed(busy || draft);
          if (response != static_cast<int>(Gtk::ResponseType::ACCEPT))
            return;
          guard([this, html] {
            const auto file = chooser->get_file();
            if (!file || file->get_path().empty())
              throw std::runtime_error("Escolha um arquivo local.");
            const std::filesystem::path path = file->get_path();
            if (path.extension() == ".inde")
              throw std::runtime_error(
                  "A saída não pode substituir um arquivo de projeto .inde.");
            if (html) {
              const auto temporary =
                  path.string() + ".inde-tmp-" + project::new_uuid();
              try {
                std::ofstream out(temporary, std::ios::binary);
                out.write(prepared_html.data(),
                          static_cast<std::streamsize>(prepared_html.size()));
                out.close();
                if (!out)
                  throw std::runtime_error("Falha ao gravar o HTML.");
                std::filesystem::rename(temporary, path);
              } catch (...) {
                std::error_code error;
                std::filesystem::remove(temporary, error);
                throw;
              }
            } else
              prepared_paper->write_pdf(path);
            status.set_text("Saída gravada: " + path.string());
          });
        });
    chooser->show();
  });
}
void output_profile_editor() {
  const auto d = current_design();
  begin_editor("Página de impressão e leitura HTML");
  label(editor, "Estas medidas pertencem à preparação de saída; a folha de "
                "escrita continua livre. Página e margens em milímetros.");
  const auto mm = [](double pt) { return pt * 25.4 / 72.; };
  for (const auto &[key, caption, v] :
       std::vector<std::tuple<std::string, std::string, double>>{
           {"width", "Largura do papel", d.paper.width},
           {"height", "Altura do papel", d.paper.height},
           {"left", "Margem esquerda", d.paper.left},
           {"right", "Margem direita", d.paper.right},
           {"top", "Margem superior", d.paper.top},
           {"bottom", "Margem inferior", d.paper.bottom}})
    entry("paper-" + key, caption, numeric_text(mm(v)));
  entry("paper-header", "Cabeçalho", d.paper.header);
  entry("paper-footer", "Rodapé", d.paper.footer);
  check("paper-numbers", "Numerar páginas", d.paper.numbers);
  entry("html-width", "Largura máxima do HTML (px)",
        numeric_text(d.html.width));
  choice("html-font", "Fonte do HTML",
         {{"serif", "Serifada"},
          {"sans-serif", "Sem serifa"},
          {"monospace", "Monoespaçada"}},
         d.html.font);
  entry("html-ink", "Cor do texto HTML", d.html.ink);
  entry("html-background", "Fundo HTML", d.html.background);
  footer(
      [this] {
        guard([this] {
          auto d = current_design();
          const auto pt = [this](const std::string &key) {
            return number("paper-" + key) * 72 / 25.4;
          };
          d.paper = {pt("width"),
                     pt("height"),
                     pt("left"),
                     pt("right"),
                     pt("top"),
                     pt("bottom"),
                     field("paper-header"),
                     field("paper-footer"),
                     checks.at("paper-numbers")->get_active()};
          d.html = {number("html-width"), chosen("html-font"),
                    field("html-ink"), field("html-background")};
          commit_design(std::move(d), [this] { finish(); });
        });
      },
      "Aplicar perfis de saída");
}

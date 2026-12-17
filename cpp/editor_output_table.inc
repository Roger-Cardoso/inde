void table(const V &block, const Properties &properties) {
  const auto &appearance = block.at("appearance").as_object();
  const auto text = [&](const char *key) {
    return appearance.at(key).as_string();
  };
  const auto n = [&](const char *key) { return number(appearance, key) * .75; };
  const auto &rows = block.at("row_ids").as_array(),
             &columns = block.at("column_ids").as_array();
  need(!columns.empty() && !rows.empty(), "Tabela sem linhas ou colunas.");
  const bool header = block.at("header").as_boolean();
  const double available =
      number(properties, "width") > 0
          ? std::min(width(), number(properties, "width") * .75)
          : width();
  const double padding_x = n("padding_x"), padding_y = n("padding_y");
  const auto &weights = appearance.at("column_weights").as_array();
  std::vector<double> widths;
  for (std::size_t i = 0; i < columns.size(); ++i)
    widths.push_back(
        available *
        (weights.empty()
             ? 1. / static_cast<double>(columns.size())
             : number(Properties{{"n", weights.at(i)}}, "n") / 100.));
  struct Cell {
    std::shared_ptr<PangoLayout> layout;
    Properties overrides;
    double height{}, width{};
  };
  struct Row {
    std::vector<Cell> cells;
    double height{};
    bool header{};
    std::size_t index{};
  };
  auto compose = [&](std::size_t r) {
    Row row;
    row.header = header && r == 0;
    row.index = r;
    row.height = n("min_row_height");
    const auto row_id = rows[r].as_string();
    const auto &heights = appearance.at("row_heights").as_object();
    if (heights.contains(row_id))
      row.height = number(heights, row_id) * .75;
    for (std::size_t c = 0; c < columns.size(); ++c) {
      const V *cell = nullptr;
      for (const auto &item : block.at("cells").as_array())
        if (item.at("row").as_string() == row_id &&
            item.at("column").as_string() == columns[c].as_string())
          cell = &item;
      need(cell, "Célula ausente na saída.");
      const auto &overrides = appearance.at("cells").as_object();
      const auto id = cell->at("id").as_string();
      const auto props =
          overrides.contains(id) ? overrides.at(id).as_object() : Properties{};
      auto layout = std::shared_ptr<PangoLayout>(
          pango_cairo_create_layout(cr),
          [](PangoLayout *p) { g_object_unref(p); });
      pango_cairo_context_set_resolution(pango_layout_get_context(layout.get()),
                                         72);
      const auto family = text("font") == "mono"    ? "Monospace"
                          : text("font") == "serif" ? "Serif"
                                                    : "Sans";
      auto *font = pango_font_description_from_string(
          (std::string(family) + " " + dec(n("font_size"))).c_str());
      if (props.contains("bold")
              ? props.at("bold").as_boolean()
              : row.header && appearance.at("header_bold").as_boolean())
        pango_font_description_set_weight(font, PANGO_WEIGHT_BOLD);
      if (props.contains("italic") && props.at("italic").as_boolean())
        pango_font_description_set_style(font, PANGO_STYLE_ITALIC);
      pango_layout_set_font_description(layout.get(), font);
      pango_font_description_free(font);
      pango_layout_set_width(
          layout.get(),
          std::max(PANGO_SCALE, static_cast<int>((widths[c] - 2 * padding_x) *
                                                 PANGO_SCALE)));
      pango_layout_set_wrap(layout.get(), PANGO_WRAP_WORD_CHAR);
      pango_layout_set_line_spacing(
          layout.get(), static_cast<float>(number(appearance, "line_height")));
      const auto align =
          props.contains("align") ? props.at("align").as_string() : "left";
      pango_layout_set_alignment(layout.get(),
                                 align == "right"    ? PANGO_ALIGN_RIGHT
                                 : align == "center" ? PANGO_ALIGN_CENTER
                                                     : PANGO_ALIGN_LEFT);
      pango_layout_set_justify(layout.get(), align == "justify");
      const auto &value = cell->at("text").as_string();
      pango_layout_set_text(layout.get(), value.data(),
                            static_cast<int>(value.size()));
      int w{}, h{};
      pango_layout_get_size(layout.get(), &w, &h);
      const double height = h / static_cast<double>(PANGO_SCALE);
      row.height = std::max(row.height, height + 2 * padding_y);
      row.cells.push_back({std::move(layout), props, height, widths[c]});
    }
    return row;
  };
  auto draw = [&](const Row &row) {
    double x = design.paper.left;
    for (const auto &cell : row.cells) {
      const auto property = [&](const char *key, const std::string &fallback) {
        return cell.overrides.contains(key) ? cell.overrides.at(key).as_string()
                                            : fallback;
      };
      color(cr, property("fill", text(row.header ? "header_fill"
                                      : appearance.at("zebra").as_boolean() &&
                                              row.index % 2
                                          ? "band_fill"
                                          : "fill_color")));
      cairo_rectangle(cr, x, y, cell.width, row.height);
      cairo_fill(cr);
      const auto kind = text("border_kind");
      if (kind == "grid" || kind == "horizontal") {
        color(cr, text("border_color"));
        cairo_set_line_width(cr, n("border_width"));
        const double dash[]{3, 3}, dots[]{1, 2};
        const auto style = text("border_style");
        cairo_set_dash(cr,
                       style == "dashed"   ? dash
                       : style == "dotted" ? dots
                                           : nullptr,
                       style == "solid" ? 0 : 2, 0);
        if (kind == "grid")
          cairo_rectangle(cr, x, y, cell.width, row.height);
        else {
          cairo_move_to(cr, x, y + row.height);
          cairo_line_to(cr, x + cell.width, y + row.height);
        }
        cairo_stroke(cr);
        cairo_set_dash(cr, nullptr, 0, 0);
      }
      color(cr,
            property("color", text(row.header ? "header_text" : "text_color")));
      const auto valign = property("vertical", text("cell_vertical"));
      const double offset = valign == "end" || valign == "bottom"
                                ? row.height - cell.height - padding_y
                            : valign == "center" || valign == "middle"
                                ? (row.height - cell.height) / 2
                                : padding_y;
      cairo_move_to(cr, x + padding_x, y + offset);
      pango_cairo_show_layout(cr, cell.layout.get());
      x += cell.width;
    }
    y += row.height;
  };
  if (appearance.at("show_title").as_boolean() && text("caption_side") == "top")
    paragraph(block.at("title").as_string(), properties);
  const auto first = compose(0);
  for (std::size_t r = 0; r < rows.size(); ++r) {
    const auto row = r == 0 ? first : compose(r);
    need(row.height + (header && r > 0 ? first.height : 0) <=
             bottom() - design.paper.top,
         "Uma linha da tabela é maior que a área útil da página. Amplie a "
         "página ou reduza a tabela.");
    if (y + row.height > bottom()) {
      next();
      if (header && r > 0)
        draw(first);
    }
    draw(row);
  }
  if (appearance.at("show_title").as_boolean() &&
      text("caption_side") == "bottom")
    paragraph(block.at("title").as_string(), properties);
  y += 8;
}

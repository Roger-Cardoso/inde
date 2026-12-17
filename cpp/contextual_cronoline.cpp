#include "ui/contextual_planning_page.hpp"

#include "cronoline.hpp"
#include "inde/application/project_service.hpp"
#include "inde/ui/accessibility.hpp"
#include "inde/ui/narrative_projection_workspace.hpp"
#include "inde/ui/overlay_dialog.hpp"
#include <algorithm>
#include <cairomm/surface.h>
#include <cmath>
#include <iterator>
#include <limits>
#include <utility>

namespace inde::ui {
namespace {
using namespace cronoline;
constexpr double lane_height = 200;
constexpr double left = 160;
constexpr auto blue = "#2a78c4";

Glib::ustring choice_title(const Glib::ustring &label) {
  return label.size() <= 23 ? label : label.substr(0, 22) + "…";
}

void set_ink(const Cairo::RefPtr<Cairo::Context> &cr, const std::string &color,
             double alpha = 1) {
  Gdk::RGBA rgba;
  if (!rgba.set(color))
    rgba.set(blue);
  cr->set_source_rgba(rgba.get_red(), rgba.get_green(), rgba.get_blue(), alpha);
}

void draw_text(const Cairo::RefPtr<Cairo::Context> &cr, double x, double y,
               double width, const std::string &label) {
  if (width <= 0 || label.empty())
    return;
  const auto layout = Pango::Layout::create(cr);
  layout->set_text(label);
  layout->set_font_description(Pango::FontDescription("Sans 10"));
  layout->set_width(static_cast<int>(width * Pango::SCALE));
  layout->set_ellipsize(Pango::EllipsizeMode::END);
  layout->set_single_paragraph_mode(true);
  cr->move_to(x, y);
  layout->show_in_cairo_context(cr);
}

std::pair<double, double> handle(const Fields &point, const std::string &key,
                                 double x) {
  const auto found = point.find(key);
  if (found != point.end()) {
    try {
      const auto &offset = found->second.as_object();
      return {std::clamp(number(offset, "x", x), -1e8, 1e8),
              std::clamp(number(offset, "y"), -1e8, 1e8)};
    } catch (const std::exception &) {
      // Old projection files may omit a Bézier handle.
    }
  }
  return {x, 0};
}

class ProjectionPanel final : public Gtk::Box {
public:
  ProjectionPanel(Gtk::Window &owner, Attachment attachment,
                  const application::ContextualSnapshot &plan)
      : Gtk::Box(Gtk::Orientation::VERTICAL, 8), owner_(owner),
        attachment_(std::move(attachment)), projection_(attachment_.projection),
        participations_(plan.participations) {
    for (const auto *label : {"Faixas", "Traçados", "Marcos", "Divisores"})
      kind_.append(label);
    kind_.set_name("projection-kind");
    track_.set_name("projection-track");
    line_.set_name("projection-line");
    element_.set_name("projection-element");
    kind_.set_active(static_cast<int>(Kind::Track));
    kind_.signal_changed().connect([this] { select_kind(); });
    for (const auto &[label, chooser] : {std::pair{"Editar", &kind_},
                                         {"Faixa", &track_},
                                         {"Traçado", &line_},
                                         {"Elemento", &element_}}) {
      auto *column = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 2);
      append_labeled_form_field(*column, label, *chooser);
      selection_.append(*column);
      rows_.emplace(chooser, column);
    }
    track_.signal_changed().connect([this] {
      if (!refreshing_) {
        refresh_lines();
        load_form();
      }
    });
    line_.signal_changed().connect([this] {
      if (!refreshing_) {
        refresh_elements();
        load_form();
      }
    });
    element_.signal_changed().connect([this] {
      if (!refreshing_)
        load_form();
    });
    append(selection_);
    chart_.set_draw_func([this](const auto &cr, int width, int height) {
      draw(cr, width, height, true);
    });
    chart_.set_content_width(700);
    chart_.set_name("projection-chart");
    chart_.set_vexpand(true);
    set_vexpand(true);
    workspace_.set_vexpand(true);
    viewport_.set_vexpand(true);
    set_accessible_label(chart_, "Faixas e marcos da projeção narrativa");
    tools_.append("move", "Selecionar e mover");
    tools_.append("point", "Inserir marco no traçado");
    tools_.append("divider", "Inserir divisor");
    tools_.set_active_id("move");
    tools_.set_name("projection-tool");
    selection_.append(tools_);
    auto click = Gtk::GestureClick::create();
    click->set_button(1);
    click->signal_pressed().connect([this](int, double x, double y) {
      if (tools_.get_active_id() != "move")
        insert_at(x, y);
    });
    chart_.add_controller(click);
    auto drag = Gtk::GestureDrag::create();
    drag->signal_drag_begin().connect([this](double x, double y) {
      drag_recorded_ = false;
      if (tools_.get_active_id() != "move")
        return;
      if (pick(x, y)) {
        drag_view_ = bounds();
        drag_x_ = x_.get_value();
        drag_y_ = y_.get_value();
        drag_before_x_ = before_x_.get_value();
        drag_before_y_ = before_y_.get_value();
        drag_after_x_ = after_x_.get_value();
        drag_after_y_ = after_y_.get_value();
        if (drag_type_ == "line" && line())
          drag_points_ = line()->points;
      }
    });
    drag->signal_drag_update().connect([this](double dx, double dy) {
      if (!drag_view_)
        return;
      const auto [first, last] = *drag_view_;
      const auto delta =
          dx * (last - first) / std::max(1.0, chart_.get_width() - left - 37);
      if (drag_type_ == "cp1") {
        before_x_.set_value(drag_before_x_ + delta);
        before_y_.set_value(drag_before_y_ + dy);
      } else if (drag_type_ == "cp2") {
        after_x_.set_value(drag_after_x_ + delta);
        after_y_.set_value(drag_after_y_ + dy);
      } else if (drag_type_ == "line" && line() && !drag_points_.empty()) {
        remember();
        const auto shift =
            std::clamp(delta, -1e8 - number(drag_points_.front(), "x"),
                       1e8 - number(drag_points_.back(), "x"));
        for (std::size_t i = 0; i < drag_points_.size(); ++i)
          line()->points[i]["x"] = number(drag_points_[i], "x") + shift;
        dirty_ = true;
        chart_.queue_draw();
      } else {
        x_.set_value(drag_x_ + delta);
        if (drag_type_ == "point" && rows_.at(&y_)->get_visible())
          y_.set_value(std::clamp(drag_y_ + dy, -65.0, 65.0));
      }
    });
    drag->signal_drag_end().connect([this](double, double) { finish_drag(); });
    drag->signal_cancel().connect([this](Gdk::EventSequence *) {
      if (drag_recorded_ && !undo_states_.empty())
        restore(false);
      finish_drag();
    });
    chart_.add_controller(drag);
    viewport_.set_policy(Gtk::PolicyType::AUTOMATIC,
                         Gtk::PolicyType::AUTOMATIC);
    viewport_.set_min_content_height(315);
    viewport_.set_min_content_width(300);
    viewport_.set_hexpand(true);
    viewport_.set_child(chart_);
    workspace_.append(viewport_);

    const auto configure_position = [](Gtk::SpinButton &input) {
      input.set_range(-1e8, 1e8);
      input.set_digits(2);
      input.set_increments(1, 20);
      input.set_width_chars(12);
    };
    for (auto *input : {&x_, &y_, &before_x_, &before_y_, &after_x_, &after_y_})
      configure_position(*input);
    name_.set_name("projection-name");
    x_.set_name("projection-x");
    y_.set_name("projection-y");
    link_.set_name("projection-link");
    geometry_.set_name("projection-geometry");
    for (auto *entry : {&name_, &segment_}) {
      entry->set_max_length(512);
      entry->set_width_chars(14);
    }
    geometry_.append("straight", "Reto");
    geometry_.append("ecg", "Quebrado");
    geometry_.append("wavy", "Curvo");
    shape_.append("sphere_solid", "Círculo preenchido");
    shape_.append("sphere_hollow", "Círculo vazado");
    shape_.append("triangle_solid", "Triângulo preenchido");
    shape_.append("triangle_hollow", "Triângulo vazado");
    for (const auto &[label, widget] :
         {std::pair<const char *, Gtk::Widget *>{"Nome", &name_},
          {"Cor", &color_},
          {"Traçado", &geometry_},
          {"Símbolo", &shape_},
          {"Posição horizontal", &x_},
          {"Desvio vertical", &y_},
          {"Rótulo do segmento seguinte", &segment_},
          {"Trecho da composição", &link_}}) {
      auto *row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 2);
      append_labeled_form_field(*row, label, *widget);
      properties_.append(*row);
      rows_.emplace(widget, row);
    }
    for (const auto &[label, widget] :
         {std::pair{"Entrada horizontal", &before_x_},
          {"Entrada vertical", &before_y_},
          {"Saída horizontal", &after_x_},
          {"Saída vertical", &after_y_}})
      append_labeled_form_field(handle_fields_, label, *widget);
    handles_.set_child(handle_fields_);
    properties_.append(handles_);
    link_.append("", "Sem vínculo");
    for (const auto &part : participations_)
      link_.append(part.id, choice_title(std::to_string(part.position + 1) +
                                         " · " + part.title));
    inspector_.set_policy(Gtk::PolicyType::NEVER, Gtk::PolicyType::AUTOMATIC);
    inspector_.set_min_content_width(270);
    inspector_.set_size_request(280, -1);
    inspector_.set_max_content_width(330);
    inspector_.set_child(properties_);
    workspace_.append(inspector_);
    append(workspace_);
    name_.signal_changed().connect(
        [this] { update("name", name_.get_text().raw()); });
    name_.signal_activate().connect([this] { refresh(); });
    auto name_focus = Gtk::EventControllerFocus::create();
    name_focus->signal_leave().connect([this] {
      if (refreshing_ || !active())
        return;
      const auto selected = kind();
      auto &selector = selected == Kind::Track  ? track_
                       : selected == Kind::Line ? line_
                                                : element_;
      if (selector.get_active_text() != choice_title(name_.get_text()))
        refresh();
    });
    name_.add_controller(name_focus);
    segment_.signal_changed().connect(
        [this] { update("label", segment_.get_text().raw()); });
    geometry_.signal_changed().connect(
        [this] { update("type", geometry_.get_active_id().raw()); });
    shape_.signal_changed().connect(
        [this] { update("shape", shape_.get_active_id().raw()); });
    link_.signal_changed().connect([this] {
      update("inde_participation_id", link_.get_active_id().raw());
      const auto id = link_.get_active_id().raw();
      const auto linked = std::ranges::find_if(
          participations_, [&](const auto &item) { return item.id == id; });
      link_.set_tooltip_text(linked == participations_.end()
                                 ? Glib::ustring{}
                                 : Glib::ustring(linked->title));
    });
    color_.signal_color_set().connect([this] {
      const auto color = color_.get_rgba();
      const auto channel = [](float value) {
        constexpr char digits[] = "0123456789abcdef";
        const auto byte = static_cast<unsigned>(std::lround(value * 255));
        return std::string{digits[byte / 16], digits[byte % 16]};
      };
      update("color", "#" + channel(color.get_red()) +
                          channel(color.get_green()) +
                          channel(color.get_blue()));
    });
    x_.signal_value_changed().connect([this] {
      update("x", x_.get_value());
      update_trace_actions();
    });
    y_.signal_value_changed().connect([this] { update("y", y_.get_value()); });
    for (auto *input : {&before_x_, &before_y_})
      input->signal_value_changed().connect([this] {
        update("cp1", Fields{{"x", before_x_.get_value()},
                             {"y", before_y_.get_value()}});
      });
    for (auto *input : {&after_x_, &after_y_})
      input->signal_value_changed().connect([this] {
        update("cp2", Fields{{"x", after_x_.get_value()},
                             {"y", after_y_.get_value()}});
      });
    add_.signal_clicked().connect([this] { insert(); });
    remove_.signal_clicked().connect([this] { remove(); });
    split_.signal_clicked().connect([this] { split_trace(); });
    join_.signal_clicked().connect([this] { join_trace(); });
    zoom_in_.signal_clicked().connect([this] {
      zoom_ = std::min(16.0, zoom_ * 1.5);
      resize_chart();
    });
    zoom_fit_.signal_clicked().connect([this] {
      zoom_ = 1;
      resize_chart();
    });
    import_.signal_clicked().connect([this] { choose_file(FileMode::Import); });
    export_.signal_clicked().connect([this] { choose_file(FileMode::Sopa); });
    svg_.signal_clicked().connect([this] { choose_file(FileMode::Svg); });
    png_.signal_clicked().connect([this] { choose_file(FileMode::Png); });
    zoom_out_.signal_clicked().connect([this] {
      zoom_ = std::max(.25, zoom_ / 1.5);
      resize_chart();
    });
    undo_.signal_clicked().connect([this] { restore(false); });
    redo_.signal_clicked().connect([this] { restore(true); });
    for (auto *button : {&add_, &remove_, &split_, &join_, &undo_, &redo_,
                         &zoom_in_, &zoom_out_, &zoom_fit_})
      actions_.append(*button);
    append(actions_);
    seed_.signal_clicked().connect([this] { seed_from_parts(); });
    files_.append(seed_);
    files_.append(import_);
    files_.append(export_);
    files_.append(svg_);
    files_.append(png_);
    append(files_);
    message_.set_wrap(true);
    message_.set_xalign(0);
    append(message_);
    refresh();
  }

  void prepare_close() { refreshing_ = true; }
  ~ProjectionPanel() override { refreshing_ = true; }
  bool dirty() const { return dirty_; }
  std::string linked_part() {
    auto *fields = kind() == Kind::Point ? active() : nullptr;
    const auto link =
        fields ? text(*fields, "inde_participation_id") : std::string{};
    return std::ranges::any_of(
               participations_,
               [&](const auto &part) { return part.id == link; })
               ? link
               : std::string{};
  }
  void commit() {
    if (dirty_) {
      save(attachment_, projection_);
      attachment_.observed = encode(projection_);
      attachment_.projection = projection_;
    }
    dirty_ = false;
    message("Projeção salva nesta composição.");
  }
  void message(const std::string &value) { message_.set_text(value); }
  bool file_pending() const { return bool(file_); }
  void discard() {
    projection_ = attachment_.projection;
    undo_states_.clear();
    redo_states_.clear();
    dirty_ = false;
    refresh();
    message("Alterações descartadas; projeção salva restaurada.");
  }

private:
  enum class Kind { Track, Line, Point, Divider };
  enum class FileMode { Import, Sopa, Svg, Png };
  void remember() {
    if (drag_view_ && drag_recorded_)
      return;
    if (drag_view_)
      drag_recorded_ = true;
    undo_states_.push_back(projection_);
    if (undo_states_.size() > 24)
      undo_states_.erase(undo_states_.begin());
    redo_states_.clear();
    undo_.set_sensitive(true);
    redo_.set_sensitive(false);
    message(
        "Alterações pendentes. Use Salvar projeção ou Descartar alterações.");
  }
  void restore(bool redo) {
    auto &source = redo ? redo_states_ : undo_states_;
    auto &target = redo ? undo_states_ : redo_states_;
    if (source.empty())
      return;
    target.push_back(projection_);
    projection_ = std::move(source.back());
    source.pop_back();
    dirty_ = encode(projection_) != encode(attachment_.projection);
    refresh();
  }

  Kind kind() const { return static_cast<Kind>(kind_.get_active_row_number()); }
  static std::size_t index(const Gtk::ComboBoxText &selector) {
    const auto row = selector.get_active_row_number();
    return row < 0 ? std::numeric_limits<std::size_t>::max()
                   : static_cast<std::size_t>(row);
  }
  Track *track() {
    const auto at = index(track_);
    return at < projection_.tracks.size() ? &projection_.tracks[at] : nullptr;
  }
  Line *line() {
    auto *parent = track();
    const auto at = index(line_);
    return parent && at < parent->lines.size() ? &parent->lines[at] : nullptr;
  }
  std::vector<Fields> *elements() {
    if (kind() == Kind::Divider)
      return &projection_.separators;
    if (auto *l = line())
      return &l->points;
    return nullptr;
  }
  Fields *active() {
    switch (kind()) {
    case Kind::Track:
      return track() ? &track()->fields : nullptr;
    case Kind::Line:
      return line() ? &line()->fields : nullptr;
    case Kind::Point:
    case Kind::Divider:
      if (auto *items = elements(); items && index(element_) < items->size())
        return &(*items)[index(element_)];
    }
    return nullptr;
  }

  template <class Items, class Naming>
  static void fill(Gtk::ComboBoxText &selector, const Items &items,
                   Naming title, int selected) {
    selector.remove_all();
    for (const auto &item : items)
      selector.append(choice_title(title(item)));
    if (!items.empty())
      selector.set_active(
          std::clamp(selected, 0, static_cast<int>(items.size() - 1)));
  }

  void refresh(int track_row = -1, int line_row = -1, int element_row = -1) {
    const int old_track =
        track_row < 0 ? track_.get_active_row_number() : track_row;
    refreshing_ = true;
    fill(
        track_, projection_.tracks,
        [](const Track &t) { return text(t.fields, "name", "Faixa"); },
        old_track);
    refreshing_ = false;
    refresh_lines(line_row, element_row);
    load_form();
    resize_chart();
  }
  void refresh_lines(int row = -1, int element_row = -1) {
    const auto selected = row < 0 ? line_.get_active_row_number() : row;
    refreshing_ = true;
    if (auto *t = track())
      fill(
          line_, t->lines,
          [](const Line &l) { return text(l.fields, "name", "Traçado"); },
          selected);
    else
      line_.remove_all();
    refreshing_ = false;
    refresh_elements(element_row);
  }
  void refresh_elements(int row = -1) {
    const auto selected = row < 0 ? element_.get_active_row_number() : row;
    refreshing_ = true;
    if (auto *items = elements())
      fill(
          element_, *items,
          [](const Fields &f) {
            return text(f, "name",
                        "Posição " +
                            std::to_string(std::lround(number(f, "x"))));
          },
          selected);
    else
      element_.remove_all();
    refreshing_ = false;
  }
  void select_kind() {
    refresh_elements();
    load_form();
  }
  void load_form() {
    if (refreshing_)
      return;
    const auto k = kind();
    const bool point = k == Kind::Point;
    rows_.at(&track_)->set_visible(k != Kind::Divider);
    rows_.at(&line_)->set_visible(k == Kind::Line || point);
    rows_.at(&element_)->set_visible(point || k == Kind::Divider);
    add_.set_sensitive(k == Kind::Track || k == Kind::Divider ||
                       (k == Kind::Line && track()) ||
                       (k == Kind::Point && line()));
    auto *value = active();
    properties_.set_sensitive(value);
    remove_.set_sensitive(value);
    rows_.at(&geometry_)->set_visible(k == Kind::Line);
    rows_.at(&shape_)->set_visible(point);
    rows_.at(&x_)->set_visible(point || k == Kind::Divider);
    rows_.at(&y_)->set_visible(point && line() &&
                               text(line()->fields, "type", "straight") !=
                                   "straight");
    rows_.at(&segment_)->set_visible(point);
    rows_.at(&link_)->set_visible(point);
    handles_.set_visible(point && line() &&
                         text(line()->fields, "type") == "wavy");
    update_trace_actions();
    undo_.set_sensitive(!undo_states_.empty());
    redo_.set_sensitive(!redo_states_.empty());
    if (!value) {
      chart_.queue_draw();
      return;
    }
    refreshing_ = true;
    name_.set_text(text(*value, "name"));
    segment_.set_text(text(*value, "label"));
    geometry_.set_active_id(text(*value, "type", "straight"));
    shape_.set_active_id(text(*value, "shape", "sphere_solid"));
    const auto part =
        point ? text(*value, "inde_participation_id") : std::string{};
    if (part.empty())
      link_.set_active(0);
    else if (!link_.set_active_id(part)) {
      link_.append(part, "Trecho indisponível nesta composição");
      link_.set_active_id(part);
    }
    const auto linked = std::ranges::find_if(
        participations_, [&](const auto &item) { return item.id == part; });
    link_.set_tooltip_text(linked == participations_.end()
                               ? Glib::ustring{}
                               : Glib::ustring(linked->title));
    Gdk::RGBA rgba;
    const auto default_color = track() && k != Kind::Divider
                                   ? text(track()->fields, "color", blue)
                                   : blue;
    if (!rgba.set(text(*value, "color", default_color)))
      rgba.set(blue);
    color_.set_rgba(rgba);
    const auto *trace = point ? line() : nullptr;
    if (trace) {
      const auto p = index(element_);
      const auto position = number(*value, "x");
      x_.set_range(
          p == 0 ? -1e8 : std::min(position, number(trace->points[p - 1], "x")),
          p + 1 == trace->points.size()
              ? 1e8
              : std::max(position, number(trace->points[p + 1], "x")));
      x_.set_value(position);
      y_.set_value(number(*value, "y"));
    } else if (k == Kind::Divider) {
      x_.set_range(-1e8, 1e8);
      x_.set_value(number(*value, "x"));
    }
    const auto [bx, by] = handle(*value, "cp1", -30);
    const auto [ax, ay] = handle(*value, "cp2", 30);
    before_x_.set_value(bx);
    before_y_.set_value(by);
    after_x_.set_value(ax);
    after_y_.set_value(ay);
    refreshing_ = false;
    chart_.queue_draw();
  }
  void update(const std::string &key, persistence::json::Value value) {
    if (refreshing_)
      return;
    if (auto *fields = active()) {
      if (fields->contains(key) &&
          persistence::json::serialize(fields->at(key), false) ==
              persistence::json::serialize(value, false))
        return;
      remember();
      fields->insert_or_assign(key, std::move(value));
      dirty_ = true;
      chart_.queue_draw();
    }
  }
  void seed_from_parts() {
    if (!projection_.tracks.empty()) {
      message("A projeção já tem faixas. Use Adicionar para ampliá-la; nenhum "
              "traçado existente foi substituído.");
      return;
    }
    if (participations_.empty()) {
      message("A composição ainda não tem trechos. Você pode criar faixas e "
              "marcos livres.");
      return;
    }
    remember();
    Line line{{{"id", project::new_uuid()},
               {"name", "Ordem de leitura"},
               {"type", "straight"}},
              {}};
    for (std::size_t i = 0; i < participations_.size(); ++i)
      line.points.push_back({{"id", project::new_uuid()},
                             {"name", participations_[i].title},
                             {"inde_participation_id", participations_[i].id},
                             {"x", static_cast<double>(i) * 100},
                             {"y", 0}});
    projection_.tracks.push_back({{{"id", project::new_uuid()},
                                   {"name", "Trechos da composição"},
                                   {"color", blue}},
                                  {std::move(line)}});
    dirty_ = true;
    refresh(0, 0, 0);
    message(
        "Traçado criado com um marco por trecho da composição, na ordem atual. "
        "A edição da projeção é independente; salve para conservar.");
  }
  void insert() {
    remember();
    const auto id = project::new_uuid();
    const auto t = index(track_), l = index(line_);
    switch (kind()) {
    case Kind::Track:
      projection_.tracks.push_back(
          {{{"id", id}, {"name", "Nova faixa"}, {"color", blue}}, {}});
      refresh(static_cast<int>(projection_.tracks.size() - 1));
      break;
    case Kind::Line:
      if (auto *parent = track()) {
        double start = 0;
        for (const auto &trace : parent->lines)
          for (const auto &point : trace.points)
            start = std::max(start, number(point, "x") + 100);
        parent->lines.push_back(
            {{{"id", id}, {"name", "Novo traçado"}, {"type", "straight"}},
             {{{"id", project::new_uuid()},
               {"name", "Início"},
               {"x", start},
               {"y", 0}},
              {{"id", project::new_uuid()},
               {"name", "Fim"},
               {"x", start + 300},
               {"y", 0}}}});
        refresh(static_cast<int>(t),
                static_cast<int>(parent->lines.size() - 1));
      }
      break;
    case Kind::Point:
    case Kind::Divider:
      if (auto *items = elements()) {
        const double last = items->empty() ? 0 : number(items->back(), "x");
        items->push_back(
            {{"id", id},
             {"name", kind() == Kind::Point ? "Novo marco" : "Novo divisor"},
             {"x", std::min(1e8, last + 100)}});
        refresh(-1,
                l < static_cast<std::size_t>(std::numeric_limits<int>::max())
                    ? static_cast<int>(l)
                    : -1,
                static_cast<int>(items->size() - 1));
      }
      break;
    }
    dirty_ = true;
    name_.grab_focus();
  }
  void remove() {
    if (!active())
      return;
    remember();
    if (kind() == Kind::Track)
      projection_.tracks.erase(projection_.tracks.begin() +
                               track_.get_active_row_number());
    else if (kind() == Kind::Line) {
      auto &lines = track()->lines;
      lines.erase(lines.begin() + line_.get_active_row_number());
    } else {
      auto &items = *elements();
      items.erase(items.begin() + element_.get_active_row_number());
    }
    dirty_ = true;
    refresh();
  }

  std::optional<std::size_t> touching_trace() {
    auto *selected = line();
    if (!selected || selected->points.empty())
      return std::nullopt;
    const auto first = number(selected->points.front(), "x");
    const auto last = number(selected->points.back(), "x");
    const auto &traces = track()->lines;
    for (std::size_t i = 0; i < traces.size(); ++i) {
      const auto &candidate = traces[i];
      if (&candidate == selected || candidate.points.empty())
        continue;
      if (std::abs(last - number(candidate.points.front(), "x")) <= 0.1 ||
          std::abs(first - number(candidate.points.back(), "x")) <= 0.1)
        return i;
    }
    return std::nullopt;
  }

  void update_trace_actions() {
    const auto *trace = line();
    const auto p = index(element_);
    const bool point =
        kind() == Kind::Point && trace && p < trace->points.size();
    split_.set_visible(kind() == Kind::Point);
    split_.set_sensitive(point && p > 0 && p + 1 < trace->points.size());
    join_.set_visible(kind() == Kind::Line);
    join_.set_sensitive(kind() == Kind::Line && touching_trace().has_value());
  }

  void split_trace() {
    auto *current = line();
    const auto p = index(element_);
    if (!current || current->points.size() < 3 || p == 0 ||
        p >= current->points.size() - 1)
      return;
    remember();
    auto &traces = track()->lines;
    const auto selected = index(line_);
    Line continuation{current->fields, {}};
    continuation.fields["id"] = project::new_uuid();
    continuation.fields["name"] =
        text(current->fields, "name", "Traçado") + " · continuação";
    auto boundary = current->points[p];
    const auto x = number(boundary, "x");
    boundary["id"] = project::new_uuid();
    boundary["x"] =
        x + std::min(20.0, (number(current->points[p + 1], "x") - x) / 2);
    boundary.erase("inde_participation_id");
    continuation.points.push_back(std::move(boundary));
    auto tail = current->points.begin() + static_cast<std::ptrdiff_t>(p + 1);
    continuation.points.insert(continuation.points.end(),
                               std::make_move_iterator(tail),
                               std::make_move_iterator(current->points.end()));
    current->points.erase(tail, current->points.end());
    current->points.back().erase("label");
    traces.insert(traces.begin() + static_cast<std::ptrdiff_t>(selected + 1),
                  std::move(continuation));
    dirty_ = true;
    refresh(-1, static_cast<int>(selected), static_cast<int>(p));
  }

  void join_trace() {
    const auto other = touching_trace();
    if (!other)
      return;
    auto &traces = track()->lines;
    auto current = index(line_);
    std::vector<Fields> points;
    try {
      points = joined_points(traces[current], traces[*other]);
    } catch (const std::exception &e) {
      message(e.what());
      return;
    }
    remember();
    traces[current].points = std::move(points);
    traces.erase(traces.begin() + static_cast<std::ptrdiff_t>(*other));
    if (*other < current)
      --current;
    dirty_ = true;
    refresh(-1, static_cast<int>(current));
  }

  std::pair<double, double> bounds() const {
    if (drag_view_)
      return *drag_view_;
    double first = 0, last = 100;
    const auto include = [&](const Fields &fields) {
      const auto x = number(fields, "x");
      first = std::min(first, x);
      last = std::max(last, x);
    };
    for (const auto &track : projection_.tracks)
      for (const auto &line : track.lines)
        for (const auto &point : line.points)
          include(point);
    for (const auto &divider : projection_.separators)
      include(divider);
    if (zoom_ < 1) {
      const auto center = (first + last) / 2,
                 half = (last - first) / (2 * zoom_);
      return {center - half, center + half};
    }
    return {first, last};
  }
  int projection_height() const {
    return static_cast<int>(
        std::max(2.0, static_cast<double>(projection_.tracks.size()) + 0.35) *
        lane_height);
  }
  void resize_chart() {
    chart_.set_content_width(static_cast<int>(
        std::max(700, viewport_.get_width()) * std::max(1.0, zoom_)));
    chart_.set_content_height(projection_height());
    chart_.queue_draw();
  }
  double horizontal(double x, int width,
                    const std::pair<double, double> &range) const {
    return left + 10 +
           (x - range.first) / (range.second - range.first) *
               std::max(1.0, width - left - 37);
  }
  static double vertical(const Fields &point, std::size_t row, bool straight) {
    const auto offset =
        straight ? 0 : std::clamp(number(point, "y"), -65.0, 65.0);
    return static_cast<double>(row) * lane_height + 122 + offset;
  }
  void draw(const Cairo::RefPtr<Cairo::Context> &cr, int width, int height,
            bool highlight) {
    const auto range = bounds();
    double clip_x1{}, clip_y1{}, clip_x2{}, clip_y2{};
    cr->get_clip_extents(clip_x1, clip_y1, clip_x2, clip_y2);
    const auto palette = [](std::size_t row) {
      return row % 2 == 0 ? "#edf2f9" : "#f7f9fc";
    };
    set_ink(cr, "#f7f9fc");
    cr->paint();
    for (std::size_t t = 0; t < projection_.tracks.size(); ++t) {
      const auto &track = projection_.tracks[t];
      const auto y = static_cast<double>(t) * lane_height;
      if (y + lane_height < clip_y1 || y > clip_y2)
        continue;
      set_ink(cr, palette(t));
      cr->rectangle(0, y, width, lane_height);
      cr->fill();
      set_ink(cr, "#162234");
      draw_text(cr, 7, y + 38, left - 17, text(track.fields, "name", "Faixa"));
      const auto track_color = text(track.fields, "color", blue);
      for (std::size_t l = 0; l < track.lines.size(); ++l) {
        const auto &line = track.lines[l];
        const auto type = text(line.fields, "type", "straight");
        const auto color = text(line.fields, "color", track_color);
        cr->save();
        cr->rectangle(left, y, width - left, lane_height);
        cr->clip();
        const auto x = [&](const Fields &point) {
          return horizontal(number(point, "x"), width, range);
        };
        const auto cy = [&](const Fields &point) {
          return vertical(point, t, type == "straight");
        };
        set_ink(cr, color);
        cr->set_line_width(2);
        if (!line.points.empty())
          cr->move_to(x(line.points.front()), cy(line.points.front()));
        for (std::size_t p = 1; p < line.points.size(); ++p) {
          const auto &a = line.points[p - 1], &b = line.points[p];
          if (type == "wavy") {
            const auto [a_x, a_y] = handle(a, "cp2", 30);
            const auto [b_x, b_y] = handle(b, "cp1", -30);
            cr->curve_to(horizontal(number(a, "x") + a_x, width, range),
                         cy(a) + a_y,
                         horizontal(number(b, "x") + b_x, width, range),
                         cy(b) + b_y, x(b), cy(b));
          } else {
            cr->line_to(x(b), cy(b));
          }
        }
        cr->stroke();
        for (std::size_t p = 0; p < line.points.size(); ++p) {
          const auto &point = line.points[p];
          set_ink(cr, text(point, "color", color));
          const auto shape = text(point, "shape", "sphere_solid");
          if (shape.starts_with("triangle")) {
            cr->move_to(x(point), cy(point) - 7);
            cr->line_to(x(point) + 6, cy(point) + 5);
            cr->line_to(x(point) - 6, cy(point) + 5);
            cr->close_path();
          } else {
            cr->arc(x(point), cy(point), 5, 0, 6.283185307);
          }
          if (shape.ends_with("hollow"))
            cr->stroke();
          else
            cr->fill();
          if (!highlight || !(kind() == Kind::Point && t == index(track_) &&
                              l == index(line_) && p == index(element_))) {
            set_ink(cr, "#24344d");
            draw_text(cr,
                      x(point) + 140 > width ? x(point) - 130 : x(point) + 8,
                      cy(point) + 8, 130, text(point, "name"));
          }
          if (highlight && kind() == Kind::Point && t == index(track_) &&
              l == index(line_) && p == index(element_)) {
            set_ink(cr, "#182038");
            cr->arc(x(point), cy(point), 10, 0, 6.283185307);
            cr->stroke();
            if (type == "wavy")
              for (const auto *key : {"cp1", "cp2"}) {
                const auto [hx, hy] =
                    handle(point, key, std::string(key) == "cp1" ? -30 : 30);
                const auto px = horizontal(number(point, "x") + hx, width,
                                           range),
                           py = cy(point) + hy;
                cr->move_to(x(point), cy(point));
                cr->line_to(px, py);
                cr->stroke();
                cr->rectangle(px - 4, py - 4, 8, 8);
                cr->stroke();
              }
            draw_text(cr,
                      x(point) + 145 > width ? x(point) - 135 : x(point) + 13,
                      cy(point) - 10, 130, text(point, "name"));
          }
          if (p + 1 < line.points.size()) {
            set_ink(cr, "#24344d");
            draw_text(cr, x(point) + 3, y + 4,
                      std::min(160.0, x(line.points[p + 1]) - x(point) - 5),
                      text(point, "label"));
          }
        }
        cr->restore();
      }
    }
    for (const auto &divider : projection_.separators) {
      const auto x = horizontal(number(divider, "x"), width, range);
      set_ink(cr, text(divider, "color", "#815226"), 0.8);
      cr->set_line_width(1);
      cr->move_to(x, 0);
      cr->line_to(x, height);
      cr->stroke();
      draw_text(cr, x + 4, height - 25, std::min(135.0, width - x - 5),
                text(divider, "name"));
    }
  }
  void finish_drag() {
    drag_view_.reset();
    update_trace_actions();
    chart_.queue_draw();
  }
  void insert_at(double x, double y) {
    if (x <= left)
      return;
    const auto range = bounds();
    const auto wx =
        range.first + (x - left - 10) /
                          std::max(1.0, chart_.get_width() - left - 37) *
                          (range.second - range.first);
    if (tools_.get_active_id() == "divider") {
      remember();
      projection_.separators.push_back(
          {{"id", project::new_uuid()}, {"name", "Novo divisor"}, {"x", wx}});
      kind_.set_active(static_cast<int>(Kind::Divider));
      refresh(-1, -1, static_cast<int>(projection_.separators.size() - 1));
    } else {
      if (!pick(x, y) || !line() || kind() == Kind::Divider) {
        message("Clique próximo ao corpo do traçado para inserir um marco.");
        return;
      }
      auto *trace = line();
      if (trace->points.size() < 2 ||
          wx <= number(trace->points.front(), "x") ||
          wx >= number(trace->points.back(), "x")) {
        message("Insira o marco entre os extremos do traçado.");
        return;
      }
      if (std::ranges::any_of(trace->points, [&](const auto &p) {
            return std::abs(number(p, "x") - wx) < 1;
          }))
        return;
      remember();
      Fields point{{"id", project::new_uuid()},
                   {"name", "Novo marco"},
                   {"x", wx},
                   {"y", 0}};
      const auto next = std::lower_bound(
          trace->points.begin(), trace->points.end(), wx,
          [](const auto &p, double at) { return number(p, "x") < at; });
      const auto at = static_cast<int>(next - trace->points.begin());
      trace->points.insert(next, std::move(point));
      kind_.set_active(static_cast<int>(Kind::Point));
      refresh(-1, -1, at);
    }
    dirty_ = true;
    tools_.set_active_id("move");
  }
  bool pick(double x, double y) {
    drag_type_ = "point";
    if (kind() == Kind::Point && active() && line() &&
        text(line()->fields, "type") == "wavy") {
      const auto &point = *active();
      const auto px =
          horizontal(number(point, "x"), chart_.get_width(), bounds());
      const auto py = vertical(point, index(track_), false);
      for (const auto *key : {"cp1", "cp2"}) {
        const auto [hx, hy] =
            handle(point, key, std::string(key) == "cp1" ? -30 : 30);
        if (std::hypot(x - horizontal(number(point, "x") + hx,
                                      chart_.get_width(), bounds()),
                       y - py - hy) < 9 &&
            std::abs(x - px) > 3) {
          drag_type_ = key;
          return true;
        }
      }
    }

    const auto t = static_cast<std::size_t>(std::max(0.0, y / lane_height));
    const auto range = bounds();
    if (t < projection_.tracks.size()) {
      if (x < left) {
        kind_.set_active(static_cast<int>(Kind::Track));
        refresh(static_cast<int>(t));
        return false;
      }
      auto best = 100.0;
      std::optional<std::pair<int, int>> found;
      const auto &track = projection_.tracks[t];
      for (std::size_t l = 0; l < track.lines.size(); ++l)
        for (std::size_t p = 0; p < track.lines[l].points.size(); ++p) {
          const auto &point = track.lines[l].points[p];
          const auto dx =
              x - horizontal(number(point, "x"), chart_.get_width(), range);
          const auto dy = y - vertical(point, t,
                                       text(track.lines[l].fields, "type",
                                            "straight") == "straight");
          if (dx * dx + dy * dy < best) {
            best = dx * dx + dy * dy;
            found = {static_cast<int>(l), static_cast<int>(p)};
          }
        }
      if (found) {
        kind_.set_active(static_cast<int>(Kind::Point));
        refresh(static_cast<int>(t), found->first, found->second);
        return true;
      }
    }
    for (std::size_t i = 0; i < projection_.separators.size(); ++i) {
      if (std::abs(x - horizontal(number(projection_.separators[i], "x"),
                                  chart_.get_width(), range)) <= 6) {
        kind_.set_active(static_cast<int>(Kind::Divider));
        refresh(-1, -1, static_cast<int>(i));
        drag_type_ = "divider";
        return true;
      }
    }
    if (t < projection_.tracks.size()) {
      double best = 100;
      int selected = -1;
      const auto &traces = projection_.tracks[t].lines;
      for (std::size_t l = 0; l < traces.size(); ++l)
        for (std::size_t p = 1; p < traces[l].points.size(); ++p) {
          const auto &a = traces[l].points[p - 1], &b = traces[l].points[p];
          const auto type = text(traces[l].fields, "type", "straight");
          const auto [ax, ay] = handle(a, "cp2", 30);
          const auto [bx, by] = handle(b, "cp1", -30);
          for (int sample = 0; sample <= 50; ++sample) {
            const double u = sample / 50.0, v = 1 - u;
            double px = number(a, "x") * v + number(b, "x") * u;
            double py = vertical(a, t, type == "straight") * v +
                        vertical(b, t, type == "straight") * u;
            if (type == "wavy") {
              px = v * v * v * number(a, "x") +
                   3 * v * v * u * (number(a, "x") + ax) +
                   3 * v * u * u * (number(b, "x") + bx) +
                   u * u * u * number(b, "x");
              py = v * v * v * vertical(a, t, false) +
                   3 * v * v * u * (vertical(a, t, false) + ay) +
                   3 * v * u * u * (vertical(b, t, false) + by) +
                   u * u * u * vertical(b, t, false);
            }
            const auto d = std::hypot(
                x - horizontal(px, chart_.get_width(), range), y - py);
            if (d < best && d < 10) {
              best = d;
              selected = static_cast<int>(l);
            }
          }
        }
      if (selected >= 0) {
        kind_.set_active(static_cast<int>(Kind::Line));
        refresh(static_cast<int>(t), selected);
        drag_type_ = "line";
        return true;
      }
    }
    return false;
  }

  std::string render_image(FileMode mode) {
    const int width = static_cast<int>(1120 * std::min(zoom_, 4.0));
    const int height = projection_height();
    std::string bytes;
    const Cairo::Surface::SlotWriteFunc write = [&](const unsigned char *data,
                                                    unsigned int length) {
      try {
        bytes.append(reinterpret_cast<const char *>(data), length);
        return CAIRO_STATUS_SUCCESS;
      } catch (...) {
        return CAIRO_STATUS_WRITE_ERROR;
      }
    };
    if (mode == FileMode::Svg) {
      const auto image =
          Cairo::SvgSurface::create_for_stream(write, width, height);
      draw(Cairo::Context::create(image), width, height, false);
      image->finish();
    } else {
      if (static_cast<std::int64_t>(width) * height > 16000000)
        throw std::runtime_error("A imagem PNG excede 16 megapixels. Reduza o "
                                 "zoom ou exporte em SVG.");
      const auto image = Cairo::ImageSurface::create(
          Cairo::Surface::Format::ARGB32, width, height);
      draw(Cairo::Context::create(image), width, height, false);
      image->write_to_png_stream(write);
    }
    return bytes;
  }

  void choose_file(FileMode mode) {
    const bool importing = mode == FileMode::Import;
    if (file_)
      return;
    if (importing && dirty_) {
      message("Salve a projeção antes de abrir outro arquivo.");
      return;
    }
    file_ = Gtk::FileChooserNative::create(
        importing ? "Importar projeção" : "Exportar projeção", owner_,
        importing ? Gtk::FileChooser::Action::OPEN
                  : Gtk::FileChooser::Action::SAVE,
        importing ? "Importar" : "Exportar", "Cancelar");
    file_->set_modal(true);
    if (importing) {
      auto filter = Gtk::FileFilter::create();
      filter->set_name("Projeções (.sopa)");
      filter->add_pattern("*.sopa");
      file_->add_filter(filter);
    } else {
      file_->set_current_name(mode == FileMode::Svg   ? "projecao.svg"
                              : mode == FileMode::Png ? "projecao.png"
                                                      : "projecao.sopa");
    }
    file_->signal_response().connect(sigc::track_object(
        [this, importing, mode](int response) {
          if (file_responding_)
            return;
          file_responding_ = true;
          auto picker = file_;
          Glib::signal_idle().connect_once(sigc::track_object(
              [this, picker, mode] {
                if (file_ == picker)
                  file_.reset();
                file_responding_ = false;
                auto &button = mode == FileMode::Import ? import_
                               : mode == FileMode::Sopa ? export_
                               : mode == FileMode::Svg  ? svg_
                                                        : png_;
                if (button.get_mapped() && button.get_sensitive())
                  button.grab_focus();
              },
              *this));
          if (response != Gtk::ResponseType::ACCEPT)
            return;
          try {
            const auto target = picker->get_file();
            if (!target || !target->is_native())
              throw std::runtime_error("Escolha um arquivo local.");
            if (importing) {
              auto imported = import_projection(target->get_path());
              remember();
              projection_ = std::move(imported);
              dirty_ = true;
              refresh();
              message(
                  "Projeção importada. Salve para registrar nesta composição.");
            } else {
              std::string etag;
              const auto data = mode == FileMode::Sopa ? encode(projection_)
                                                       : render_image(mode);
              target->replace_contents(
                  data, "", etag, false,
                  Gio::File::CreateFlags::REPLACE_DESTINATION);
              message("Projeção exportada.");
            }
          } catch (const Glib::Error &error) {
            message(error.what());
          } catch (const std::exception &error) {
            message(error.what());
          }
        },
        *this));
    file_->show();
  }

  Gtk::Window &owner_;
  Attachment attachment_;
  Projection projection_;
  std::vector<application::ContextualParticipation> participations_;
  bool refreshing_{}, dirty_{}, drag_recorded_{}, file_responding_{};
  std::vector<Projection> undo_states_, redo_states_;
  double zoom_{1};
  std::optional<std::pair<double, double>> drag_view_;
  double drag_x_{}, drag_y_{}, drag_before_x_{}, drag_before_y_{},
      drag_after_x_{}, drag_after_y_{};
  std::string drag_type_;
  std::vector<Fields> drag_points_;
  Gtk::Box selection_{Gtk::Orientation::HORIZONTAL, 5},
      actions_{Gtk::Orientation::HORIZONTAL, 5},
      files_{Gtk::Orientation::HORIZONTAL, 5},
      workspace_{Gtk::Orientation::HORIZONTAL, 8};
  Gtk::Box properties_{Gtk::Orientation::VERTICAL, 5},
      handle_fields_{Gtk::Orientation::VERTICAL, 4};
  std::map<Gtk::Widget *, Gtk::Box *> rows_;
  Gtk::ComboBoxText kind_, track_, line_, element_, geometry_, shape_, link_,
      tools_;
  Gtk::Entry name_, segment_;
  Gtk::ColorButton color_;
  Gtk::SpinButton x_, y_, before_x_, before_y_, after_x_, after_y_;
  Gtk::Expander handles_{"Controles da curva"};
  Gtk::DrawingArea chart_;
  Gtk::ScrolledWindow viewport_, inspector_;
  Gtk::Label message_;
  Gtk::Button seed_{"Traçado dos trechos"}, add_{"Adicionar"},
      remove_{"Retirar"}, split_{"Dividir no marco"},
      join_{"Unir pelo extremo"}, undo_{"Desfazer"}, redo_{"Refazer"},
      zoom_in_{"Ampliar"}, zoom_out_{"Reduzir"}, zoom_fit_{"Panorama"},
      import_{"Importar .sopa…"}, export_{"Exportar .sopa…"}, svg_{"SVG…"},
      png_{"PNG…"};
  Glib::RefPtr<Gtk::FileChooserNative> file_;
};
} // namespace

void ContextualPlanningPage::open_cronoline() {
  if (!snapshot_.plan_id.empty())
    projection_requested.emit(work_id_, snapshot_.plan_id);
}
} // namespace inde::ui

namespace inde::ui {
struct NarrativeProjectionWorkspace::Impl {
  NarrativeProjectionWorkspace &view;
  application::ProjectService &project;
  application::ContextualPlanningService service;
  std::string work, plan, project_id, revision;
  std::filesystem::path project_path;
  bool loading{};
  Gtk::Box toolbar{Gtk::Orientation::HORIZONTAL, 6},
      holder{Gtk::Orientation::VERTICAL, 6};
  Gtk::ComboBoxText plans;
  Gtk::Button save{"Salvar projeção"}, discard{"Descartar alterações"},
      go{"Ir ao trecho vinculado"};
  Gtk::Label help, status;
  std::unique_ptr<ProjectionPanel> panel;
  explicit Impl(NarrativeProjectionWorkspace &v, application::ProjectService &p)
      : view(v), project(p), service(p) {
    view.set_vexpand(true);
    view.set_hexpand(true);
    view.set_name("narrative-projection-workspace");
    help.set_text(
        "Projeção narrativa · faixas, traçados e marcos. Escolha a composição "
        "de origem; os vínculos aos trechos são opcionais. Salve ou descarte "
        "as alterações antes de trocar de composição ou Projeto.");
    help.set_wrap(true);
    help.set_xalign(0);
    view.append(help);
    plans.set_hexpand(true);
    plans.set_name("projection-plan");
    toolbar.append(plans);
    toolbar.append(save);
    toolbar.append(discard);
    toolbar.append(go);
    view.append(toolbar);
    holder.set_vexpand(true);
    view.append(holder);
    status.set_wrap(true);
    status.set_xalign(0);
    view.append(status);
    save.signal_clicked().connect([this] {
      run([&] {
        check();
        panel->commit();
        status.set_text("Projeção salva nesta composição.");
      });
    });
    discard.signal_clicked().connect([this] {
      if (panel && !panel->file_pending())
        panel->discard();
    });
    go.signal_clicked().connect([this] {
      run([&] {
        check();
        if (!ready())
          return;
        const auto part = panel->linked_part();
        if (part.empty())
          throw std::runtime_error("Selecione um marco com trecho vinculado.");
        const auto current = service.snapshot(plan);
        if (std::ranges::none_of(current.participations,
                                 [&](const auto &p) { return p.id == part; }))
          throw std::runtime_error("O trecho vinculado foi retirado da "
                                   "composição. Revise o vínculo.");
        view.open_part.emit(work, plan, part);
      });
    });
    plans.signal_changed().connect([this] {
      if (loading)
        return;
      const auto next = plans.get_active_id().raw();
      if (!ready()) {
        loading = true;
        plans.set_active_id(plan);
        loading = false;
        return;
      }
      run([&] { load(next); });
    });
  }
  template <class F> void run(F action) {
    try {
      action();
    } catch (const std::exception &e) {
      status.set_text(e.what());
    }
  }
  bool ready() {
    if (panel && (panel->dirty() || panel->file_pending())) {
      status.set_text("Salve ou descarte as alterações da projeção e conclua o "
                      "seletor de arquivo antes de continuar.");
      return false;
    }
    return true;
  }
  void check() {
    const auto *current = project.current();
    if (!panel || !current || current->path() != project_path ||
        current->manifest().project_id != project_id)
      throw std::runtime_error(
          "O Projeto da projeção mudou; exporte o rascunho antes de sair.");
    const auto context = service.snapshot(plan);
    if (context.work_id != work)
      throw std::runtime_error("A composição não pertence à Obra selecionada.");
  }
  void clear() {
    if (panel) {
      panel->prepare_close();
      holder.remove(*panel);
      panel.reset();
    }
  }
  void load(const std::string &id) {
    if (id.empty()) {
      clear();
      plan.clear();
      return;
    }
    auto *owner = dynamic_cast<Gtk::Window *>(view.get_root());
    if (!owner || !project.current())
      throw std::runtime_error(
          "Abra um Projeto e a Projeção narrativa em uma janela.");
    const auto context = service.snapshot(id);
    auto attachment = cronoline::load(project.current()->path(), id);
    auto next = std::make_unique<ProjectionPanel>(*owner, std::move(attachment),
                                                  context);
    clear();
    panel = std::move(next);
    holder.append(*panel);
    plan = id;
    revision = context.revision;
    project_path = project.current()->path();
    project_id = project.current()->manifest().project_id;
    status.set_text("A projeção pertence a esta composição. Posições e curvas "
                    "são escolhas visuais do autor.");
  }
};
NarrativeProjectionWorkspace::NarrativeProjectionWorkspace(
    application::ProjectService &p)
    : Gtk::Box(Gtk::Orientation::VERTICAL, 8),
      impl_(std::make_unique<Impl>(*this, p)) {}
NarrativeProjectionWorkspace::~NarrativeProjectionWorkspace() {
  impl_->clear();
}
const std::string &NarrativeProjectionWorkspace::work() const {
  return impl_->work;
}
bool NarrativeProjectionWorkspace::can_leave() { return impl_->ready(); }
void NarrativeProjectionWorkspace::reset() {
  if (!impl_->ready())
    return;
  impl_->clear();
  impl_->loading = true;
  impl_->plans.remove_all();
  impl_->loading = false;
  impl_->plan.clear();
  impl_->work.clear();
  impl_->project_id.clear();
}
void NarrativeProjectionWorkspace::refresh(const std::string &work,
                                           const std::string &wanted) {
  impl_->run([&] {
    auto &s = *impl_;
    if (!s.project.current() || work.empty()) {
      reset();
      s.status.set_text("Crie uma Obra e uma composição no Planejamento visual "
                        "para começar.");
      return;
    }
    const auto identity = s.project.current()->manifest().project_id;
    const auto requested = wanted.empty() ? s.plan : wanted;
    if (s.panel && identity == s.project_id && work == s.work &&
        requested == s.plan &&
        (s.panel->dirty() || s.service.snapshot(s.plan).revision == s.revision))
      return;
    if (!s.ready())
      return;
    const auto list = s.service.plans(work);
    s.loading = true;
    s.plans.remove_all();
    for (const auto &p : list)
      s.plans.append(p.id, p.title);
    if (!requested.empty())
      s.plans.set_active_id(requested);
    if (s.plans.get_active_row_number() < 0 && !list.empty())
      s.plans.set_active(0);
    s.loading = false;
    s.work = work;
    s.load(s.plans.get_active_id().raw());
    if (list.empty())
      s.status.set_text("Esta Obra ainda não tem composição. Crie uma no "
                        "Planejamento visual.");
  });
}
} // namespace inde::ui

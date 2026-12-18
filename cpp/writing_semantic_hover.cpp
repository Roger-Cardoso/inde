#include "inde/application/semantic_anchor_engine.hpp"
#include "inde/project/narrative_sections.hpp"
#include "inde/project/semantic_editor.hpp"
#include "inde/ui/author_vocabulary.hpp"
#include "inde/ui/writing_workspace.hpp"
#include "ui/writing_semantic_ui_support.hpp"
#include <algorithm>
namespace inde::ui {
std::string
WritingWorkspace::semantic_entity_name(const project::TextAnnotation &a,
                                       const std::string &field,
                                       const std::string &id) const {
  const auto canonical = entity_label(id);
  for (const auto &n : project::semantic_entity_names(a))
    if (n.field == field && n.entity == id) {
      if (n.alias.empty())
        return canonical;
      for (const auto &alias : service_.worldbuilding().aliases(id))
        if (alias.id == n.alias)
          return alias.name + " · ficha: " + canonical;
      return n.label + " · ficha: " + canonical +
             " (nome preservado; retirado da ficha)";
    }
  return canonical;
}
std::string WritingWorkspace::semantic_hint_at(std::size_t pos) {
  if (!current_document_ || loading_editor_ || restoring_undo_)
    return {};
  auto d = capture_editor_state();
  if (pos >= project::utf8_character_count(d.content))
    return {};
  application::SemanticAnchorEngine::inspect(d);
  const auto types = service_.writing().semantic_types();
  const auto excerpt = [&](const project::TextAnnotation &a) {
    const auto anchor =
        std::find_if(d.anchors.begin(), d.anchors.end(),
                     [&](const auto &v) { return v.id == a.anchor_id; });
    if (anchor == d.anchors.end())
      return std::string("trecho indisponível");
    return Glib::ustring(d.content)
        .substr(anchor->start_offset,
                std::min<std::size_t>(64, anchor->end_offset -
                                              anchor->start_offset))
        .raw();
  };
  std::string out;
  std::size_t marks = 0;
  for (const auto &a : d.semantics.annotations) {
    if (a.status == "archived" ||
        a.type_key == project::narrative_section_type ||
        a.scope != project::AnnotationScope::Interval)
      continue;
    const auto anchor =
        std::find_if(d.anchors.begin(), d.anchors.end(),
                     [&](const auto &v) { return v.id == a.anchor_id; });
    const auto evidence =
        std::find_if(d.semantics.anchors.begin(), d.semantics.anchors.end(),
                     [&](const auto &v) { return v.anchor_id == a.anchor_id; });
    if (anchor == d.anchors.end() || evidence == d.semantics.anchors.end() ||
        evidence->state != project::AnchorResolution::Resolved ||
        pos < anchor->start_offset || pos >= anchor->end_offset)
      continue;
    if (marks++ == 6) {
      out += "\n\nOutras marcações: abra o menu de contexto do trecho.";
      break;
    }
    const auto *type =
        project::find_annotation_type(types, a.type_key, a.type_version);
    if (!out.empty())
      out += "\n\n";
    out += (type ? author::annotation_label(*type) : a.type_key) +
           std::string(a.status == "incomplete" ? " · campos pendentes" : "");
    if (type)
      for (const auto &f : type->fields) {
        if (type->system && a.type_version == 2 &&
            f.key == project::semantic_names_field)
          continue;
        const auto value = a.fields.find(f.key);
        if (value == a.fields.end() || value->second.values.empty())
          continue;
        out += std::string("\n") + author::field_label(*type, f) + ": ";
        for (std::size_t i = 0;
             i < std::min<std::size_t>(3, value->second.values.size()); ++i) {
          if (i)
            out += "; ";
          const auto &v = value->second.values[i];
          out += Glib::ustring(
                     value->second.kind == project::SemanticFieldKind::Entity
                         ? semantic_entity_name(a, f.key, v)
                     : value->second.kind == project::SemanticFieldKind::Enum &&
                             type->system
                         ? semantic_ui::value_label(v)
                         : v)
                     .substr(0, 150)
                     .raw();
        }
        if (value->second.values.size() > 3)
          out += "…";
        if (out.size() > 4800)
          break;
      }
    if (!a.notes.empty())
      out += std::string("\nNota: ") + Glib::ustring(a.notes).substr(0, 150).raw();
    std::size_t links = 0;
    for (const auto &r : d.semantics.relations) {
      const bool outgoing = r.source_annotation_id == a.id;
      if (!outgoing && r.target_annotation_id != a.id)
        continue;
      if (links++ == 4) {
        out += "\nOutras conexões no detalhe da marcação.";
        break;
      }
      const auto id =
          outgoing ? r.target_annotation_id : r.source_annotation_id;
      const auto target = std::find_if(
          d.semantics.annotations.begin(), d.semantics.annotations.end(),
          [&](const auto &v) { return v.id == id; });
      out += std::string("\n") +
             std::string(
                 r.type_key == "inde.semantic.response-to"
                     ? (outgoing ? "Respondendo a: " : "Recebe resposta de: ")
                 : r.type_key == "inde.semantic.callback"
                     ? (outgoing ? "Retoma: " : "Retomada por: ")
                     : (outgoing ? "Referência a: " : "Referenciada por: "));
      out += target == d.semantics.annotations.end()
                 ? "marcação em outro documento (ver detalhe)"
                 : excerpt(*target) +
                       (target->status == "archived" ? " · arquivada" : "");
    }
    persistence::SemanticRelationQuery incoming;
    incoming.annotation_id = a.id;
    incoming.exclude_source_document_id = d.id;
    incoming.limit = 3;
    const auto external = service_.writing().semantic_relations(incoming);
    for (const auto &r : external.rows)
      out += std::string("\n") +
             std::string(r.type_key == "inde.semantic.response-to"
                             ? "Resposta recebida de: "
                             : "Conexão recebida de: ") +
             r.source.document_title;
    if (external.total > external.rows.size())
      out += "\nOutras conexões entre documentos: consulte o detalhe.";
    for (std::size_t i = 0; i < std::min<std::size_t>(2, a.dates.size()); ++i) {
      try {
        const auto ref = service_.worldbuilding().temporal_reference(
            a.dates[i].reference_id);
        out += std::string("\nData: ") +
               project::format_temporal_reference(
                   service_.worldbuilding().calendar(ref.calendar_id), ref);
      } catch (const std::exception &) {
        out += "\nData vinculada indisponível; confira o detalhe.";
      }
    }
    if (out.size() > 5500) {
      out += "\nMais informações no detalhe.";
      break;
    }
  }
  // Narrative context is useful even with the coloured semantic lens off.
  const project::NarrativeIndex index(d.anchors, d.semantics);
  const auto context = index.at(pos);
  if (context.ambiguous)
    out += (out.empty() ? "" : "\n\n") +
           std::string(
               "Contexto narrativo sobreposto: confira os limites das seções.");
  else if (!context.path.empty()) {
    out += (out.empty() ? "" : "\n\n") + std::string("Contexto narrativo");
    const char *labels[]{"POV", "Tempo", "Lugar"};
    for (std::size_t i = 0; i < 3; ++i)
      if (!context.values[i].empty()) {
        const auto section = std::find_if(
            index.sections().begin(), index.sections().end(),
            [&](const auto &s) { return s.id == context.origins[i]; });
        out += std::string("\n") + std::string(labels[i]) + ": " +
               Glib::ustring(context.values[i]).substr(0, 100).raw();
        if (section != index.sections().end())
          out += " · de " + section->name;
      }
  }
  // Legacy explicit references remain visible even without a semantic type.
  std::size_t refs = 0;
  for (const auto &r : d.entity_references)
    if (r.anchor_id) {
      const auto a =
          std::find_if(d.anchors.begin(), d.anchors.end(),
                       [&](const auto &v) { return v.id == *r.anchor_id; });
      if (a != d.anchors.end() && pos >= a->start_offset &&
          pos < a->end_offset && refs++ < 3)
        out += std::string("\nVínculo com a ficha: ") + entity_label(r.entity_id);
    }
  const auto links = linked_entities_at(pos);
  if (!links.empty()) {
    std::string linked = "Abrir no Planejamento — Ctrl+clique ou Alt+Enter";
    for (std::size_t i = 0; i < std::min<std::size_t>(4, links.size()); ++i)
      linked += "\n\n" + links[i].label + "\n" + links[i].detail;
    if (links.size() > 4)
      linked += "\nOutros elementos vinculados: Ctrl+clique para escolher.";
    out = linked + (out.empty() ? "" : "\n\n" + out);
  }
  return out;
}
void WritingWorkspace::install_semantic_hover(
    Gtk::TextView &view, std::function<std::size_t()> offset) {
  view.set_has_tooltip(true);
  auto motion = Gtk::EventControllerMotion::create();
  motion->signal_motion().connect(
      [this, &view, life = std::weak_ptr<int>(clipboard_lifetime_)](double x,
                                                                    double y) {
        if (life.expired())
          return;
        Gtk::TextIter it;
        int bx{}, by{};
        view.window_to_buffer_coords(Gtk::TextWindowType::WIDGET,
                                     static_cast<int>(x), static_cast<int>(y),
                                     bx, by);
        const bool link = entity_link_tag_ &&
                          view.get_iter_at_location(it, bx, by) &&
                          it.has_tag(entity_link_tag_);
        view.set_cursor(link ? "pointer" : "text");
      });
  motion->signal_leave().connect([&view] { view.set_cursor("text"); });
  view.add_controller(motion);
  auto click = Gtk::GestureClick::create();
  click->set_button(1);
  click->set_propagation_phase(Gtk::PropagationPhase::CAPTURE);
  click->signal_pressed().connect([this, &view, offset, gesture = click.get(),
                                   life =
                                       std::weak_ptr<int>(clipboard_lifetime_)](
                                      int presses, double x, double y) {
    if (life.expired() || presses != 1 || composing_input())
      return;
    const auto modifiers =
        gesture->get_current_event_state() &
        (Gdk::ModifierType::CONTROL_MASK | Gdk::ModifierType::SHIFT_MASK |
         Gdk::ModifierType::ALT_MASK | Gdk::ModifierType::SUPER_MASK);
    if (modifiers != Gdk::ModifierType::CONTROL_MASK)
      return;
    Gtk::TextIter it;
    int bx{}, by{};
    view.window_to_buffer_coords(Gtk::TextWindowType::WIDGET,
                                 static_cast<int>(x), static_cast<int>(y), bx,
                                 by);
    if (!view.get_iter_at_location(it, bx, by))
      return;
    const auto pos = offset() + static_cast<std::size_t>(it.get_offset());
    if (linked_entities_at(pos).empty())
      return;
    gesture->set_state(Gtk::EventSequenceState::CLAIMED);
    const auto epoch = edit_epoch_, revision = edit_revision_;
    Glib::signal_idle().connect_once([this, life, epoch, revision, pos] {
      if (!life.expired() && epoch == edit_epoch_ && revision == edit_revision_)
        open_linked_entities(pos);
    });
  });
  view.add_controller(click);

  view.signal_query_tooltip().connect(
      [this, &view, offset, life = std::weak_ptr<int>(clipboard_lifetime_)](
          int x, int y, bool keyboard, const Glib::RefPtr<Gtk::Tooltip> &tip) {
        if (life.expired())
          return false;
        try {
          auto it = view.get_buffer()->get_iter_at_mark(
              view.get_buffer()->get_insert());
          if (!keyboard) {
            int bx{}, by{};
            view.window_to_buffer_coords(Gtk::TextWindowType::WIDGET, x, y, bx,
                                         by);
            if (!view.get_iter_at_location(it, bx, by))
              return false;
          }
          const auto text = semantic_hint_at(
              offset() + static_cast<std::size_t>(it.get_offset()));
          g_object_set_data_full(G_OBJECT(view.gobj()), "inde-semantic-hover",
                                 g_strdup(text.c_str()), g_free);
          if (text.empty())
            return false;
          Gdk::Rectangle area;
          view.get_iter_location(it, area);
          int tx{}, ty{};
          view.buffer_to_window_coords(Gtk::TextWindowType::WIDGET,
                                       area.get_x(), area.get_y(), tx, ty);
          area.set_x(tx);
          area.set_y(ty);
          area.set_width(std::max(1, area.get_width()));
          tip->set_tip_area(area);
          auto *label = Gtk::make_managed<Gtk::Label>(text);
          label->set_wrap(true);
          label->set_max_width_chars(68);
          label->set_lines(26);
          label->set_ellipsize(Pango::EllipsizeMode::END);
          label->set_xalign(0);
          tip->set_custom(*label);
          return true;
        } catch (const std::exception &) {
          return false;
        }
      },
      false);
}
} // namespace inde::ui

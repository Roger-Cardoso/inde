#include "inde/application/semantic_anchor_engine.hpp"
#include "inde/ui/author_vocabulary.hpp"
#include "inde/ui/overlay_dialog.hpp"
#include "inde/ui/writing_workspace.hpp"
#include "text_entity_links.hpp"
#include <algorithm>
#include <map>
namespace inde::ui {
std::vector<WritingWorkspace::LinkedEntity>
WritingWorkspace::linked_entities_at(std::size_t pos) {
  std::vector<LinkedEntity> result;
  if (!current_document_ || loading_editor_ || restoring_undo_ ||
      composing_input())
    return result;
  auto document = capture_editor_state();
  application::SemanticAnchorEngine::inspect(document);
  const auto types = service_.writing().semantic_types();
  const auto entity_types = service_.narrative().entity_types();
  for (const auto &link : text_entity_links(document)) {
    if (pos < link.start || pos >= link.end)
      continue;
    const auto entity = service_.narrative().entity(link.entity);
    if (!entity)
      continue;
    auto label = entity->name;
    std::string role = link.field;
    const auto annotation =
        std::find_if(document.semantics.annotations.begin(),
                     document.semantics.annotations.end(),
                     [&](const auto &a) { return a.id == link.annotation; });
    if (annotation != document.semantics.annotations.end()) {
      label = semantic_entity_name(*annotation, link.field, link.entity);
      if (const auto *type = project::find_annotation_type(
              types, annotation->type_key, annotation->type_version))
        for (const auto &field : type->fields)
          if (field.key == link.field)
            role = author::annotation_label(*type) + " · " +
                   author::field_label(*type, field);
    }
    const auto type = std::find_if(
        entity_types.begin(), entity_types.end(),
        [&](const auto &t) { return t.id == entity->entity_type_id; });
    auto detail =
        std::string(type == entity_types.end() ? "Elemento da história"
                                               : type->name) +
        "\nVínculo: " + role;
    if (!entity->summary.empty())
      detail += "\n" + Glib::ustring(entity->summary).substr(0, 240).raw();
    if (!link.note.empty())
      detail +=
          "\nNota do vínculo: " + Glib::ustring(link.note).substr(0, 160).raw();
    auto old = std::find_if(result.begin(), result.end(),
                            [&](const auto &v) { return v.id == link.entity; });
    if (old == result.end())
      result.push_back({link.entity, label, detail});
    else if (old->detail.find(role) == std::string::npos)
      old->detail += "\nOutro vínculo: " + role;
  }
  return result;
}
void WritingWorkspace::refresh_entity_links() {
  auto buffer = editor_.get_buffer();
  if (!entity_link_tag_) {
    entity_link_tag_ = buffer->create_tag("inde-linked-entity");
    entity_link_tag_->set_priority(0);
    entity_link_tag_->property_underline() = Pango::Underline::SINGLE;
  }
  buffer->remove_tag(entity_link_tag_, buffer->begin(), buffer->end());
  if (!current_document_)
    return;
  auto document = capture_editor_state();
  application::SemanticAnchorEngine::inspect(document);
  for (const auto &link : text_entity_links(document))
    buffer->apply_tag(entity_link_tag_,
                      buffer->get_iter_at_offset(static_cast<int>(link.start)),
                      buffer->get_iter_at_offset(static_cast<int>(link.end)));
}
void WritingWorkspace::open_linked_entities(std::size_t position) {
  try {
    require_completed_composition();
    const auto expected = interaction_context(false);
    const auto entities = linked_entities_at(position);
    if (entities.empty()) {
      signal_status_message_.emit(
          "Não há elemento da história vinculado neste ponto.");
      return;
    }
    const auto follow = [this, life = std::weak_ptr<int>(clipboard_lifetime_),
                         expected, position](const std::string &id) {
      Glib::signal_idle().connect_once([this, life, expected, position, id] {
        if (life.expired())
          return;
        try {
          require_interaction_context(expected);
          const auto now = linked_entities_at(position);
          if (std::none_of(now.begin(), now.end(),
                           [&](const auto &v) { return v.id == id; }) ||
              !service_.narrative().entity(id))
            throw std::runtime_error(
                "O vínculo mudou; abra novamente o trecho.");
          close_inline_suggestions();
          signal_entity_source_requested_.emit(id);
        } catch (const std::exception &e) {
          signal_status_message_.emit(e.what());
        }
      });
    };
    if (entities.size() == 1) {
      follow(entities.front().id);
      return;
    }
    if (!owner_window())
      return;
    auto *dialog = new OverlayDialog("Elementos vinculados neste trecho",
                                     *owner_window(), true);
    dialog->set_secondary_text(
        "Escolha a ficha que deseja abrir no Planejamento.");
    dialog->add_button("Cancelar", Gtk::ResponseType::CANCEL);
    for (const auto &entity : entities) {
      auto *button = Gtk::make_managed<Gtk::Button>(entity.label);
      button->set_tooltip_text(entity.detail);
      button->set_name("linked-entity-open-" + entity.id);
      button->signal_clicked().connect([dialog, follow, id = entity.id] {
        dialog->hide();
        Glib::signal_idle().connect_once([dialog] { delete dialog; });
        follow(id);
      });
      dialog->get_content_area()->append(*button);
    }
    dialog->present();
  } catch (const std::exception &e) {
    signal_status_message_.emit(e.what());
  }
}
} // namespace inde::ui

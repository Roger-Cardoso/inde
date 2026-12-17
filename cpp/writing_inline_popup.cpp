#include "inde/ui/writing_workspace.hpp"
#include "inline_popup_query.hpp"
#include "text_prediction_popup.hpp"
#include "ui/editor_interaction_ui_support.hpp"
#include <algorithm>
#include <stdexcept>
namespace inde::ui {
std::optional<TextPopupActions>
WritingWorkspace::inline_popup_actions(const std::string &before,
                                       std::size_t offset) try {
  if (!current_document_ || !service_.current() || composing_input() ||
      loading_editor_ || restoring_undo_ || !active_visibility_id_.empty())
    return {};
  auto query = application::inline_popup_query(
      before, project::utf8_character_count(before),
      current_document_->inline_commands);
  if (!query)
    return {};
  query->start += offset;
  query->end += offset;
  const auto epoch = edit_epoch_, revision = edit_revision_;
  const auto document = current_document_->id;
  const auto owner = service_.current()->manifest().project_id;
  const auto life = std::weak_ptr<int>(clipboard_lifetime_);
  // Snapshot the receipt, not a mutable GTK selection. Activation checks the
  // actual canonical interval again before handing control to the old flows.
  const auto current = [this, life, epoch, revision, document, owner,
                        q = *query]() {
    if (life.expired())
      throw std::runtime_error("O editor foi fechado");
    auto c = interaction_context(false);
    if (epoch != c.epoch || revision != c.revision ||
        document != c.state.document.id || owner != c.project_id ||
        c.state.selection.cursor != q.end || c.state.selection.bound != q.end ||
        application::selected_text(c.state.document, {q.start, q.end}) !=
            q.token)
      throw std::runtime_error(
          "O comando ou contexto mudou; solicite novamente as sugestões");
    return c;
  };
  TextPopupActions popup;
  popup.title = "Comandos in-line — escolha explícita";
  const auto models = application::inline_candidates(
      current_document_->inline_commands, *query);
  for (std::size_t n = 0; n < std::min<std::size_t>(8, models.size()); ++n) {
    const auto index = models[n];
    const auto model = current_document_->inline_commands[index];
    popup.items.push_back(
        {"writing-inline-template-" + std::to_string(index),
         model.prefix + model.keyword + " — " + model.label + " · Texto pronto",
         Glib::ustring(model.content).substr(0, 240).raw(),
         [this, life, current, q = *query, model] {
           if (life.expired())
             return;
           try {
             const auto c = current();
             const auto after = application::replace_selection(
                 c.state, q.start, q.end, model.content, focused_resma_id_);
             apply_edit_transaction(after, "Ação no texto: " + model.label);
             schedule_common_sheet();
             settle_common_sheet_focus(after.selection);
           } catch (const std::exception &e) {
             signal_status_message_.emit(e.what());
           }
         }});
  }
  if (application::project_inline_query(query->token)) {
    const auto entities = inline_project_entities(query->token);
    const auto types = service_.narrative().entity_types();
    for (const auto &entity : entities) {
      const auto type =
          std::find_if(types.begin(), types.end(), [&](const auto &t) {
            return t.id == entity.entity_type_id;
          });
      if (type == types.end())
        continue;
      popup.items.push_back(
          {"writing-inline-entity-" + entity.id,
           interaction_ui::clipped(entity.name, 70) + " — " + type->name +
               " · Projeto",
           "Abrir prévia: nome, resumo ou vínculo.\n" +
               interaction_ui::clipped(entity.summary, 240),
           [this, life, current, q = *query, entity, type = *type] {
             if (life.expired())
               return;
             try {
               preview_project_inline(current(), {q.start, q.end}, entity,
                                      type);
             } catch (const std::exception &e) {
               signal_status_message_.emit(e.what());
             }
           }});
    }
    if (entities.empty())
      popup.notice = "Nenhum elemento deste projeto corresponde ao comando.";
  } else if (models.empty() && query->token.starts_with('@') &&
             query->token.find(':') != std::string::npos &&
             !query->token.starts_with("@inde")) {
    popup.notice = "Tipo desconhecido. Use @personagem:, @local:, "
                   "@acontecimento:, @informacao: ou @entidade:.";
  } else if (models.empty() && !query->token.starts_with('@')) {
    popup.notice =
        "Nenhum texto pronto deste documento corresponde ao comando.";
  }
  popup.items.push_back({"writing-inline-manage", "Gerenciar textos prontos…",
                         "Criar, editar ou remover modelos deste documento.",
                         [this, life, current] {
                           if (life.expired())
                             return;
                           try {
                             (void)current();
                             show_inline_commands(true);
                           } catch (const std::exception &e) {
                             signal_status_message_.emit(e.what());
                           }
                         }});
  if (query->token == "@inde" || query->token.starts_with("@inde:"))
    popup.items.push_back({"writing-inline-help", "Ações no texto e ajuda…",
                           "Abrir o formulário existente de comandos in-line.",
                           [this, life, current] {
                             if (life.expired())
                               return;
                             try {
                               (void)current();
                               show_inline_commands();
                             } catch (const std::exception &e) {
                               signal_status_message_.emit(e.what());
                             }
                           }});
  return popup;
} catch (const std::exception &e) {
  signal_status_message_.emit(e.what());
  return TextPopupActions{
      "Comandos in-line",
      "Não foi possível consultar os comandos deste projeto.",
      {}};
}
} // namespace inde::ui

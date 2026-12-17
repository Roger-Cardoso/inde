#include "inde/application/document_edit_session.hpp"
#include "inde/application/editor_interaction.hpp"
#include "inde/application/project_service.hpp"
#include "inde/persistence/json.hpp"
#include "inde/project/document_paragraphs.hpp"
#include "inde/project/document_state.hpp"
#include "inde/project/manifest.hpp"
#include "inline_popup_query.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
using namespace inde;
namespace {
int checks{};
void need(bool value, const char *message) {
  if (!value)
    throw std::runtime_error(message);
  ++checks;
}
} // namespace
int main(int argc, char **argv) try {
  const auto root = argc > 1 ? std::filesystem::path(argv[1])
                             : std::filesystem::temp_directory_path() /
                                   ("inde-inline-" + project::new_uuid());
  need(!std::filesystem::exists(root), "Fixture destination already exists");
  std::filesystem::create_directories(root);
  setenv("XDG_CONFIG_HOME", (root / "config").c_str(), 1);
  application::ProjectService first;
  first.create(root / "A.inde", "Comandos A");
  auto document = first.writing().create_document("Comandos na folha");
  document.content = "Prólogo 🙂.\nEscreva aqui.";
  document.paragraphs = project::identify_paragraphs(document.content);
  document.inline_commands = {
      {"@", "nota", "Nota da aurora", "Nota: água e luz."},
      {"@", "noite", "Cena noturna", "A noite caiu."},
      {"@@", "nota", "Prefixo duplo", "Duplo: preservado."},
      {"#", "quebra", "Duas linhas", "Primeira linha.\nSegunda linha."},
      {"@", "ação", "Ação acentuada", "Ação concluída."}};
  document = first.writing().update_document(document);
  const auto query = [&](const std::string &text) {
    return application::inline_popup_query(
        text, project::utf8_character_count(text), document.inline_commands);
  };
  auto q = query("Olá 🙂 (@no");
  need(q && q->start == 7 && q->end == 10 && q->token == "@no",
       "Opening punctuation or Unicode offsets lost");
  need(application::inline_candidates(document.inline_commands, *q) ==
           std::vector<std::size_t>{0, 1},
       "Partial trigger lost matching templates");
  q = query("@@no");
  need(q && application::inline_candidates(document.inline_commands, *q) ==
                std::vector<std::size_t>{2},
       "Longest prefix did not win");
  q = query("@NOT");
  need(q && application::inline_candidates(document.inline_commands, *q) ==
                std::vector<std::size_t>{0},
       "Casefold recognition failed");
  q = query("@açã");
  need(q && application::inline_candidates(document.inline_commands, *q) ==
                std::vector<std::size_t>{4},
       "Decomposed Unicode keyword did not match");
  const std::vector<project::DocumentInlineCommand> equivalent_prefixes{
      {"é", "eco", "Composto", "Texto"},
      {"é", "eco", "Decomposto", "Outro texto"}};
  auto equivalent = application::inline_query("éec", 3);
  need(equivalent &&
           application::inline_candidates(equivalent_prefixes, *equivalent) ==
               std::vector<std::size_t>{0, 1},
       "Unicode-equivalent prefixes lost an explicit choice through byte "
       "length");
  need(!query("autor@exemplo.com") && !query("[autor@exemplo.com"),
       "Email became an inline command");
  need(!query("palavra") && !query("texto ") && !query(std::string(129, '@')),
       "Normal text or oversized token became command");
  need(query("@desconhecido:termo").has_value(),
       "Unknown selector cannot show useful feedback");
  need(application::project_inline_query("@PERSONAGEM:Mara")->type_key ==
           "character",
       "Uppercase project selector rejected");
  need(application::project_inline_query("@informação:causa")->type_key ==
           "information",
       "Accented project selector rejected");
  need(application::project_inline_query("@independência").has_value(),
       "Entity name starting with inde was reserved as a native command");
  need(!application::project_inline_query("@inde") &&
           !application::project_inline_query("@inde:ajuda"),
       "Native explicit command lost its reservation");
  const auto types = first.narrative().entity_types();
  const auto type_id = [&](const std::string &key) {
    const auto found =
        std::find_if(types.begin(), types.end(),
                     [&](const auto &t) { return t.key == key; });
    if (found == types.end())
      throw std::runtime_error("Missing builtin entity type");
    return found->id;
  };
  auto entity = first.narrative().create_entity(
      type_id("character"), "Mara Aurora", "Guardiã da torre da manhã.");
  project::EntityAlias alias;
  alias.entity_id = entity.id;
  alias.name = "Guardiã da Aurora";
  alias.kind = "nickname";
  alias = first.worldbuilding().save_alias(alias);
  auto event = first.narrative().create_entity(type_id("event"), "Mara chegou",
                                               "A chegada à torre.");
  (void)first.narrative().create_entity(type_id("character"), "independência",
                                        "Nome iniciado por inde.");
  persistence::EntityQuery lookup;
  lookup.search = "Guardiã da Aurora";
  const auto found = first.narrative().entities(lookup);
  need(found.size() == 1 && found.front().id == entity.id,
       "Existing project lookup does not recognize aliases");
  const auto end = project::utf8_character_count(document.content);
  auto input = application::replace_selection({document, {end, end}}, end, end,
                                              " (@NOT");
  q = application::inline_popup_query(input.document.content,
                                      input.selection.cursor,
                                      input.document.inline_commands);
  need(q.has_value(), "Typed command not recognized at its canonical cursor");
  auto after = application::replace_selection(
      input, q->start, q->end, document.inline_commands[0].content);
  need(after.document.content == document.content + " (Nota: água e luz.",
       "Inline replacement changed punctuation or previous paragraph");
  need(after.document.inline_commands == document.inline_commands,
       "Replacement changed command definitions");
  application::DocumentEditSession history;
  history.open(input);
  history.commit(after, "Comando");
  need(history.undo()->document.content == input.document.content &&
           history.redo()->document.content == after.document.content,
       "Inline replacement did not remain reversible");
  auto plain_name =
      application::replace_selection(input, q->start, q->end, entity.name);
  need(plain_name.document.semantics.annotations.empty(),
       "Text-only choice implicitly linked entity");
  auto linked = application::link_text_entity(
      plain_name.document,
      {q->start, q->start + project::utf8_character_count(entity.name)},
      entity.id, entity.name);
  need(application::entities_in_text(
           linked,
           {q->start, q->start + project::utf8_character_count(entity.name)})
           .contains(entity.id),
       "Explicit name-link choice did not create a semantic link");
  auto neighbor = first.writing().create_document("Documento vizinho");
  neighbor.content = "Outro documento.";
  neighbor.inline_commands = {
      {"!", "vizinho", "Modelo vizinho", "Somente no vizinho."}};
  neighbor.paragraphs = project::identify_paragraphs(neighbor.content);
  neighbor = first.writing().update_document(neighbor);
  need(application::inline_candidates(neighbor.inline_commands, {0, 3, "@no"})
           .empty(),
       "Templates crossed document boundary");
  application::ProjectService second;
  second.create(root / "B.inde", "Comandos B");
  auto other = second.writing().create_document("Outro projeto");
  other.content = "Somente este projeto.";
  other.paragraphs = project::identify_paragraphs(other.content);
  other = second.writing().update_document(other);
  lookup.search = "Mara";
  need(second.narrative().entities(lookup).empty(),
       "Project lookup crossed project boundary");
  need(other.inline_commands.empty(), "Templates crossed project boundary");
  persistence::json::Value metadata = persistence::json::Value::Object{
      {"document", document.id},
      {"neighbor", neighbor.id},
      {"entity", entity.id},
      {"event", event.id},
      {"owner", first.current()->manifest().project_id},
      {"owner_b", second.current()->manifest().project_id}};
  std::ofstream(root / "fixture.json")
      << persistence::json::serialize(metadata);
  std::cout << checks << " inline popup checks passed: " << root << '\n';
  return 0;
} catch (const std::exception &e) {
  std::cerr << e.what() << '\n';
  return 1;
}

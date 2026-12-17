#include "inde/application/project_service.hpp"
#include "inde/application/proofreading_service.hpp"
#include "inde/application/semantic_anchor_engine.hpp"
#include "inde/application/text_semantic_service.hpp"
#include "inde/persistence/enchant_spelling_provider.hpp"
#include "inde/persistence/json.hpp"
#include "inde/persistence/project_database_repository.hpp"
#include "inde/project/document_paragraphs.hpp"
#include "inde/project/manifest.hpp"
#include "text_entity_links.hpp"
#include "text_prediction.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <sqlite3.h>
using namespace inde;
using namespace inde::prediction;
namespace {
int checks{};
void need(bool value, const char *message) {
  if (!value)
    throw std::runtime_error(message);
  ++checks;
}
bool has(const std::vector<Suggestion> &items, const std::string &word) {
  return std::any_of(items.begin(), items.end(),
                     [&](const auto &s) { return s.text == word; });
}
Query q(const std::string &text, const std::string &owner) {
  auto query = prediction::query(text);
  query.project_id = owner;
  return query;
}
VocabularyRequest request(application::ProjectService &service,
                          DictionarySnapshot dictionary = {}) {
  VocabularyRequest r;
  r.project_id = service.current()->manifest().project_id;
  r.database = persistence::ProjectDatabaseRepository::database_path(
      service.current()->path());
  r.stamp = vocabulary_stamp(r.database);
  r.dictionary = std::move(dictionary);
  return r;
}
std::int64_t scalar(const std::filesystem::path &path, const char *sql) {
  sqlite3 *db{};
  sqlite3_open(path.c_str(), &db);
  sqlite3_stmt *s{};
  sqlite3_prepare_v2(db, sql, -1, &s, nullptr);
  auto value = sqlite3_step(s) == SQLITE_ROW ? sqlite3_column_int64(s, 0) : -1;
  sqlite3_finalize(s);
  sqlite3_close(db);
  return value;
}
} // namespace
int main(int argc, char **argv) try {
  const auto root = argc > 1 ? std::filesystem::path(argv[1])
                             : std::filesystem::temp_directory_path() /
                                   ("inde-vocabulary-" + project::new_uuid());
  std::filesystem::create_directories(root);
  setenv("XDG_CONFIG_HOME", (root / "config").c_str(), 1);
  application::ProjectService first;
  first.create(root / "A.inde", "Vocabulário A");
  const auto owner = first.current()->manifest().project_id;
  persistence::JsonDictionaryStore store(root / "dictionaries.json");
  persistence::EnchantSpellingProvider spelling;
  application::ProofreadingService proofreading(store, spelling);
  const auto dictionary =
      proofreading.create_dictionary("Vocabulário de teste").id;
  proofreading.add_word(dictionary, "IsoLúmen");
  proofreading.add_word(dictionary, "guarda-lumes");
  auto provider = personal_dictionary_provider(proofreading);
  const auto types = first.narrative().entity_types();
  const auto character =
      std::find_if(types.begin(), types.end(), [](const auto &t) {
        return t.key == "character";
      })->id;
  for (int n = 0; n < 105; ++n)
    (void)first.narrative().create_entity(character, "Pessoa de teste " +
                                                         std::to_string(n));
  auto entity = first.narrative().create_entity(character, "Vareon",
                                                "Guardiã das torres da aurora");
  project::EntityAlias alias;
  alias.entity_id = entity.id;
  alias.name = "Dom Vareon";
  alias.kind = "nickname";
  alias = first.worldbuilding().save_alias(alias);
  auto calendar = project::calendar_template("gregorian");
  calendar.id.clear();
  calendar.name = "Calendário da Aurora";
  calendar.engine = "custom";
  calendar.rule_revision.clear();
  calendar.months[0].name = "Aurimês";
  calendar.weekdays[0] = "Solvago";
  calendar.clock[0].singular = "clarão";
  calendar.clock[0].plural = "clarões";
  calendar.clock[0].symbol = "cl";
  calendar = first.worldbuilding().create_calendar(calendar);
  const auto axis = first.planning().create_time_axis("Era de Lúmen");
  const auto point =
      first.planning().create_time_point(axis.id, 0, "Aurora de Vareon");
  first.worldbuilding().assign_calendar(axis.id, calendar.id, 0, {});
  project::TemporalReference reference;
  reference.axis_id = axis.id;
  reference.calendar_id = calendar.id;
  reference.label = "Noite de Sávia";
  reference.year = 1;
  reference.month = 1;
  reference.day = 1;
  reference = first.worldbuilding().save_temporal_reference(reference);
  VocabularySource source;
  auto req = request(first, provider());
  auto snapshot = source.snapshot(req);
  need(source.snapshot(req) == snapshot, "Vocabulary cache not reused");
  need(snapshot->entries.size() > 110,
       "Entity source silently stopped at 100 rows");
  Engine engine(root / "missing-model", root / "missing-dictionary",
                root / "learning.sqlite3");
  Options options;
  options.spelling = false;
  auto suggestions = engine.predict(q("iso", owner), options, snapshot);
  need(has(suggestions, "IsoLúmen"),
       "Personal dictionary did not preserve spelling");
  need(has(engine.predict(q("guarda-lu", owner), options, snapshot),
           "guarda-lumes"),
       "Hyphenated personal word missing");
  need(has(engine.predict(q("var", owner), options, snapshot), "Vareon"),
       "Canonical entity not offered");
  auto compound =
      engine.predict(q("falou com Dom Va", owner), options, snapshot);
  auto picked =
      std::find_if(compound.begin(), compound.end(),
                   [](const auto &s) { return s.text == "Dom Vareon"; });
  need(picked != compound.end() && picked->replace_chars == 6 &&
           picked->origin == Origin::Alias,
       "Compound alias duplicates its first word or loses provenance");
  for (const auto &[prefix, term] :
       std::vector<std::pair<std::string, std::string>>{
           {"aurim", "Aurimês"},
           {"solva", "Solvago"},
           {"clarõ", "clarões"},
           {"era de lú", "Era de Lúmen"},
           {"noite de sá", "Noite de Sávia"}})
    need(has(engine.predict(q(prefix, owner), options, snapshot), term),
         "Temporal term missing");
  need(has(engine.predict(q("ela disse: (Dom Va", owner), options, snapshot),
           "Dom Vareon"),
       "Compound alias after punctuation missing");
  need(has(engine.predict(q("ela disse: “Va", owner), options, snapshot),
           "Vareon"),
       "Entity after quotation mark missing");
  auto spelling_options = options;
  spelling_options.spelling = true;
  const auto known =
      engine.predict(q("IsoLúmen", owner), spelling_options, snapshot);
  need(std::none_of(known.begin(), known.end(),
                    [](const auto &s) { return s.kind == Kind::Spelling; }),
       "Personal word still offered as a spelling error");
  engine.accept(q("iso", owner), suggestions.front());
  need(scalar(root / "learning.sqlite3",
              "SELECT count(*) FROM choices_scoped") == 0,
       "Dictionary acceptance entered the statistical learning table");
  proofreading.set_dictionary_enabled(dictionary, false);
  auto disabled = source.snapshot(request(first, provider()));
  need(!has(engine.predict(q("iso", owner), options, disabled), "IsoLúmen"),
       "Disabled personal dictionary still contributes");
  proofreading.set_dictionary_enabled(dictionary, true);
  auto enabled = source.snapshot(request(first, provider()));
  need(has(engine.predict(q("iso", owner), options, enabled), "IsoLúmen"),
       "Re-enabled dictionary did not refresh");
  proofreading.remove_word(dictionary, "guarda-lumes");
  need(!has(engine.predict(q("guarda-lu", owner), options,
                           source.snapshot(request(first, provider()))),
            "guarda-lumes"),
       "Removed personal word still contributes");
  proofreading.add_word(dictionary, "guarda-lumes");
  auto wrong_owner = request(first, provider());
  wrong_owner.project_id = project::new_uuid();
  bool owner_refused = false;
  try {
    source.snapshot(wrong_owner);
  } catch (const std::exception &) {
    owner_refused = true;
  }
  need(owner_refused, "Read-only vocabulary accepted wrong database owner");
  auto no_entities = options;
  no_entities.entities = false;
  need(!has(engine.predict(q("var", owner), no_entities, enabled), "Vareon"),
       "Entity source toggle ignored");
  auto stale = request(first, provider());
  entity.name = "Vareon Renovada";
  entity = first.narrative().update_entity(entity);
  bool refused = false;
  try {
    source.snapshot(stale);
  } catch (const std::exception &) {
    refused = true;
  }
  need(refused, "Stale vocabulary request accepted after rename");
  auto renamed = source.snapshot(request(first, provider()));
  need(
      has(engine.predict(q("var", owner), options, renamed), "Vareon Renovada"),
      "Renamed entity not refreshed");
  first.worldbuilding().remove_alias(alias);
  auto removed = source.snapshot(request(first, provider()));
  need(!has(engine.predict(q("Dom Va", owner), options, removed), "Dom Vareon"),
       "Removed alias still contributes");
  application::ProjectService second;
  second.create(root / "B.inde", "Vocabulário B");
  auto req_b = request(second, provider());
  const auto owner_b = req_b.project_id;
  auto b = source.snapshot(req_b);
  need(!has(engine.predict(q("var", owner_b), options, b), "Vareon Renovada"),
       "Entity leaked into another project");
  need(!has(engine.predict(q("aurim", owner_b), options, b), "Aurimês"),
       "Calendar leaked into another project");
  need(engine.predict(q("var", owner_b), options, renamed).empty(),
       "Snapshot owner mismatch accepted");
  need(has(engine.predict(q("iso", owner_b), options, b), "IsoLúmen"),
       "Explicit profile dictionary is not available in its intended profile "
       "scope");
  auto accepted = q("um caminho ", owner);
  engine.accept(accepted, {"sigilofictício", Kind::NextWord, 0});
  need(has(engine.predict(q("um sigilo", owner), options), "sigilofictício"),
       "Per-project learning was not retained");
  need(engine.predict(q("um sigilo", owner_b), options).empty(),
       "Statistical learning crossed projects");
  scalar(root / "learning.sqlite3",
         "CREATE TABLE choices(context TEXT,word TEXT,n INTEGER)");
  scalar(root / "learning.sqlite3",
         "INSERT INTO choices VALUES('', 'vazamentolegado', 9999)");
  need(!has(engine.predict(q("vazamento", owner), options), "vazamentolegado"),
       "Unscoped legacy learning was attributed to a project");
  const auto learned_count =
      scalar(root / "learning.sqlite3", "SELECT count(*) FROM choices_scoped");
  engine.accept(prediction::query("sem projeto "),
                {"semprojetoficticio", Kind::NextWord, 0});
  need(scalar(root / "learning.sqlite3",
              "SELECT count(*) FROM choices_scoped") == learned_count,
       "Learning accepted a query without a project UUID");
  engine.clear_learning();
  need(scalar(root / "learning.sqlite3", "SELECT count(*) FROM choices") == 0 &&
           scalar(root / "learning.sqlite3",
                  "SELECT count(*) FROM choices_scoped") == 0,
       "Explicit clear did not remove legacy and scoped choices");
  auto d = first.writing().create_document("Vínculos no texto");
  d.content = "Vareon abriu a porta. Um trecho sem vínculo.";
  d.paragraphs = project::identify_paragraphs(d.content);
  d = first.writing().update_document(d);
  const auto annotation_types = first.writing().semantic_types();
  const auto *type = project::find_annotation_type(annotation_types,
                                                   "inde.semantic.dialogue", 1);
  d = application::TextSemanticService::create(
      d, *type, 0, 6,
      {{"speaker", {project::SemanticFieldKind::Entity, {entity.id}}}});
  application::SemanticAnchorEngine::inspect(d);
  auto links = ui::text_entity_links(d);
  need(links.size() == 1 && links.front().entity == entity.id &&
           links.front().start == 0 && links.front().end == 6,
       "Resolved semantic interval did not expose its entity UUID");
  auto archived = d;
  archived.semantics.annotations.back().status = "archived";
  need(ui::text_entity_links(archived).empty(),
       "Archived annotation became a link");
  auto unresolved = d;
  unresolved.semantics.anchors.front().state =
      project::AnchorResolution::Ambiguous;
  need(ui::text_entity_links(unresolved).empty(),
       "Unresolved anchor became a link");
  auto plain = d;
  plain.semantics = {};
  plain.entity_references = {{project::new_uuid(), entity.id,
                              d.anchors.front().id, "Menção explícita"}};
  need(ui::text_entity_links(plain).size() == 1,
       "Legacy explicit entity reference did not become a link");
  plain.entity_references.clear();
  need(ui::text_entity_links(plain).empty(),
       "A written name without a link was interpreted as a link");
  d = first.writing().update_document(d);
  // Keep an alternate name in the fixture for real popup/UI navigation tests.
  alias.id.clear();
  alias = first.worldbuilding().save_alias(alias);
  auto other_document = second.writing().create_document("Outro projeto");
  other_document.content = "Este projeto tem seu próprio vocabulário.";
  other_document.paragraphs =
      project::identify_paragraphs(other_document.content);
  other_document = second.writing().update_document(other_document);
  auto other_entity =
      first.narrative().create_entity(character, "Mara da Aurora");
  auto multi = first.writing().create_document("Vínculos múltiplos");
  multi.content = d.content;
  multi.paragraphs = project::identify_paragraphs(multi.content);
  multi = first.writing().update_document(multi);
  multi = application::TextSemanticService::create(
      multi, *type, 0, 6,
      {{"speaker", {project::SemanticFieldKind::Entity, {entity.id}}}});
  multi.entity_references = {{project::new_uuid(), other_entity.id,
                              multi.anchors.front().id,
                              "Outro elemento citado"}};
  multi = first.writing().update_document(multi);
  application::SemanticAnchorEngine::inspect(multi);
  need(ui::text_entity_links(multi).size() == 2,
       "Overlapping explicit entity links lost one of the identities");
  persistence::json::Value meta =
      persistence::json::Value::Object{{"owner", owner},
                                       {"owner_b", owner_b},
                                       {"entity", entity.id},
                                       {"document", d.id},
                                       {"alias", alias.id},
                                       {"calendar", calendar.id},
                                       {"dictionary", dictionary},
                                       {"other_entity", other_entity.id},
                                       {"multi_document", multi.id}};
  std::ofstream(root / "fixture.json") << persistence::json::serialize(meta);
  std::cout << checks << " vocabulary/link checks passed: " << root << '\n';
  return 0;
} catch (const std::exception &e) {
  std::cerr << e.what() << '\n';
  return 1;
}

#include "editor_design.hpp"
#include "editorial_organization.hpp"
#include "editorial_production.hpp"
#include "inde/persistence/document_snapshot.hpp"
#include "inde/persistence/project_database_repository.hpp"
#include "inde/persistence/sqlite_database.hpp"
#include "object_composite_pilot.hpp"
#include <algorithm>
#include <filesystem>
#include <iostream>
#include <limits>
#include <tuple>
using namespace inde;
namespace {
int checks{};
void need(bool x, const char *message) {
  if (!x)
    throw std::runtime_error(message);
  ++checks;
}
template <class F> void refuses(F f) {
  bool bad = false;
  try {
    f();
  } catch (const std::exception &) {
    bad = true;
  }
  need(bad, "Invalid operation accepted");
}
using V = persistence::json::Value;
using O = V::Object;
using Session = objects::pilot::Session;
V view(Session &s) { return s.request(O{{"op", "view"}}).at("state"); }
V op(Session &s, std::string name, O args = {}) {
  args["op"] = name;
  args["expected"] = view(s).at("revision");
  auto r = s.request(args);
  need(r.at("accepted").as_boolean(), "Object operation rejected");
  return r.at("state");
}
} // namespace
int main() {
  try {
    editor::Design d;
    d.styles.emplace(
        "base",
        editor::Style{"base", "Base", "", {{"p_after", 8}, {"font_size", 14}}});
    d.styles.emplace(
        "child", editor::Style{"child", "Filho", "base", {{"p_after", 12}}});
    d.objects["paragraph"] = {{"style", "child"}, {"p_first_line", 24}};
    editor::validate(d, {"paragraph"});
    auto p = editor::resolve(d, "paragraph");
    need(editor::number(p, "p_after") == 12 &&
             editor::number(p, "font_size") == 14,
         "Style chain failed");
    need(editor::number(p, "p_first_line") == 24, "Instance overrides lost");
    need(persistence::json::serialize(
             editor::encode(editor::decode(editor::encode(d)))) ==
             persistence::json::serialize(editor::encode(d)),
         "Design roundtrip drift");
    auto invalid = d;
    invalid.styles.at("base").parent = "child";
    refuses([&] { editor::validate(invalid); });
    invalid = d;
    invalid.objects["paragraph"]["style"] = "missing";
    refuses([&] { editor::validate(invalid); });
    refuses([&] { editor::validate(d, {"other"}); });
    refuses(
        [&] { editor::validate_properties({{"fill", "red; color:white"}}); });
    refuses([&] {
      editor::validate_properties(
          {{"x", std::numeric_limits<double>::infinity()}});
    });
    invalid = d;
    invalid.objects["paragraph"]["crop_left"] = 80;
    invalid.objects["paragraph"]["crop_right"] = 30;
    refuses([&] { editor::validate(invalid); });
    need(editor::snap_coordinate(21, 10, {22}, 4, true) == 22,
         "Guide snapping failed");
    need(editor::snap_coordinate(19, 10, {22}, 4, false) == 19,
         "Snap disabled failed");
    const auto root = std::filesystem::temp_directory_path() /
                      ("inde-design-" + project::new_uuid());
    std::filesystem::create_directories(root);
    setenv("XDG_CONFIG_HOME", (root / "config").c_str(), 1);
    application::ProjectService service;
    service.create(root / "fixture.inde", "Composição fictícia");
    const auto work = service.start_work("Obra", "", "Universo");
    const auto principal =
        service.structures().active_editorial(work.id).value();
    const auto second =
        service.structures().create_editorial(work.id, "Alternativa");
    const auto types = service.structural_element_types();
    need(!types.empty(), "No structural types");
    const auto a = service.create_structural_node(
        work.id, {}, types.front().id, "1", "Original", principal.id);
    const auto b = service.create_structural_node(
        work.id, {}, types.front().id, "1", "Alternativa", second.id);
    need(service.structures().active_editorial(work.id)->id == principal.id,
         "Editing activated alternate");
    const auto alternate_nodes =
        service.structural_nodes_for_work(work.id, second.id);
    need(alternate_nodes.size() == 1 && alternate_nodes.front().id == b.id,
         "Explicit view ignored");
    auto doc =
        service.writing().create_document("Documento compartilhado", a.id);
    doc.content = "Uma linha.\nOutra linha.";
    doc.paragraphs = project::identify_paragraphs(doc.content);
    doc = service.writing().update_document(doc);
    auto doc2 = service.writing().create_document("Segundo documento", a.id);
    const auto source = persistence::encode_document_snapshot(doc);
    auto snap = editorial::read(service);
    need(snap.revision == editorial::read(service).revision,
         "Reading changed the revision");
    auto find = [&](const std::string &id) -> const editorial::Organization & {
      for (const auto &o : snap.organizations)
        if (o.structure == id)
          return o;
      throw std::runtime_error("No organization");
    };
    need(find(principal.id).placements.size() == 2,
         "Legacy document placement lost");
    editorial::place(service, {second.id, doc.id, b.id, 1000}, snap.revision);
    snap = editorial::read(service);
    need(find(second.id).placements.size() == 1 &&
             find(principal.id).placements.size() == 2,
         "Shared placement changed original");
    refuses([&] {
      editorial::place(service, {second.id, doc.id, a.id, 0}, snap.revision);
    });
    refuses(
        [&] { editorial::place(service, {second.id, doc.id, b.id, 0}, 0); });
    editorial::place(service, {second.id, doc2.id, b.id, 500}, snap.revision);
    snap = editorial::read(service);
    need(find(second.id).placements.front().document == doc2.id,
         "Document order ignored");
    editorial::step_history(service, false, snap.revision);
    snap = editorial::read(service);
    need(find(second.id).placements.size() == 1, "Undo placement failed");
    editorial::step_history(service, true, snap.revision);
    snap = editorial::read(service);
    need(find(second.id).placements.size() == 2, "Redo placement failed");
    editorial::place(service, {principal.id, doc.id, {}, 0}, snap.revision);
    snap = editorial::read(service);
    need(!find(principal.id).placements.front().node ||
             !find(principal.id).placements.back().node,
         "Unplaced tombstone failed");
    need(persistence::encode_document_snapshot(
             *service.writing().document(doc.id)) == source,
         "Placement modified prose");
    service.delete_structural_branch(b.id);
    snap = editorial::read(service);
    need(!find(second.id).placements.front().node,
         "Deleting a node left a dangling placement");
    need(service.restore_last_structural_deletion(), "Node undo unavailable");
    snap = editorial::read(service);
    need(find(second.id).placements.front().node == b.id,
         "Node undo lost placement");
    persistence::DocumentQuery filter;
    filter.editorial_node_id = b.id;
    need(service.writing().document_count(filter) == 2,
         "Editorial filter omitted shared placements");
    need(service.writing().document_summaries(filter).size() == 2,
         "Editorial summary query omitted placements");
    application::ProductionChoices choices;
    choices[b.id] = {true, {doc.id}};
    const auto output = editorial::prepare(
        service, second.id, work,
        service.structural_nodes_for_work(work.id, second.id),
        service.writing().documents(), choices, {});
    need(output.units.size() == 1 && output.units.front().documents.size() == 1,
         "Secondary output preparation failed");
    need(persistence::encode_document_snapshot(
             output.units.front().documents.front()) == source,
         "Output projection rewrote canonical metadata");
    const auto duplicate = service.structures().duplicate_editorial(
        second.id, "Cópia da alternativa", false);
    editorial::copy_placements(service, second.id, duplicate.id,
                               editorial::read(service).revision);
    const auto duplicated = editorial::read(service);
    const auto duplicate_org = std::find_if(
        duplicated.organizations.begin(), duplicated.organizations.end(),
        [&](const auto &o) { return o.structure == duplicate.id; });
    need(duplicate_org != duplicated.organizations.end() &&
             duplicate_org->placements.size() == 2,
         "Duplicating an organization lost placements");
    const auto owner = service.current()->manifest().project_id;
    const auto parent = service.current()->path() / "documents/composed";
    std::filesystem::create_directories(parent);
    std::filesystem::permissions(parent, std::filesystem::perms::owner_all);
    const auto workspace = parent / doc.id;
    {
      Session session(workspace, owner, doc,
                      objects::pilot::DocumentBinding::Live);
      auto state = view(session);
      const auto id =
          state.at("paragraphs").as_array().front().at("id").as_string();
      editor::Design design;
      design.objects[id] = {
          {"p_after", 18}, {"p_indent_left", 28}, {"fill", "#e1f1ff"}};
      op(session, "set_context", {{"context", "composition"}});
      state = op(session, "edit_design", {{"value", editor::encode(design)}});
      need(state.at("composition_version").as_integer() == 7,
           "New design version missing");
      op(session, "undo");
      need(editor::decode(view(session).at("design")).objects.empty(),
           "Design undo failed");
      op(session, "redo");
      op(session, "save");
      const auto captured =
          Session::publication_snapshot(workspace, owner, doc);
      need(captured.at("version").as_integer() == 2 &&
               editor::decode(captured.at("design")).objects.contains(id),
           "Design absent from output");
    }
    {
      Session session(workspace, owner, doc,
                      objects::pilot::DocumentBinding::Live);
      need(!editor::decode(view(session).at("design")).objects.empty(),
           "Reopen lost design");
    }
    {
      persistence::SqliteDatabase db(
          persistence::ProjectDatabaseRepository::database_path(
              service.current()->path()));
      need(db.query_text("PRAGMA integrity_check") == "ok",
           "Database integrity failed");
      auto fk = db.prepare("PRAGMA foreign_key_check");
      need(!fk.step(), "Foreign keys failed");
    }
    service.save();
    std::cout
        << "PASS " << checks
        << " verificações de aparência, organizações, histórico e integridade; "
        << root << '\n';
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}

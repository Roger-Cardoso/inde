#include "project_file_open.hpp"
#include "project_file_transport.hpp"
#include "inde/application/project_service.hpp"
#include "inde/persistence/sqlite_database.hpp"
#include "inde/project/manifest.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <sys/stat.h>
using namespace inde;
using namespace project_file;
namespace fs = std::filesystem;
namespace {
int checks{};
void need(bool b, const char *why) { if (!b) throw std::runtime_error(why); ++checks; }
std::string bytes(const fs::path &p) { std::ifstream s(p, std::ios::binary); return {std::istreambuf_iterator<char>(s), {}}; }
std::map<std::string, std::string> inventory(const fs::path &root) {
  std::map<std::string, std::string> out;
  for (const auto &e : fs::recursive_directory_iterator(root)) {
    if (e.is_regular_file()) {
      const auto value = bytes(e.path());
      out[e.path().lexically_relative(root).generic_string()] = sha256(Bytes(value.begin(), value.end()));
    }
  }
  return out;
}
template<class F> void refuses(F fn, const char *why) {
  bool rejected{};
  try { fn(); } catch (const std::exception &) { rejected = true; }
  need(rejected, why);
}
}
int main() {
  const auto root = fs::temp_directory_path() / ("inde-p5-import-" + project::new_uuid());
  try {
    fs::create_directories(root); setenv("XDG_CONFIG_HOME", (root / "profile").c_str(), 1);
    const auto source = root / "Old.inde", target = root / "New.inde", state = root / "state";
    std::string work, parent, child, document;
    {
      application::ProjectService owner;
      owner.create(source, "Projeto original");
      work = owner.start_work("Uma obra", {}, "Um universo").id;
      parent = owner.create_structural_node(work, std::nullopt, project::StructuralNodeType::Volume, "Volume").id;
      child = owner.create_structural_node(work, parent, project::StructuralNodeType::Chapter, "Capítulo").id;
      auto d = owner.writing().create_document("Documento original"); document = d.id;
      d.content = "Texto preservado na importação."; d = owner.writing().update_document(d);
      owner.save(); owner.close();
      std::ofstream(source / "recurso.bin", std::ios::binary) << "Synthetic resource";
    }
    const auto original = inventory(source);
    OperationControl cancelled; need(cancelled.cancel(), "Cancel request refused");
    refuses([&] { import_directory_file(source, target, state, cancelled); }, "Cancelled import published");
    need(!fs::exists(target) && inventory(source) == original, "Cancelled import changed original");
    OperationControl nested;
    refuses([&] { import_directory_file(source, target, source / "state", nested); }, "Nested private area accepted");
    need(inventory(source) == original && !fs::exists(source / "state"), "Nested area modified source");
    OperationControl native_cancel([](auto phase, auto &control) { if (phase == OperationPhase::LoadingProject) control.cancel(); });
    refuses([&] { import_directory_file(source, target, state, native_cancel); }, "Native validation cancellation published");
    need(!fs::exists(target) && inventory(source) == original, "Validation cancellation lost source or published");
    // Make the native editorial tree invalid while keeping foreign keys valid.
    {
      persistence::SqliteDatabase db(source / "data/project.sqlite3");
      auto q = db.prepare("UPDATE editorial_nodes SET parent_id=? WHERE id=?");
      q.bind(1, child); q.bind(2, parent); q.run();
    }
    const auto invalid = inventory(source);
    OperationControl bad;
    refuses([&] { import_directory_file(source, target, state, bad); }, "Invalid native tree published");
    need(!fs::exists(target) && inventory(source) == invalid, "Invalid import changed source");
    {
      persistence::SqliteDatabase db(source / "data/project.sqlite3");
      auto q = db.prepare("UPDATE editorial_nodes SET parent_id=NULL WHERE id=?"); q.bind(1, parent); q.run();
    }
    const auto before = inventory(source);
    OperationControl valid;
    import_directory_file(source, target, state, valid);
    need(fs::is_regular_file(target) && valid.cancel() == false, "Import did not seal published file");
    need(inventory(source) == before, "Successful import modified original bytes");
    const auto published = bytes(target);
    OperationControl existing;
    refuses([&] { import_directory_file(source, target, state, existing); }, "Existing destination overwritten");
    need(bytes(target) == published, "Existing target changed");
    auto session = FileSession::open(target, state);
    auto domain = prepare_file_domain(*session, valid);
    application::ProjectService receiver; receiver.adopt_open(std::move(domain));
    need(receiver.writing().document(document)->content == "Texto preservado na importação.", "Imported domain lost text");
    need(bytes(session->working() / "recurso.bin") == bytes(source / "recurso.bin"), "Resource lost");
    need(receiver.current()->path() != source, "Writer bound to old source");
    auto edited = *receiver.writing().document(document); edited.content = "Editado apenas no arquivo novo.";
    edited = receiver.writing().update_document(edited); receiver.save(); receiver.close();
    session->save("Novo arquivo"); session->finish();
    need(inventory(source) == before, "Editing imported file wrote original");
    const auto current = session->working(), folder = current.parent_path();
    auto areas = session->recovery_areas();
    need(areas.size() == 1 && areas[0].current && areas[0].registered && areas[0].regular, "Current recovery missing");
    const auto meta = bytes(folder / "session.json");
    const auto orphan = folder / ("work-" + project::new_uuid() + ".inde");
    fs::create_directory(orphan); std::ofstream(orphan / "draft.txt") << "Unregistered draft";
    const auto linked = folder / ("work-" + project::new_uuid() + ".inde");
    fs::create_directory_symlink(source, linked);
    const auto inventory_before = inventory(current);
    areas = session->recovery_areas();
    need(areas.size() == 3, "Orphan/link not exposed");
    bool found_orphan{}, found_link{};
    for (const auto &area : areas) {
      if (area.path == orphan) found_orphan = !area.registered && area.regular && area.files == 1 && area.bytes == 18;
      if (area.path == linked) found_link = !area.regular && area.files == 0 && area.bytes == 0;
    }
    need(found_orphan && found_link, "Inventory followed link or hid orphan");
    need(bytes(folder / "session.json") == meta && inventory(current) == inventory_before && fs::exists(orphan), "Inventory repaired or removed data");
    OperationControl stop; stop.cancel();
    refuses([&] { session->recovery_areas(&stop); }, "Inventory cancellation ignored");
    need(bytes(folder / "session.json") == meta, "Cancelled inventory changed metadata");
    // Invalid reserved descriptors confer no authority and are preserved.
    std::ofstream(folder / "reserved-test.json") << "{";
    areas = session->recovery_areas();
    need(areas.size() == 3 && bytes(folder / "reserved-test.json") == "{", "Damaged descriptor hidden or changed");
    const auto missing_name = "work-" + project::new_uuid() + ".inde";
    auto missing_record = meta;
    const auto at = missing_record.find(current.filename().string());
    need(at != std::string::npos, "Missing descriptor fixture");
    missing_record.replace(at, current.filename().string().size(), missing_name);
    std::ofstream(folder / "reserved-missing.json") << missing_record;
    areas = session->recovery_areas();
    need(areas.size() == 4 && std::any_of(areas.begin(), areas.end(), [&](const auto &area) {
      return area.path.filename() == missing_name && area.registered && !area.regular && area.files == 0;
    }), "Missing preserved area was hidden or marked importable");
    need(bytes(folder / "reserved-missing.json") == missing_record, "Missing-area descriptor modified");
    // A source mutation after validation must be detected before publication.
    const auto changed_target = root / "Changed.inde";
    OperationControl change;
    refuses([&] { pack_directory(source, changed_target, TransportProfile::Blocks, &change,
      [&](Store &, const State &) { std::ofstream(source / "recurso.bin") << "Changed fixture"; }); },
      "Source mutation during validation was published");
    need(!fs::exists(changed_target), "Changed source published destination");
    const auto revised_target = root / "Revised.inde";
    OperationControl revision;
    bool rejected_revision{};
    try {
      pack_directory(source, revised_target, TransportProfile::Blocks, &revision,
        [&](Store &store, const State &expected) {
          Record extra; extra.key = "extra"; extra.kind = "note";
          static_cast<void>(store.apply(expected, {{extra.key, 0, extra}}, {}, "Invalid validator"));
        });
    } catch (const Error &error) { rejected_revision = error.code == "validation_changed"; }
    need(rejected_revision, "Validator changed candidate state without refusal");
    need(!fs::exists(revised_target), "Changed candidate published");
    need(!fs::is_directory(target), "Old directory model created for destination");
    session.reset(); fs::remove_all(root);
    std::cout << "P5 file-only import and recovery inventory: " << checks << " checks OK\n";
  } catch (const std::exception &e) { std::cerr << e.what() << "\nEvidence: " << root << '\n'; return 1; }
}

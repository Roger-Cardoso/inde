#pragma once
// Explicit diagnostic hosts only. No fixture is selected in normal startup.
#include "project_file_session.hpp"
#include "project_file_transport.hpp"
#include "inde/persistence/json.hpp"
#include <fstream>
#include <gtkmm.h>
namespace inde::project_file::testing {
inline std::filesystem::path packet_for(const std::filesystem::path &source) {
  const auto root = source.parent_path() / "diagnostic-state";
  g_setenv("XDG_STATE_HOME", root.c_str(), true);
  const auto packet = source.parent_path() / (source.stem().string() + "-arquivo.inde");
  pack_directory(source, packet, TransportProfile::Blocks);
  return packet;
}
inline bool busy(Gtk::Widget &widget) {
  if (widget.get_name() == "native-file-task-stage" && widget.get_mapped()) return true;
  for (auto *child = widget.get_first_child(); child; child = child->get_next_sibling())
    if (busy(*child)) return true;
  return false;
}
inline bool adopted(Gtk::Widget &widget, const std::filesystem::path &packet) {
  if (auto *label = dynamic_cast<Gtk::Label *>(&widget);
      label && label->get_name() == "native-project-file" && label->get_mapped() &&
      label->get_text().raw() == packet.filename().string()) return true;
  for (auto *child = widget.get_first_child(); child; child = child->get_next_sibling())
    if (adopted(*child, packet)) return true;
  return false;
}
inline std::filesystem::path working(const std::filesystem::path &packet) {
  const auto file = std::filesystem::canonical(packet).string();
  for (const auto &entry : std::filesystem::recursive_directory_iterator(FileSession::default_root())) {
    if (entry.path().filename() != "session.json") continue;
    std::ifstream input(entry.path());
    const std::string bytes{std::istreambuf_iterator<char>(input), {}};
    const auto value = parse_json(bytes);
    if (value.at("file").as_string() == file)
      return entry.path().parent_path() / value.at("working").as_string();
  }
  throw std::runtime_error("Diagnostic single-file workspace not found");
}
inline std::filesystem::path readback(const std::filesystem::path &packet,
                                     const std::filesystem::path &folder) {
  auto store = Store::open(packet);
  unpack_directory(store, store.head().sequence, folder);
  return folder;
}
} // namespace inde::project_file::testing

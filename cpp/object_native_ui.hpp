#pragma once
#include "inde/application/project_service.hpp"
#include "inde/persistence/json.hpp"
#include "inde/project/narrative_sections.hpp"
#include <functional>
#include "inde/ui/context_menu.hpp"
#include <gtkmm.h>
#include <map>
#include <memory>
#include <optional>
namespace inde::ui {
// One mixed sheet owned by WritingWorkspace. Paragraph viewports edit the
// original Writing buffer; specialties change instruments, never the content.
class ObjectDocumentEditor final : public Gtk::Box {
public:
  ObjectDocumentEditor(application::ProjectService &, Gtk::Window &,
                       const std::string &document);
  ~ObjectDocumentEditor() override;
  void synchronize_document(const project::Document &);
  void refresh_text_views();
  void focus_text(int offset, bool reveal = true);
  // Reveal the canonical selection while retaining focus in Find/inspectors.
  void reveal_text(int offset);
  void preserve_viewport();
  persistence::json::Value capture_viewport() const;
  void restore_viewport(const persistence::json::Value &);
  std::function<Gtk::Widget *(const std::string &)> paragraph_view;
  std::function<Gtk::Widget *(const std::string &)> narrative_input_view;
  std::function<std::optional<std::map<std::string, std::string>>(
      const project::Document &)>
      visible_paragraphs;
  std::function<bool()> text_composing;
  void set_specialty(const std::string &);
  void open_object_search(const std::string &query = {});
  void open_paragraph_design();
  void open_design_guides();
  void open_output(bool html);
  // A view preference, independent of specialty and of the stored document.
  void show_document_structure(bool);
  void set_narrative_sections(const project::NarrativeIndex &);
  void set_narrative_cursor(std::size_t);
  std::function<void(const std::string &)> edit_narrative_section;
  std::function<void(const std::string &,bool)> preview_narrative_structure;
  std::function<std::string(const std::string &,const std::string &)> rename_narrative_section;
  std::function<void(const std::string &,bool)> retire_narrative_section;
  std::function<std::pair<std::string,std::size_t>()> narrative_insertion;
  std::function<void(std::size_t)> navigate_narrative;
  std::function<std::string(const std::string &, std::size_t,
      const project::NarrativeField &, const project::NarrativeField &)> change_narrative_field;
  bool can_leave() const;
  bool request_leave(const std::string &action, std::function<void()> resume);
  void mount_editor_chrome(Gtk::Box *commands, Gtk::Box *document_menu);
  void show_navigation(bool);
  void insert_object(const std::string &);
  void set_document_navigation(std::function<void(const std::string &)>);
  bool object_history_context() const;
  bool can_undo_object(bool redo) const;
  void step_object_history(bool redo);
  std::function<void()> history_changed;
  void show_tools(bool);
  void toggle_tools();
  void reveal_tool(Gtk::Widget &);
  void set_specialty_panel(Gtk::Widget *);
  void move_reading(int direction);
  std::function<std::vector<ContextMenuAction>()> paragraph_actions;
  std::function<void(bool)> tools_changed;
  void set_visible_text(std::optional<std::map<std::string, std::string>>);
  std::function<void(const std::string &)> edit_paragraph;
  std::function<void(bool)> editing_changed;
  std::function<void()> save_document;
  std::function<project::Document(const project::Document &)> commit_document;
  void save_for_project(const std::filesystem::path &);
  std::function<void()> prepare_project_save(const std::filesystem::path &, const project::Document &);
  void finish_project_save();

private:
  friend struct ObjectNativeProbe;
  struct Impl;
  std::unique_ptr<Impl> impl_;
};
} // namespace inde::ui

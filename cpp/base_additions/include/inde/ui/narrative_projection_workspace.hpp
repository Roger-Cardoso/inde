#pragma once
#include <gtkmm.h>
#include <memory>
namespace inde::application {
class ProjectService;
}
namespace inde::ui {
class NarrativeProjectionWorkspace final : public Gtk::Box {
public:
  explicit NarrativeProjectionWorkspace(application::ProjectService &);
  ~NarrativeProjectionWorkspace() override;
  void refresh(const std::string &work, const std::string &plan = "");
  void reset();
  bool can_leave();
  const std::string &work() const;
  sigc::signal<void(const std::string &, const std::string &,
                    const std::string &)>
      open_part;

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};
} // namespace inde::ui

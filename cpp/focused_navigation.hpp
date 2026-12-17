#pragma once
#include <gtkmm.h>
#include <functional>
#include <string>
#include <vector>
namespace inde::ui {
class FocusedNavigation final : public Gtk::Box {
public:
  struct Entry {std::string id,label,detail;bool branch{};};
  FocusedNavigation();
  void reset(const std::string &project,const std::string &origin,bool resume,
             const std::vector<Entry> &instruments);
  bool key(guint,Gdk::ModifierType);
  std::function<void(const std::string &)> activate;
  std::function<void()> dismiss;
private:
  void show(const std::string &);
  std::vector<Entry> entries(const std::string &) const;
  std::string branch_;
  std::vector<Entry> instruments_;
  std::vector<Gtk::Button *> buttons_;
  Gtk::Label location_,heading_,hint_;
  Gtk::Grid choices_;
  Gtk::Button resume_,instruments_button_{"I · Instrumentos desta página"};
  bool can_resume_{};
};
} // namespace inde::ui

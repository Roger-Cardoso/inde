#pragma once
#include "text_popup_actions.hpp"
#include "text_prediction.hpp"
#include <functional>
#include <future>
#include <gtkmm.h>
#include <optional>
namespace inde::ui {
class TextPredictionPopup {
public:
  TextPredictionPopup(Gtk::TextView &, std::shared_ptr<prediction::Engine>);
  ~TextPredictionPopup();
  // Called before querying and accepting. Empty means input is unavailable.
  std::function<std::string()> context;
  std::function<prediction::VocabularyRequest()> vocabulary;
  std::shared_ptr<prediction::VocabularySource> sources;
  // Explicit commands take priority over linguistic predictions and remain
  // available when the user disables predictions. Offsets are paragraph-local.
  std::function<std::optional<TextPopupActions>(const std::string &, int)>
      commands;
  std::function<bool(int, int, const std::string &)> replace;
  bool key(guint, Gdk::ModifierType);
  void dismiss();

private:
  struct Snapshot {
    std::string token;
    int cursor{};
    prediction::Query query;
    prediction::VocabularyRequest vocabulary{};
  };
  Gtk::TextView &view_;
  std::shared_ptr<prediction::Engine> engine_;
  std::unique_ptr<Gtk::Popover> popover_;
  std::unique_ptr<Gtk::Box> rows_;
  std::vector<Gtk::Button *> buttons_;
  std::vector<prediction::Suggestion> suggestions_;
  std::optional<TextPopupActions> actions_;
  std::vector<sigc::connection> connections_;
  sigc::connection debounce_, poll_;
  struct Result {
    std::vector<prediction::Suggestion> suggestions;
    std::string notice;
  };
  std::future<Result> pending_;
  std::string notice_;
  Snapshot requested_, displayed_;
  int selected_{};
  std::uint64_t generation_{}, requested_generation_{};
  void schedule();
  void request();
  void show();
  void accept(int);
  bool valid(const Snapshot &) const;
};
prediction::Options prediction_options();
void show_prediction_settings(Gtk::Window &,
                              const std::shared_ptr<prediction::Engine> &);
} // namespace inde::ui

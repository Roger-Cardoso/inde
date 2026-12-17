#include "text_prediction_popup.hpp"
#include "inde/ui/overlay_dialog.hpp"
#include "inde/ui/ui_preferences.hpp"
#include <algorithm>
#include <thread>
namespace inde::ui {
namespace {
using Member = bool prediction::Options::*;
const std::vector<std::tuple<const char *, const char *, Member>> settings{
    {"enabled", "Mostrar previsões durante a escrita",
     &prediction::Options::enabled},
    {"completion", "Completar palavras", &prediction::Options::completion},
    {"spelling", "Oferecer correções ortográficas",
     &prediction::Options::spelling},
    {"next", "Prever próxima palavra", &prediction::Options::next_word},
    {"expression", "Sugerir expressões curtas",
     &prediction::Options::expression},
    {"contextual", "Considerar até quatro palavras anteriores nas previsões",
     &prediction::Options::contextual},
    {"personal", "Dicionários pessoais habilitados (deste computador)",
     &prediction::Options::personal},
    {"entities", "Nomes e apelidos deste projeto",
     &prediction::Options::entities},
    {"temporal", "Termos do sistema de tempo deste projeto",
     &prediction::Options::temporal},
    {"learning", "Aprender com sugestões aceitas neste projeto",
     &prediction::Options::learning}};
} // namespace
prediction::Options prediction_options() {
  prediction::Options o;
  std::vector<std::string> keys;
  for (auto &[k, l, m] : settings) {
    (void)l;
    (void)m;
    keys.emplace_back(k);
  }
  const auto values = ui_preferences("writing-prediction", keys);
  for (auto &[k, l, m] : settings) {
    (void)l;
    if (auto it = values.find(k); it != values.end())
      o.*m = it->second != "false";
  }
  return o;
}
void show_prediction_settings(
    Gtk::Window &owner, const std::shared_ptr<prediction::Engine> &engine) {
  auto *dialog = new OverlayDialog("Previsões de escrita", owner, true);
  dialog->set_secondary_text(
      "Sugestões offline em português. ↑/↓ escolhem, Tab insere e "
      "Esc dispensa. A escrita só muda quando você aceita. O aprendizado "
      "guarda palavras e combinações aceitas separadamente por projeto, fora "
      "dos "
      "arquivos .inde. Os nomes cadastrados inserem apenas texto. Expressões "
      "são "
      "continuações estatísticas curtas.");
  auto options = prediction_options();
  for (auto &[k, l, m] : settings) {
    auto *check = Gtk::make_managed<Gtk::CheckButton>(l);
    check->set_name(std::string("prediction-option-") + k);
    check->set_active(options.*m);
    check->signal_toggled().connect([check, key = std::string(k)] {
      set_ui_preference("writing-prediction", key,
                        check->get_active() ? "true" : "false");
    });
    dialog->get_content_area()->append(*check);
  }
  auto *status = Gtk::make_managed<Gtk::Label>("Verificando fontes locais…");
  status->set_wrap(true);
  status->set_max_width_chars(65);
  status->set_xalign(0);
  dialog->get_content_area()->append(*status);
  auto task = std::make_shared<std::packaged_task<std::string()>>([engine] {
    try {
      return engine->status();
    } catch (const std::exception &e) {
      return std::string(e.what());
    }
  });
  auto result = std::make_shared<std::future<std::string>>(task->get_future());
  std::thread([task] { (*task)(); }).detach();
  Glib::signal_timeout().connect(
      sigc::track_obj(
          [status, result] {
            if (result->wait_for(std::chrono::seconds(0)) !=
                std::future_status::ready)
              return true;
            status->set_text(result->get());
            return false;
          },
          *status),
      40);
  auto *clear = Gtk::make_managed<Gtk::Button>(
      "Apagar aprendizado de previsões deste computador");
  clear->set_name("prediction-clear-learning");
  clear->signal_clicked().connect([engine, clear] {
    clear->set_sensitive(false);
    clear->set_label("Apagando aprendizado…");
    auto work = std::make_shared<std::packaged_task<std::string()>>([engine] {
      try {
        engine->clear_learning();
        return std::string("Aprendizado apagado");
      } catch (const std::exception &e) {
        return std::string(e.what());
      }
    });
    auto done = std::make_shared<std::future<std::string>>(work->get_future());
    std::thread([work] { (*work)(); }).detach();
    Glib::signal_timeout().connect(
        sigc::track_obj(
            [clear, done] {
              if (done->wait_for(std::chrono::seconds(0)) !=
                  std::future_status::ready)
                return true;
              clear->set_label(done->get());
              clear->set_sensitive(true);
              return false;
            },
            *clear),
        40);
  });
  dialog->get_content_area()->append(*clear);
  dialog->add_button("Fechar", Gtk::ResponseType::CLOSE);
  dialog->present();
}
TextPredictionPopup::TextPredictionPopup(
    Gtk::TextView &view, std::shared_ptr<prediction::Engine> engine)
    : view_(view), engine_(std::move(engine)) {
  connections_.push_back(
      view_.get_buffer()->signal_changed().connect([this] { schedule(); }));
  connections_.push_back(view_.get_buffer()->signal_mark_set().connect(
      [this](const auto &, const auto &) { schedule(); }));
  connections_.push_back(view_.signal_unmap().connect([this] {
    dismiss();
    if (popover_ && popover_->get_parent())
      popover_->unparent();
  }));
  auto focus = Gtk::EventControllerFocus::create();
  view_.add_controller(focus);
  // Focus controllers outlive this object until the TextView is destroyed.
  connections_.push_back(focus->signal_enter().connect([this] { schedule(); }));
  // Keep a disconnectable connection for leave as well.
  connections_.push_back(focus->signal_leave().connect([this] { dismiss(); }));
}
TextPredictionPopup::~TextPredictionPopup() {
  debounce_.disconnect();
  poll_.disconnect();
  for (auto &c : connections_)
    c.disconnect();
  if (popover_) {
    popover_->popdown();
    if (popover_->get_parent())
      popover_->unparent();
  }
}
void TextPredictionPopup::dismiss() {
  ++generation_;
  debounce_.disconnect();
  poll_.disconnect();
  if (popover_)
    popover_->popdown();
  suggestions_.clear();
  actions_.reset();
  buttons_.clear();
}
void TextPredictionPopup::schedule() {
  dismiss();
  if (!view_.has_focus())
    return;
  debounce_ = Glib::signal_timeout().connect(
      [this] {
        request();
        return false;
      },
      220);
}
bool TextPredictionPopup::valid(const Snapshot &s) const {
  const auto buffer = view_.get_buffer();
  return context && !s.token.empty() && context() == s.token &&
         view_.get_mapped() && view_.has_focus() && view_.get_editable() &&
         !buffer->get_has_selection() &&
         buffer->get_iter_at_mark(buffer->get_insert()).get_offset() ==
             s.cursor;
}
void TextPredictionPopup::request() {
  if (!context || !view_.has_focus())
    return;
  const auto options = prediction_options();
  const auto buffer = view_.get_buffer();
  auto cursor = buffer->get_iter_at_mark(buffer->get_insert());
  // Never replace a suffix to the right of the caret or cross a paragraph.
  if (!cursor.is_end() &&
      (g_unichar_isalnum(cursor.get_char()) || cursor.get_char() == '_' ||
       cursor.get_char() == '@' || cursor.get_char() == ':' ||
       cursor.get_char() == '-' || g_unichar_ismark(cursor.get_char())))
    return;
  const auto tail_start = std::max(0, cursor.get_offset() - 512);
  const auto before =
      buffer->get_text(buffer->get_iter_at_offset(tail_start), cursor).raw();
  requested_ = {context(), cursor.get_offset(), prediction::query(before)};
  if (!valid(requested_))
    return;
  if (commands)
    actions_ = commands(before, tail_start);
  if (actions_) {
    displayed_ = requested_;
    show();
    poll_ = Glib::signal_timeout().connect(
        [this] {
          if (!popover_ || !popover_->get_mapped())
            return false;
          if (!valid(displayed_)) {
            schedule();
            return false;
          }
          return true;
        },
        50);
    return;
  }
  if (!options.enabled)
    return;
  if (vocabulary) {
    requested_.vocabulary = vocabulary();
    requested_.query.project_id = requested_.vocabulary.project_id;
  }
  if (!valid(requested_))
    return;
  if (requested_.query.prefix.empty() && requested_.query.context.empty())
    return;
  if (pending_.valid() &&
      pending_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
    debounce_ = Glib::signal_timeout().connect(
        [this] {
          request();
          return false;
        },
        80);
    return;
  }
  if (pending_.valid())
    pending_.get();
  requested_generation_ = generation_;
  auto task = std::make_shared<std::packaged_task<Result()>>(
      [engine = engine_, source = sources, q = requested_.query,
       request = requested_.vocabulary, options]() mutable {
        Result result;
        try {
          std::shared_ptr<const prediction::VocabularySnapshot> snapshot;
          if (source && !request.project_id.empty()) {
            request.personal = options.personal;
            request.entities = options.entities;
            request.temporal = options.temporal;
            try {
              snapshot = source->snapshot(request);
              result.notice = snapshot->notice;
            } catch (const std::exception &) {
              result.notice =
                  "Vocabulário do projeto indisponível; tente novamente.";
            }
          }
          result.suggestions = engine->predict(q, options, snapshot);
        } catch (...) {
          result.notice = "Não foi possível consultar as previsões.";
        }
        return result;
      });
  pending_ = task->get_future();
  std::thread([task] { (*task)(); }).detach();
  poll_ = Glib::signal_timeout().connect(
      [this] {
        // Keep watching only while a result is pending or its popup is open.
        // No idle per-paragraph timer remains after the popup is dismissed.
        if (!pending_.valid()) {
          if (!popover_ || !popover_->get_mapped())
            return false;
          if (!valid(displayed_)) {
            schedule();
            return false;
          }
          return true;
        }
        if (pending_.wait_for(std::chrono::seconds(0)) !=
            std::future_status::ready)
          return true;
        auto result = pending_.get();
        if (requested_generation_ != generation_)
          return false;
        if (!valid(requested_)) {
          schedule();
          return false;
        }
        suggestions_ = std::move(result.suggestions);
        notice_ = std::move(result.notice);
        displayed_ = requested_;
        show();
        return popover_ && popover_->get_mapped();
      },
      50);
}
void TextPredictionPopup::show() {
  if (suggestions_.empty() && !actions_)
    return;
  if (!popover_) {
    rows_ = std::make_unique<Gtk::Box>(Gtk::Orientation::VERTICAL, 2);
    popover_ = std::make_unique<Gtk::Popover>();
    popover_->set_child(*rows_);
    popover_->set_autohide(false);
    popover_->set_has_arrow(false);
    popover_->set_can_focus(false);
  }
  popover_->set_name(actions_ ? "writing-inline-popup"
                              : "writing-prediction-popup");
  while (auto *c = rows_->get_first_child())
    rows_->remove(*c);
  buttons_.clear();
  selected_ = 0;
  auto *help = Gtk::make_managed<Gtk::Label>(
      actions_ ? "↑/↓ escolher · Tab abrir/inserir · Esc fechar"
               : "↑/↓ escolher · Tab inserir · Esc fechar");
  help->add_css_class("dim-label");
  rows_->append(*help);
  if (actions_) {
    auto *title = Gtk::make_managed<Gtk::Label>(actions_->title);
    title->set_xalign(0);
    rows_->append(*title);
    for (std::size_t i = 0; i < actions_->items.size(); ++i) {
      const auto &action = actions_->items[i];
      auto *button = Gtk::make_managed<Gtk::Button>(action.label);
      button->set_name(action.name);
      button->set_tooltip_text(action.detail);
      button->set_focus_on_click(false);
      button->set_can_focus(false);
      button->signal_clicked().connect(
          [this, i] { accept(static_cast<int>(i)); });
      rows_->append(*button);
      buttons_.push_back(button);
    }
    notice_ = actions_->notice;
  } else {
    for (std::size_t i = 0; i < suggestions_.size(); ++i) {
      auto *button = Gtk::make_managed<Gtk::Button>(
          suggestions_[i].text + "  ·  " +
          (suggestions_[i].origin == prediction::Origin::General
               ? prediction::label(suggestions_[i].kind)
               : prediction::origin_label(suggestions_[i].origin)));
      if (!suggestions_[i].detail.empty())
        button->set_tooltip_text(suggestions_[i].detail);
      button->set_name("writing-prediction-" + std::to_string(i));
      button->set_focus_on_click(false);
      button->set_can_focus(false);
      button->signal_clicked().connect(
          [this, i] { accept(static_cast<int>(i)); });
      rows_->append(*button);
      buttons_.push_back(button);
    }
  }
  if (!notice_.empty()) {
    auto *notice = Gtk::make_managed<Gtk::Label>(notice_);
    notice->set_wrap(true);
    notice->set_max_width_chars(45);
    rows_->append(*notice);
  }
  if (!buttons_.empty())
    buttons_.front()->add_css_class("suggested-action");
  // GtkTextView disposes children through its text-anchor API. Parent native
  // popups to the enclosing ordinary box, which owns generic widget children.
  Gtk::Box *host{};
  for (auto *parent = view_.get_parent(); parent; parent = parent->get_parent())
    if ((host = dynamic_cast<Gtk::Box *>(parent)))
      break;
  if (!host)
    return;
  if (popover_->get_parent() != host) {
    if (popover_->get_parent())
      popover_->unparent();
    popover_->set_parent(*host);
  }
  Gdk::Rectangle rect;
  view_.get_iter_location(
      view_.get_buffer()->get_iter_at_mark(view_.get_buffer()->get_insert()),
      rect);
  int x{}, y{};
  view_.buffer_to_window_coords(Gtk::TextWindowType::WIDGET, rect.get_x(),
                                rect.get_y(), x, y);
  const graphene_point_t point{static_cast<float>(x), static_cast<float>(y)};
  graphene_point_t anchor{};
  if (!gtk_widget_compute_point(GTK_WIDGET(view_.gobj()),
                                GTK_WIDGET(host->gobj()), &point, &anchor))
    return;
  rect.set_x(static_cast<int>(anchor.x));
  rect.set_y(static_cast<int>(anchor.y));
  popover_->set_pointing_to(rect);
  popover_->popup();
}
bool TextPredictionPopup::key(guint key, Gdk::ModifierType mods) {
  if ((mods & (Gdk::ModifierType::CONTROL_MASK | Gdk::ModifierType::SHIFT_MASK |
               Gdk::ModifierType::ALT_MASK | Gdk::ModifierType::SUPER_MASK)) !=
      Gdk::ModifierType{})
    return false;
  if (key == GDK_KEY_Escape) {
    const bool visible = popover_ && popover_->get_mapped();
    dismiss();
    return visible;
  }
  if (!popover_ || !popover_->get_mapped() || buttons_.empty())
    return false;
  if (!valid(displayed_)) {
    schedule();
    return key == GDK_KEY_Tab;
  }
  if (key == GDK_KEY_Tab) {
    accept(selected_);
    return true;
  }
  if (key != GDK_KEY_Down && key != GDK_KEY_Up)
    return false;
  buttons_[static_cast<std::size_t>(selected_)]->remove_css_class(
      "suggested-action");
  const int count = static_cast<int>(buttons_.size());
  selected_ = (selected_ + (key == GDK_KEY_Down ? 1 : count - 1)) % count;
  buttons_[static_cast<std::size_t>(selected_)]->add_css_class(
      "suggested-action");
  return true;
}
void TextPredictionPopup::accept(int index) {
  if (index < 0 || static_cast<std::size_t>(index) >= buttons_.size() ||
      !popover_ || !popover_->get_mapped() || !valid(displayed_)) {
    schedule();
    return;
  }
  if (actions_) {
    auto activate =
        actions_->items.at(static_cast<std::size_t>(index)).activate;
    dismiss();
    // Commands may open a modal or rebuild the paragraph. Leave the clicked
    // button's GTK emission before entering the existing command flow.
    if (activate)
      Glib::signal_idle().connect_once(std::move(activate));
    return;
  }
  if (!replace || !prediction_options().enabled) {
    dismiss();
    return;
  }
  const auto enabled = prediction_options();
  const auto origin = suggestions_[static_cast<std::size_t>(index)].origin;
  if ((origin == prediction::Origin::Personal && !enabled.personal) ||
      ((origin == prediction::Origin::Entity ||
        origin == prediction::Origin::Alias) &&
       !enabled.entities) ||
      (origin == prediction::Origin::Temporal && !enabled.temporal)) {
    dismiss();
    return;
  }
  const auto q = displayed_.query;
  const auto suggestion = suggestions_.at(static_cast<std::size_t>(index));
  const int cursor = displayed_.cursor;
  dismiss();
  // Avoid removing managed popup buttons or paragraph views in a clicked
  // handler.
  const bool applied =
      replace(cursor - static_cast<int>(suggestion.replace_chars
                                            ? suggestion.replace_chars
                                            : q.replace_chars),
              cursor, suggestion.text);
  if (applied && suggestion.origin == prediction::Origin::General &&
      prediction_options().learning)
    std::thread([engine = engine_, q, suggestion] {
      try {
        engine->accept(q, suggestion);
      } catch (...) {
      }
    }).detach();
}
} // namespace inde::ui

#include "inde/ui/overlay_dialog.hpp"
#include "ui/contextual_planning_page.hpp"
#include <algorithm>
#include <memory>
namespace inde::ui {
namespace {
class ReadingOrder final : public Gtk::Box {
public:
  explicit ReadingOrder(application::ContextualSnapshot s)
      : Gtk::Box(Gtk::Orientation::VERTICAL, 8), snapshot(std::move(s)) {
    for (const auto &p : snapshot.participations)
      ordered.push_back(p.id);
    chooser.set_name("reading-order-item");
    chooser.set_hexpand(true);
    rank.set_name("reading-order-position");
    rank.set_width_chars(6);
    rank.set_tooltip_text("Posição de leitura do trecho selecionado");
    rank.set_range(1, std::max(1.0, static_cast<double>(ordered.size())));
    rank.set_increments(1, 5);
    rank.set_digits(0);
    controls.append(chooser);
    controls.append(rank);
    controls.append(apply);
    append(controls);
    apply.set_name("reading-order-apply");
    preview.set_editable(false);
    preview.set_cursor_visible(false);
    preview.set_wrap_mode(Gtk::WrapMode::WORD_CHAR);
    scroll.set_policy(Gtk::PolicyType::AUTOMATIC, Gtk::PolicyType::AUTOMATIC);
    scroll.set_min_content_height(240);
    scroll.set_min_content_width(420);
    scroll.set_child(preview);
    append(scroll);
    chooser.signal_changed().connect([this] {
      if (!loading)
        rank.set_value(chooser.get_active_row_number() + 1);
    });
    apply.signal_clicked().connect([this] {
      const auto from = chooser.get_active_row_number();
      if (from < 0)
        return;
      const auto id = ordered.at(static_cast<std::size_t>(from));
      ordered.erase(ordered.begin() + from);
      ordered.insert(ordered.begin() + rank.get_value_as_int() - 1, id);
      render(id);
    });
    render(ordered.empty() ? "" : ordered.front());
  }
  application::ContextualSnapshot snapshot;
  std::vector<std::string> ordered;

private:
  void render(const std::string &selected) {
    loading = true;
    chooser.remove_all();
    std::string body;
    for (std::size_t i = 0; i < ordered.size(); ++i) {
      const auto &id = ordered[i];
      const auto p = std::find_if(snapshot.participations.begin(),
                                  snapshot.participations.end(),
                                  [&](const auto &p) { return p.id == id; });
      const auto title =
          Glib::ustring(p->title.empty() ? p->description : p->title)
              .substr(0, 150)
              .raw();
      const auto text = std::to_string(i + 1) + " · " + title;
      chooser.append(id, text);
      body += text + "\n";
    }
    chooser.set_active_id(selected);
    rank.set_value(chooser.get_active_row_number() + 1);
    preview.get_buffer()->set_text(body);
    loading = false;
  }
  bool loading{};
  Gtk::Box controls{Gtk::Orientation::HORIZONTAL, 6};
  Gtk::ComboBoxText chooser;
  Gtk::SpinButton rank;
  Gtk::Button apply{"Aplicar posição"};
  Gtk::TextView preview;
  Gtk::ScrolledWindow scroll;
};
} // namespace
void ContextualPlanningPage::reading_order(bool interior) {
  auto *owner = dynamic_cast<Gtk::Window *>(get_root());
  if (!owner || snapshot_.plan_id.empty())
    return;
  try {
    auto expected = snapshot_;
    if (interior) {
      const auto plan = selected().contents_plan_id;
      if (plan.empty())
        throw std::runtime_error("O trecho ainda não tem filhos diretos.");
      expected = service_.snapshot(plan);
    }
    if (expected.participations.size() < 2) {
      status_.emit("A ordem está definida: esta composição tem menos de dois "
                   "filhos diretos.");
      return;
    }
    auto *dialog = new OverlayDialog(interior ? "Ordem dos filhos diretos"
                                              : "Ordem de leitura",
                                     *owner, true);
    dialog->set_secondary_text(
        expected.title +
        " · Escolha um trecho, indique sua posição e aplique "
        "à prévia. Salvar confirma a ordem local de leitura; "
        "não declara sucessão no tempo nem move os blocos. Um interior "
        "compartilhado usa esta ordem em todos os seus pais.");
    auto *editor = Gtk::make_managed<ReadingOrder>(expected);
    dialog->get_content_area()->append(*editor);
    auto *error = Gtk::make_managed<Gtk::Label>();
    error->set_wrap(true);
    dialog->get_content_area()->append(*error);
    dialog->add_button("Cancelar", Gtk::ResponseType::CANCEL);
    dialog->add_button("Salvar ordem de leitura", Gtk::ResponseType::ACCEPT);
    dialog->signal_response().connect(sigc::track_obj(
        [this, dialog, editor, error](int response) {
          if (response != Gtk::ResponseType::ACCEPT)
            return;
          try {
            service_.sequence_selection(editor->snapshot, editor->ordered, true,
                                        false);
            refresh(work_id_);
            status_.emit("Ordem de leitura salva. Os percursos dos pais usam "
                         "os filhos diretos nesta ordem.");
          } catch (const std::exception &e) {
            error->set_text(e.what());
            dialog->keep_open_on_response();
          }
        },
        *this));
    dialog->present();
  } catch (const std::exception &e) {
    status_.emit(e.what());
  }
}
} // namespace inde::ui

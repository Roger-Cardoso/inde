#include "attribute_growth_ui.hpp"

#include "attribute_growth.hpp"
#include "attribute_growth_plot.hpp"
#include "attribute_growth_store.hpp"
#include "inde/application/project_service.hpp"
#include "inde/ui/accessibility.hpp"
#include "inde/ui/overlay_dialog.hpp"
#include <algorithm>
#include <array>
#include <iomanip>
#include <locale>
#include <sstream>
#include <utility>

namespace inde::ui {
namespace {
using namespace attribute_growth;

void spin(Gtk::SpinButton &input, double min, double max, double value, double step,
          unsigned digits = 0) {
  input.set_range(min, max);
  input.set_digits(digits);
  input.set_increments(step, step * 10);
  input.set_value(value);
  input.set_width_chars(9);
}

std::string number(double value) {
  std::ostringstream stream;
  stream.imbue(std::locale::classic());
  stream << std::fixed << std::setprecision(2) << value;
  auto text = stream.str();
  std::ranges::replace(text, '.', ',');
  return text;
}

class GrowthPanel final : public Gtk::Box {
public:
  GrowthPanel(Gtk::Window &owner, application::ProjectService &project,const std::string &entity)
      : Gtk::Box(Gtk::Orientation::VERTICAL, 10), owner_(owner), project_(project) {
    if (const auto *current = project_.current()) {
      project_path_ = current->path();
      project_id_ = current->manifest().project_id;
      context_entity_=entity;
      if (!entity.empty()) seed_=attribute_growth::for_entity(project_path_,entity);
    }
    fields_.set_spacing(8);
    const Parameters defaults;
    spin(hours_, 1, 200000, defaults.hours, 1);
    spin(load_, 0, 168, defaults.weekly_hours, 0.1, 1);
    spin(initial_, 0, 1e9, defaults.initial, 1, 2);
    spin(maximum_, 0, 1e9, defaults.maximum, 1, 2);
    spin(inclination_, 0, 100, defaults.inclination, 0.0001, 4);
    spin(intensity_, 0, 100, defaults.intensity, 0.01, 2);
    spin(talent_, -1, 100, defaults.talent, 0.01, 2);
    spin(proficiency_, 0, 100, defaults.proficiency, 0.01, 2);
    hours_.set_name("growth-hours");load_.set_name("growth-load");
    const std::array inputs{
        std::pair{"Horizonte (h)", &hours_}, std::pair{"Carga semanal (h)", &load_},
        std::pair{"Atributo inicial", &initial_}, std::pair{"Limite do atributo", &maximum_},
        std::pair{"Inclinação", &inclination_}, std::pair{"Intensidade", &intensity_},
        std::pair{"Talento", &talent_}, std::pair{"Proficiência", &proficiency_}};
    for (const auto &[label, input] : inputs) {
      append_labeled_form_field(fields_, label, *input);
      input->signal_value_changed().connect([this] { if (!binding_) calculate(); });
    }

    add_.signal_clicked().connect([this] {
      const auto hour = next_regime_hour();
      if (!hour)
        return;
      auto &regime = add_regime({hour, 5, 0.01});
      calculate();
      regime.hour.grab_focus();
    });
    regimes_page_.append(add_);
    regimes_scroll_.set_policy(Gtk::PolicyType::NEVER, Gtk::PolicyType::AUTOMATIC);
    regimes_scroll_.set_child(regimes_);
    regimes_scroll_.set_vexpand(true);
    regimes_page_.append(regimes_scroll_);

    field_scroll_.set_policy(Gtk::PolicyType::NEVER, Gtk::PolicyType::AUTOMATIC);
    field_scroll_.set_child(fields_);
    field_scroll_.set_vexpand(true);
    setup_.append_page(field_scroll_, "Parâmetros");
    setup_.append_page(regimes_page_, "Regimes");
    if (!project_path_.empty())
      setup_scenarios();
    setup_.set_size_request(208, 340);

    chart_.set_content_height(184);
    chart_.set_content_width(230);
    chart_.set_hexpand(true);
    set_accessible_label(chart_, "Curva de evolução do atributo");
    chart_.set_draw_func(sigc::mem_fun(*this, &GrowthPanel::draw));
    results_.append(chart_);
    spin(target_, 0, 1e9, 250, 1, 2);
    spin(query_hour_, 0, 200000, 500, 1);
    append_labeled_form_field(results_, "Atributo procurado", target_);
    results_.append(reach_);
    append_labeled_form_field(results_, "Hora consultada", query_hour_);
    results_.append(at_hour_);
    for (auto *label : {&reach_, &at_hour_, &status_}) {
      label->set_xalign(0);
      label->set_wrap(true);
    }
    for (auto *input : {&target_, &query_hour_})
      input->signal_value_changed().connect([this] { changed(); summarize(); });
    work_.append(setup_);
    work_.append(results_);
    results_.set_hexpand(true);
    append(work_);
    append(status_);
    export_.set_halign(Gtk::Align::END);
    export_.set_name("attribute-growth-export");
    export_.signal_clicked().connect(sigc::mem_fun(*this, &GrowthPanel::export_csv));
    append(export_);
    if (!project_path_.empty()) {
      read_scenarios({});
      load_scenario(!context_entity_.empty() && !saved_.empty()?saved_.front():seed_);
      if (!context_entity_.empty()) setup_.set_current_page(2);
    }
    binding_ = true;
    calculate();
    binding_ = false;
  }

  ~GrowthPanel() override {
    // The overlay has already detached this panel from the window. GTK 4.14
    // retains the notebook's child-focus flag and can try to focus a page as
    // it removes the current one during disposal, despite having no root.
    // Clear that state and detach pages while all C++ controls are still alive.
    gtk_widget_set_focus_child(GTK_WIDGET(setup_.gobj()), nullptr);
    while (setup_.get_n_pages() > 0)
      setup_.remove_page(-1);
  }

  bool has_draft() const { return dirty_; }
  void announce(const std::string &message) { status_.set_text(message); }

private:
  struct Row : Gtk::Box {
    explicit Row(int when) : Gtk::Box(Gtk::Orientation::VERTICAL, 4) {
      spin(hour, 1, 200000, when, 1);
      spin(load, 0, 168, 5, 0.1, 1);
      spin(disuse, 0, 1e9, 0.01, 0.001, 3);
      append_labeled_form_field(*this, "Hora da mudança", hour);
      append_labeled_form_field(*this, "Carga semanal (h)", load);
      append_labeled_form_field(*this, "Perda por desuso", disuse);
      append(remove);
      append(divider);
    }
    Gtk::SpinButton hour, load, disuse;
    Gtk::Button remove{"Retirar regime"};
    Gtk::Separator divider;
  };

  Row &add_regime(const Regime &data) {
    auto *regime = Gtk::make_managed<Row>(data.hour);
    regime->load.set_value(data.weekly_hours);
    regime->disuse.set_value(data.disuse);
    rows_.push_back(regime);
    regimes_.append(*regime);
    for (auto *input : {&regime->hour, &regime->load, &regime->disuse})
      input->signal_value_changed().connect(sigc::mem_fun(*this, &GrowthPanel::calculate));
    regime->remove.signal_clicked().connect([this, regime] {
      std::erase(rows_, regime);
      regimes_.remove(*regime);
      calculate();
    });
    return *regime;
  }

  void setup_scenarios() {
    const auto add_field = [this](const std::string &label, Gtk::Widget &widget) {
      append_labeled_form_field(scenario_fields_, label, widget);
    };
    set_accessible_label(picker_, "Cenário do Projeto");
    picker_.set_name("growth-scenario-picker");
    title_.set_name("growth-title");attribute_.set_name("growth-attribute");
    activity_.set_name("growth-activity");character_.set_name("growth-character");
    activity_entity_.set_name("growth-activity-entity");
    context_.set_wrap(true);context_.set_xalign(0);
    context_.set_text("Cenários relacionados a "+(seed_.character_name.empty()?seed_.activity_entity_name:seed_.character_name));
    context_.set_visible(!context_entity_.empty());append(context_);
    all_.set_visible(!context_entity_.empty());append(all_);
    all_.signal_toggled().connect([this] {
      if (binding_) return;
      if (dirty_) {
        binding_=true;all_.set_active(!all_.get_active());binding_=false;
        announce("Salve ou descarte o rascunho para mudar a lista de cenários.");return;
      }
      const auto id=scenario_.id;read_scenarios(id);
      const auto found=std::ranges::find(saved_,id,&Scenario::id);
      load_scenario(found!=saved_.end()?*found:(!saved_.empty()?saved_.front():seed_));
    });
    picker_.set_hexpand(true);
    scenario_actions_.append(picker_);
    scenario_actions_.append(save_);
    scenario_actions_.append(discard_);
    append(scenario_actions_);
    scenario_scroll_.set_policy(Gtk::PolicyType::NEVER, Gtk::PolicyType::AUTOMATIC);
    scenario_scroll_.set_child(scenario_fields_);
    setup_.append_page(scenario_scroll_, "Cenário");
    setup_.get_tab_label(scenario_scroll_)->set_name("growth-tab-scenario");
    setup_.get_tab_label(field_scroll_)->set_name("growth-tab-parameters");
    add_field("Nome do cenário", title_);
    add_field("Atributo acompanhado", attribute_);
    add_field("Personagem", character_);
    const auto external_fields=[](Gtk::Box &box,Gtk::Entry &name,Gtk::Entry &source,
                                  const char *label,const char *prefix) {
      name.set_name(std::string(prefix)+"-name");source.set_name(std::string(prefix)+"-source");
      append_labeled_form_field(box,label,name);
      append_labeled_form_field(box,"Origem ou referência (opcional)",source);
    };
    external_fields(external_character_box_,external_character_name_,external_character_source_,"Nome do personagem externo","growth-external-character");
    scenario_fields_.append(external_character_box_);
    add_field("Atividade ou contexto", activity_);
    add_field("Entidade ligada à atividade", activity_entity_);
    external_fields(external_activity_box_,external_activity_name_,external_activity_source_,"Nome da entidade externa","growth-external-activity");
    scenario_fields_.append(external_activity_box_);
    links_.set_wrap(true);links_.set_xalign(0);links_.set_max_width_chars(32);
    scenario_fields_.append(links_);
    for (auto *entry : {&title_, &attribute_, &activity_,&external_character_name_,
        &external_character_source_,&external_activity_name_,&external_activity_source_}) {
      entry->set_width_chars(12);
      entry->set_max_length(250);
      entry->signal_changed().connect([this] { changed(); });
    }
    for (auto *combo : {&character_, &activity_entity_})
      combo->signal_changed().connect([this] { changed();refresh_external_fields(); });
    picker_.signal_changed().connect([this] {
      if (binding_ || picker_.get_active_row_number() < 0) return;
      if (dirty_) {
        announce("Salve ou descarte o rascunho para trocar de cenário.");
        binding_ = true;
        if (scenario_.id.empty()) picker_.set_active(0);
        else picker_.set_active_id(scenario_.id);
        binding_ = false;
        return;
      }
      const auto id = picker_.get_active_id();
      const auto found = std::ranges::find(saved_, id.raw(), &Scenario::id);
      load_scenario(found == saved_.end() ? seed_ : *found);
    });
    save_.signal_clicked().connect([this] {
      try {
        const auto *current = project_.current();
        if (!current || current->path() != project_path_ || current->manifest().project_id != project_id_)
          throw std::runtime_error("O Projeto mudou. Reabra a dinâmica de atributo.");
        auto data = scenario_;
        data.title = title_.get_text();
        data.attribute = attribute_.get_text();
        data.activity = activity_.get_text();
        data.character = character_.get_active_id();
        data.activity_entity = activity_entity_.get_active_id();
        const auto external=[](std::string &id,Gtk::Entry &name,Gtk::Entry &source) {
          if (id!="external") return ExternalReference{};
          if (name.get_text().empty()) throw std::runtime_error("Preencha o nome da referência externa.");
          id.clear();return ExternalReference{name.get_text(),source.get_text()};
        };
        data.external_character=external(data.character,external_character_name_,external_character_source_);
        data.external_activity=external(data.activity_entity,external_activity_name_,external_activity_source_);
        data.parameters = parameters();
        data.regimes = active_regimes();
        data.target = target_.get_value();
        data.query_hour = query_hour_.get_value_as_int();
        const auto stored = attribute_growth::save(project_path_, std::move(data));
        if (!context_entity_.empty() && !attribute_growth::related_to(stored,context_entity_)) {
          binding_=true;all_.set_active(true);binding_=false;
        }
        read_scenarios(stored.id);
        load_scenario(stored);
        announce("Cenário salvo no Projeto.");
      } catch (const std::exception &error) {
        announce(error.what());
      }
    });
    discard_.signal_clicked().connect([this] { load_scenario(scenario_); });
  }

  static Glib::ustring short_label(const std::string &value) {
    const Glib::ustring text(value);
    return text.size() > 24 ? text.substr(0, 23) + "…" : text;
  }

  void read_scenarios(const std::string &selected) {
    if (!context_entity_.empty())
      context_.set_text((all_.get_active()?"Todos os cenários do Projeto · aberto a partir de ":"Cenários relacionados a ")+
        (seed_.character_name.empty()?seed_.activity_entity_name:seed_.character_name));
    saved_ = attribute_growth::list(project_path_);
    if (!context_entity_.empty() && !all_.get_active())
      std::erase_if(saved_,[this](const auto &s){return !attribute_growth::related_to(s,context_entity_);});
    binding_ = true;
    picker_.remove_all();
    picker_.append("", "Novo cenário");
    for (const auto &record : saved_) picker_.append(record.id, short_label(record.title));
    if (selected.empty()) picker_.set_active(0);
    else if (!picker_.set_active_id(selected)) picker_.set_active(0);
    binding_ = false;
  }

  void load_scenario(const Scenario &data) {
    binding_ = true;
    scenario_ = data;
    title_.set_text(data.title);
    attribute_.set_text(data.attribute);
    activity_.set_text(data.activity);
    character_.remove_all();
    activity_entity_.remove_all();
    character_.append("", "Sem personagem");
    activity_entity_.append("", "Sem entidade");
    character_.append("external","Personagem externo…");
    activity_entity_.append("external","Entidade externa…");
    external_character_name_.set_text(data.external_character.name);
    external_character_source_.set_text(data.external_character.source);
    external_activity_name_.set_text(data.external_activity.name);
    external_activity_source_.set_text(data.external_activity.source);
    std::string character_type;
    for (const auto &type : project_.narrative().entity_types())
      if (type.key == "character") character_type = type.id;
    persistence::EntityQuery query;
    query.limit = 200;
    for (;;) {
      const auto entities = project_.narrative().entities(query);
      for (const auto &entity : entities) {
        if (entity.entity_type_id == character_type)
          character_.append(entity.id, short_label(entity.name));
        activity_entity_.append(entity.id, short_label(entity.name));
      }
      if (entities.size() < query.limit) break;
      query.offset += entities.size();
    }
    const auto restore_link = [](Gtk::ComboBoxText &input, const std::string &id, const char *label) {
      if (id.empty()) {
        input.set_active(0);
        return;
      }
      if (!input.set_active_id(id)) {
        input.append(id, label);
        input.set_active_id(id);
      }
    };
    restore_link(character_, data.external_character.name.empty()?data.character:"external", "Personagem ausente");
    restore_link(activity_entity_, data.external_activity.name.empty()?data.activity_entity:"external", "Entidade ausente");
    refresh_external_fields();
    auto &p = data.parameters;
    for (const auto &[control, value] : {std::pair{&hours_, static_cast<double>(p.hours)}, {&load_, p.weekly_hours},
        {&initial_, p.initial}, {&maximum_, p.maximum}, {&inclination_, p.inclination}, {&intensity_, p.intensity},
        {&talent_, p.talent}, {&proficiency_, p.proficiency}, {&target_, data.target}, {&query_hour_, static_cast<double>(data.query_hour)}})
      control->set_value(value);
    for (auto *row : rows_) regimes_.remove(*row);
    rows_.clear();
    for (const auto &regime : data.regimes) add_regime(regime);
    dirty_ = false;
    discard_.set_sensitive(false);
    calculate();
    binding_ = false;
  }

  void refresh_external_fields() {
    external_character_box_.set_visible(character_.get_active_id()=="external");
    external_activity_box_.set_visible(activity_entity_.get_active_id()=="external");
    std::string text="Referências externas ficam no cenário, sem exigir cadastro.\n";
    for (const auto &[id,snapshot]:{std::pair{character_.get_active_id().raw(),scenario_.character_name},
        std::pair{activity_entity_.get_active_id().raw(),scenario_.activity_entity_name}}) {
      if (id.empty() || id=="external") continue;
      const auto entity=project_.narrative().entity(id);
      text+=entity?entity->name+" · Projeto\n":snapshot+" · vínculo ausente; escolha outro vínculo ou uma referência externa.\n";
    }
    links_.set_text(text);
  }

  Parameters parameters() {
    return {hours_.get_value_as_int(), load_.get_value(), initial_.get_value(), maximum_.get_value(),
      inclination_.get_value(), intensity_.get_value(), talent_.get_value(), proficiency_.get_value()};
  }

  std::vector<Regime> active_regimes() const {
    std::vector<Regime> regimes;
    for (const auto *row : rows_)
      regimes.push_back({row->hour.get_value_as_int(), row->load.get_value(), row->disuse.get_value()});
    return regimes;
  }

  void changed() {
    if (binding_ || project_path_.empty()) return;
    dirty_ = true;
    discard_.set_sensitive(true);
  }

  int next_regime_hour() const {
    const auto horizon = hours_.get_value_as_int();
    if (rows_.size() >= 128)
      return 0;
    const auto preferred = std::min(horizon, static_cast<int>(rows_.size() + 1) * 100);
    for (int offset = 0; offset < horizon; ++offset) {
      const auto hour = 1 + (preferred - 1 + offset) % horizon;
      if (std::ranges::none_of(rows_, [hour](const Row *row) {
            return row->hour.get_value_as_int() == hour;
          }))
        return hour;
    }
    return 0;
  }

  void calculate() {
    changed();
    try {
      samples_ = simulate(parameters(), active_regimes());
      status_.set_text("");
    } catch (const std::exception &error) {
      samples_.clear();
      status_.set_text(error.what());
    }
    add_.set_sensitive(next_regime_hour() != 0);
    export_.set_sensitive(!samples_.empty());
    save_.set_sensitive(!samples_.empty());
    summarize();
    chart_.queue_draw();
  }

  void summarize() {
    if (samples_.empty()) {
      reach_.set_text("—");
      at_hour_.set_text("—");
      return;
    }
    const auto found = std::ranges::find_if(samples_, [target = target_.get_value()](double v) {
      return v >= target;
    });
    reach_.set_text(found == samples_.end() ? "Meta fora do alcance neste cenário"
        : "Primeiro alcance em " + std::to_string(found - samples_.begin()) + " h");
    const auto hour = static_cast<std::size_t>(query_hour_.get_value_as_int());
    at_hour_.set_text(hour < samples_.size() ? "Atributo " + number(samples_[hour])
                                            : "Hora fora do horizonte");
  }

  void draw(const Cairo::RefPtr<Cairo::Context> &cr, int width, int height) const {
    GdkRGBA foreground{};
    auto *widget = GTK_WIDGET(const_cast<GtkDrawingArea *>(chart_.gobj()));
#if GTK_CHECK_VERSION(4, 10, 0)
    gtk_widget_get_color(widget, &foreground);
#else
    gtk_style_context_get_color(gtk_widget_get_style_context(widget), &foreground);
#endif
    paint_curve(cr, width, height, samples_, {foreground.red, foreground.green, foreground.blue});
  }

  void export_csv() {
    if (chooser_ || samples_.empty())
      return;
    chooser_ = Gtk::FileChooserNative::create("Exportar curva", owner_,
        Gtk::FileChooser::Action::SAVE, "Exportar", "Cancelar");
    chooser_->set_modal(true);
    chooser_->set_current_name("dinamica-de-atributo.csv");
    chooser_->signal_response().connect(sigc::track_object([this](int response) {
      const auto picker = std::exchange(chooser_, {});
      Glib::signal_idle().connect_once(sigc::track_object([this] {
        if (export_.get_mapped() && export_.get_sensitive())
          export_.grab_focus();
      }, *this));
      if (response != Gtk::ResponseType::ACCEPT || samples_.empty())
        return;
      try {
        const auto file = picker->get_file();
        if (!file || !file->is_native())
          throw std::runtime_error("Escolha um destino local.");
        std::ostringstream csv;
        csv.imbue(std::locale::classic());
        csv << "Hora,Atributo\n" << std::setprecision(12);
        for (std::size_t i = 0; i < samples_.size(); ++i)
          csv << i << ',' << samples_[i] << '\n';
        std::string etag;
        file->replace_contents(csv.str(), "", etag, false, Gio::File::CreateFlags::REPLACE_DESTINATION);
        status_.set_text("Curva exportada.");
      } catch (const Glib::Error &error) {
        status_.set_text(error.what());
      } catch (const std::exception &error) {
        status_.set_text(error.what());
      }
    }, *this));
    chooser_->show();
  }

  Gtk::Window &owner_;
  application::ProjectService &project_;
  std::filesystem::path project_path_;
  std::string project_id_;
  Scenario scenario_;
  Scenario seed_;
  std::string context_entity_;
  std::vector<Scenario> saved_;
  bool binding_{}, dirty_{};
  Gtk::Box scenario_actions_{Gtk::Orientation::HORIZONTAL, 6};
  Gtk::Box scenario_fields_{Gtk::Orientation::VERTICAL, 5};
  Gtk::ScrolledWindow scenario_scroll_;
  Gtk::ComboBoxText picker_, character_, activity_entity_;
  Gtk::Entry title_, attribute_, activity_;
  Gtk::Box external_character_box_{Gtk::Orientation::VERTICAL,5},external_activity_box_{Gtk::Orientation::VERTICAL,5};
  Gtk::Entry external_character_name_,external_character_source_,external_activity_name_,external_activity_source_;
  Gtk::Label context_,links_;
  Gtk::CheckButton all_{"Mostrar todos os cenários do Projeto"};
  Gtk::Button save_{"Salvar cenário"}, discard_{"Descartar rascunho"};
  Gtk::Box work_{Gtk::Orientation::HORIZONTAL, 12};
  Gtk::Notebook setup_;
  Gtk::Box fields_{Gtk::Orientation::VERTICAL}, regimes_page_{Gtk::Orientation::VERTICAL, 4},
      regimes_{Gtk::Orientation::VERTICAL, 8}, results_{Gtk::Orientation::VERTICAL, 4};
  Gtk::ScrolledWindow field_scroll_, regimes_scroll_;
  Gtk::SpinButton hours_, load_, initial_, maximum_, inclination_, intensity_, talent_, proficiency_;
  Gtk::SpinButton target_, query_hour_;
  Gtk::DrawingArea chart_;
  Gtk::Label reach_, at_hour_, status_;
  Gtk::Button add_{"Adicionar regime"}, export_{"Exportar CSV…"};
  Glib::RefPtr<Gtk::FileChooserNative> chooser_;
  std::vector<Row *> rows_;
  std::vector<double> samples_;
};
}

void show_attribute_growth(Gtk::Window &owner, application::ProjectService &project,const std::string &entity) {
  auto dialog = std::make_unique<OverlayDialog>("Dinâmica de atributo", owner);
  auto *panel = Gtk::make_managed<GrowthPanel>(owner, project,entity);
  dialog->get_content_area()->append(*panel);
  dialog->add_button("Fechar", Gtk::ResponseType::CLOSE);
  dialog->signal_response().connect(sigc::track_object([panel, current = dialog.get()](int) {
    if (!panel->has_draft()) return;
    panel->announce("Salve ou descarte o rascunho antes de fechar.");
    current->keep_open_on_response();
  }, *panel));
  dialog.release()->show();
}
}

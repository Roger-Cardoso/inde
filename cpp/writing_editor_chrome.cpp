#include "page_layout.hpp"
#include "editor_contrast.hpp"
#include "editor_specialty.hpp"
#include "inde/ui/application_theme.hpp"
#include "inde/ui/writing_workspace.hpp"
#include "object_native_ui.hpp"
#include "text_prediction_popup.hpp"
#include <algorithm>
#include <functional>
#include <tuple>

namespace inde::ui {
namespace {
void move_widget(Gtk::Widget &widget, const std::function<void()> &attach) {
  // Managed buttons have no C++ owner; retain them across the unparent step.
  g_object_ref(widget.gobj());
  if (auto *box = dynamic_cast<Gtk::Box *>(widget.get_parent()))
    box->remove(widget);
  else if (auto *grid = dynamic_cast<Gtk::Grid *>(widget.get_parent()))
    grid->remove(widget);
  else if (auto *scroll =
               dynamic_cast<Gtk::ScrolledWindow *>(widget.get_parent()))
    scroll->unset_child();
  else if (auto *popover = dynamic_cast<Gtk::Popover *>(widget.get_parent()))
    popover->unset_child();
  attach();
  g_object_unref(widget.gobj());
}
Gtk::Box &group(Gtk::Box &host, const std::string &caption) {
  auto *box = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 3);
  box->add_css_class("editor-ribbon-group");
  auto *commands = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 3);
  box->append(*commands);
  auto *label = Gtk::make_managed<Gtk::Label>(caption);
  label->add_css_class("editor-ribbon-caption");
  box->append(*label);
  host.append(*box);
  return *commands;
}
} // namespace
void WritingWorkspace::build_editor_chrome() {
  if (editor_chrome_ready_)
    return;
  editor_page_.set_name("editor-page");
  editor_ribbon_reveal_.set_name("editor-ribbon-revealer");
  editor_ribbon_scroll_.set_name("editor-ribbon-scroll");
  editor_ribbon_.set_name("editor-ribbon");
  editor_native_commands_.set_name("editor-native-commands");
  editor_viewbar_.set_name("editor-viewbar");
  editor_surface_.set_name("editor-surface");
  document_surfaces_.set_name("editor-surfaces");
  editor_page_.set_spacing(0);
  set_margin_start(0);
  set_margin_end(0);
  set_margin_bottom(0);
  specialty_strip_.add_css_class("editor-tabs");
  // One document menu in the tab row. Project actions remain in the window
  // header; existing document callbacks still close this same popover.
  editor_file_menu_.set_label("Arquivo");
  editor_file_menu_.set_name("editor-file-menu");
  document_menu_button_.unset_popover();
  editor_file_menu_.set_popover(document_popover_);
  if (auto *parent =
          dynamic_cast<Gtk::Box *>(document_menu_button_.get_parent()))
    parent->remove(document_menu_button_);
  document_menu_button_.set_visible(false);
  specialty_strip_.prepend(editor_file_menu_);
  move_widget(back_button_, [&] { specialty_strip_.prepend(back_button_); });
  // Retain the existing document actions while removing duplicate entries.
  editor_ribbon_.add_css_class("editor-ribbon");
  editor_ribbon_.set_vexpand(false);
  editor_ribbon_scroll_.set_policy(Gtk::PolicyType::AUTOMATIC,
                                   Gtk::PolicyType::NEVER);
  editor_ribbon_scroll_.set_propagate_natural_height(true);
  editor_ribbon_scroll_.set_child(editor_ribbon_);
  editor_ribbon_reveal_.set_child(editor_ribbon_scroll_);
  editor_ribbon_reveal_.set_transition_type(
      Gtk::RevealerTransitionType::SLIDE_UP);
  editor_ribbon_reveal_.set_transition_duration(0);
  editor_ribbon_reveal_.set_reveal_child(true);
  editor_ribbon_reveal_.set_vexpand(false);
  // Pull real formatting widgets out of their popover, without new callbacks.
  format_popover_.unset_child();
  auto &font = group(editor_format_commands_, "Fonte");
  auto *font_top = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 3);
  auto *font_bottom =
      Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 3);
  font.append(*font_top);
  font.append(*font_bottom);
  for (auto *w : std::vector<Gtk::Widget *>{&font_family_, &font_size_,
                                            &size_down_, &size_up_})
    move_widget(*w, [&] { font_top->append(*w); });
  for (auto *w : std::vector<Gtk::Widget *>{&bold_button_, &italic_button_,
                                            &underline_button_, &strike_button_,
                                            &color_button_})
    move_widget(*w, [&] { font_bottom->append(*w); });
  auto &paragraph = group(editor_format_commands_, "Parágrafo");
  auto *align = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 3);
  paragraph.append(*align);
  for (auto *w : std::vector<Gtk::Widget *>{&align_left_, &align_center_,
                                            &align_right_, &align_justify_})
    move_widget(*w, [&] { align->append(*w); });
  move_widget(clear_format_button_,
              [&] { paragraph.append(clear_format_button_); });
  auto *paragraph_properties =
      Gtk::make_managed<Gtk::Button>("Espaçamento e recuos…");
  paragraph_properties->set_name("editor-paragraph-properties");
  paragraph_properties->signal_clicked().connect([this] {
    if (object_editor_)
      object_editor_->open_paragraph_design();
  });
  paragraph.append(*paragraph_properties);
  auto &layout = group(editor_format_commands_, "Página e guias");
  for (const auto &[name, caption, kind] :
       std::vector<std::tuple<std::string, std::string, int>>{
           {"editor-ruler-properties", "Réguas e guias…", 0},
           {"editor-paper-prepare", "Impressão…", 1},
           {"editor-html-prepare", "Exportação HTML…", 2}}) {
    auto *b = Gtk::make_managed<Gtk::Button>(caption);
    b->set_name(name);
    b->signal_clicked().connect([this, kind] {
      if (object_editor_) {
        if (kind == 0)
          object_editor_->open_design_guides();
        else
          object_editor_->open_output(kind == 2);
      }
    });
    layout.append(*b);
  }
  auto &styles = group(editor_format_commands_, "Estilos");
  move_widget(paragraph_style_, [&] { styles.append(paragraph_style_); });
  format_popover_.set_child(formatting_toolbar_);
  format_menu_button_.set_label("Mais estilos…");
  move_widget(format_menu_button_, [&] { styles.append(format_menu_button_); });
  auto &edit = group(editor_format_commands_, "Edição");
  auto *edit_grid = Gtk::make_managed<Gtk::Grid>();
  edit_grid->set_column_spacing(4);
  edit_grid->set_row_spacing(3);
  edit.append(*edit_grid);
  move_widget(clipboard_button_,
              [&] { edit_grid->attach(clipboard_button_, 0, 0); });
  move_widget(cut_button_, [&] { edit_grid->attach(cut_button_, 0, 1); });
  for (auto replace : {false, true}) {
    auto *b =
        Gtk::make_managed<Gtk::Button>(replace ? "Substituir" : "Localizar");
    b->set_name(replace ? "editor-replace" : "editor-find");
    b->set_focus_on_click(false);
    b->signal_clicked().connect([this, replace] { open_find(replace); });
    edit_grid->attach(*b, 1, replace ? 1 : 0);
  }
  prediction_settings_button_.set_name("editor-prediction-settings");
  prediction_settings_button_.set_focus_on_click(false);
  prediction_settings_button_.signal_clicked().connect([this] {
    if (auto *owner = owner_window())
      show_prediction_settings(*owner, prediction_engine_);
  });
  edit.append(prediction_settings_button_);
  semantic_button_.set_name("editor-semantic-inspector");
  semantic_mark_button_.set_name("editor-semantic-mark");
  semantic_lens_button_.set_name("editor-semantic-lens");
  repeated_button_.set_name("editor-linguistic-repeated");
  long_paragraphs_button_.set_name("editor-linguistic-paragraphs");
  anchors_button_.set_name("editor-linked-anchors");
  entities_button_.set_name("editor-linked-entities");
  editor_ribbon_.append(editor_format_commands_);
  // All specialty callbacks survive. Keep otherwise hidden commands parented.
  for (const auto &[w, id] : specialized_controls_) {
    (void)id;
    if (std::find(editor_classic_buttons_.begin(),
                  editor_classic_buttons_.end(),
                  w) == editor_classic_buttons_.end())
      editor_classic_buttons_.push_back(w);
  }
  context_menu_scroll_.unset_child();
  for (auto *w : editor_classic_buttons_)
    move_widget(*w, [&] { contextual_toolbar_.append(*w); });
  contextual_toolbar_.set_visible(false);
  editor_context_commands_.add_css_class("editor-ribbon-group");
  editor_context_commands_.append(editor_context_grid_);
  editor_context_grid_.set_row_spacing(3);
  editor_context_grid_.set_column_spacing(4);
  editor_context_caption_.add_css_class("editor-ribbon-caption");
  editor_context_commands_.append(editor_context_caption_);
  editor_ribbon_.append(editor_context_commands_);
  editor_ribbon_.append(editor_native_commands_);
  // Reorder the existing identity toolbar below the ribbon, as the view bar.
  auto *tab_scroll =
      dynamic_cast<Gtk::ScrolledWindow *>(specialty_strip_.get_parent());
  for (auto *parent = specialty_strip_.get_parent(); parent && !tab_scroll;
       parent = parent->get_parent())
    tab_scroll = dynamic_cast<Gtk::ScrolledWindow *>(parent);
  editor_tabs_scroll_ = tab_scroll;
  if (!tab_scroll)
    throw std::runtime_error("A faixa de especialidades não está disponível.");
  editor_page_.insert_child_after(editor_ribbon_reveal_, *tab_scroll);
  editor_page_.remove(editor_toolbar_);
  editor_viewbar_.add_css_class("editor-viewbar");
  editor_page_.insert_child_after(editor_viewbar_, editor_ribbon_reveal_);
  editor_viewbar_.append(editor_toolbar_);
  editor_toolbar_.set_hexpand(true);
  move_widget(undo_button_, [&] { editor_toolbar_.append(undo_button_); });
  move_widget(redo_button_, [&] { editor_toolbar_.append(redo_button_); });
  editor_viewbar_.set_visible(!focus_mode_);
  specialization_bar_.set_visible(false);
  specialization_hint_.set_visible(false);
  narrative_bar_.set_visible(false);
  for (auto *w : std::vector<Gtk::Widget *>{
           &visibility_button_, &show_all_button_, &pending_edit_button_})
    move_widget(*w, [&] { editor_viewbar_.append(*w); });
  editor_toolbar_.prepend(editor_navigation_button_);
  editor_navigation_button_.set_name("editor-navigation-toggle");
  editor_navigation_button_.set_focus_on_click(false);
  editor_navigation_button_.signal_clicked().connect([this] {
    editor_navigation_visible_ = !editor_navigation_visible_;
    if (object_editor_)
      object_editor_->show_navigation(editor_navigation_visible_);
  });
  editor_properties_button_.set_name("native-tools");
  editor_properties_button_.set_focus_on_click(false);
  editor_properties_button_.signal_clicked().connect(
      [this] { toggle_tools(); });
  editor_viewbar_.append(editor_properties_button_);
  editor_clean_reading_.set_name("editor-clean-reading");
  editor_clean_reading_.set_focus_on_click(false);
  editor_clean_reading_.set_tooltip_text(
      "Ocultar cabeçalhos, limites de seção e pontos de reordenação sem "
      "alterar o documento");
  editor_clean_reading_.signal_toggled().connect([this] {
    if (object_editor_)
      object_editor_->show_document_structure(
          !editor_clean_reading_.get_active());
    refresh_narrative_sections();
  });
  editor_viewbar_.append(editor_clean_reading_);
  editor_insert_menu_.set_label("Inserir");
  editor_insert_menu_.set_name("editor-insert");
  editor_insert_menu_.set_popover(editor_insert_popover_);
  editor_viewbar_.append(editor_insert_menu_);
  auto *inserts = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 4);
  for (const auto &[id, name] :
       std::vector<std::pair<std::string, std::string>>{
           {"image", "Imagem…"},
           {"table", "Tabela…"},
           {"formula", "Fórmula ou cartão…"},
           {"equation", "Equação…"}}) {
    auto *b = Gtk::make_managed<Gtk::Button>(name);
    b->set_name("editor-insert-" + id);
    b->signal_clicked().connect([this, id] {
      editor_insert_popover_.popdown();
      if (object_editor_)
        object_editor_->insert_object(id);
    });
    inserts->append(*b);
  }
  editor_insert_popover_.set_child(*inserts);
  editor_ribbon_button_.set_name("editor-ribbon-toggle");
  editor_ribbon_button_.set_tooltip_text(
      "Mostrar ou recolher os instrumentos da especialidade");
  editor_ribbon_button_.set_focus_on_click(false);
  editor_ribbon_button_.signal_clicked().connect([this] {
    editor_ribbon_compact_ = !editor_ribbon_compact_;
    refresh_editor_chrome();
  });
  editor_viewbar_.append(editor_ribbon_button_);
  layout::wrap_toolbar(editor_viewbar_,"native-editor-view-tools");
  // These operations have dedicated controls in Text, Structure or the
  // owning window. Keep their widgets alive for existing callbacks, hidden.
  const std::vector<std::string> duplicates{
      "Parágrafos do documento…",
      "Mover bloco acima na leitura",
      "Mover bloco abaixo na leitura",
      "Criar alternativa do trecho",
      "Folhas e alternativas…",
      "Experimentar leitura sem os blocos escolhidos",
      "Visibilidade e lentes…"};
  for (auto *child = document_menu_.get_first_child(); child;
       child = child->get_next_sibling()) {
    auto *button = dynamic_cast<Gtk::Button *>(child);
    if (child == &save_button_ ||
        (button && std::find(duplicates.begin(), duplicates.end(),
                             button->get_label().raw()) != duplicates.end()))
      child->set_visible(false);
    if (button && button->get_label() == "Exportar Documento…")
      button->set_name("editor-document-export");
  }
  placement_.set_name("editor-document-placement");
  open_placement_button_.set_name("editor-open-placement");
  organization_button_.set_name("editor-document-organization");
  organization_button_.set_label("Organização do documento…");
  recovery_editor_button_.set_name("editor-document-recovery");
  delete_button_.set_name("editor-document-delete");
  document_popover_.unset_child();
  move_widget(document_menu_,
              [&] { editor_file_commands_.append(document_menu_); });
  auto *document_scroll = Gtk::make_managed<Gtk::ScrolledWindow>();
  document_scroll->set_policy(Gtk::PolicyType::NEVER,
                              Gtk::PolicyType::AUTOMATIC);
  document_scroll->set_min_content_width(320);
  document_scroll->set_max_content_height(380);
  document_scroll->set_propagate_natural_height(true);
  document_scroll->set_child(editor_file_commands_);
  document_popover_.set_child(*document_scroll);
  format_menu_button_.set_visible(false);
  context_menu_button_.set_visible(false);
  document_menu_button_.set_name("editor-document-menu");
  back_button_.set_label("Biblioteca");
  undo_button_.set_focus_on_click(false);
  redo_button_.set_focus_on_click(false);
  editor_theme_changed_ =
      signal_application_theme_changed().connect(sigc::track_obj(
          [this] {
            for (auto &v : value_tags_)
              if (v.style == project::DocumentTextStyle::Foreground)
                v.tag->property_foreground_rgba() = readable_ink(
                    Gdk::RGBA(v.value),
                    Gdk::RGBA(application_theme_is_dark() ? "#1a2028"
                                                          : "#ffffff"));
            if (narrative_highlight_) {
              narrative_highlight_->property_background() =
                  application_theme_is_dark() ? "#58421d" : "#FFE2A6";
              narrative_highlight_->property_foreground() =
                  application_theme_is_dark() ? "#fff0c2" : "#382600";
            }
            if (object_editor_)
              object_editor_->refresh_text_views();
          },
          *this));
  editor_chrome_ready_ = true;
  refresh_editor_chrome();
}
void WritingWorkspace::refresh_editor_chrome() {
  if (object_editor_)
    object_editor_->preserve_viewport();
  if (!editor_chrome_ready_)
    return;
  format_menu_button_.set_visible(editor_specialization_ == "text" &&
                                  !focus_mode_);
  context_menu_button_.set_visible(false);
  editor_viewbar_.set_visible(!focus_mode_);
  specialization_bar_.set_visible(false);
  narrative_bar_.set_visible(false);
  editor_ribbon_reveal_.set_visible(!editor_ribbon_compact_ && !focus_mode_);
  editor_ribbon_reveal_.set_reveal_child(!editor_ribbon_compact_ &&
                                         !focus_mode_);
  if (editor_tabs_scroll_)
    editor_tabs_scroll_->set_visible(!focus_mode_);
  editor_ribbon_button_.set_label(editor_ribbon_compact_ ? "⌄" : "⌃");
  editor_ribbon_button_.set_visible(!focus_mode_);
  editor_format_commands_.set_visible(editor_specialization_ == "text");
  int count = 0;
  for (auto *w : editor_classic_buttons_) {
    const auto found =
        std::find_if(specialized_controls_.begin(), specialized_controls_.end(),
                     [&](const auto &item) { return item.first == w; });
    const bool visible =
        found != specialized_controls_.end() &&
        editor_specialty_group_visible(found->second, editor_specialization_);
    if (visible) {
      const int slot = count++;
      const int rows = editor_specialization_ == "semantic" ? 3 : 2;
      move_widget(*w, [&] {
        editor_context_grid_.attach(*w, slot / rows, slot % rows);
      });
      w->set_visible(true);
      if (auto *b = dynamic_cast<Gtk::Button *>(w)) {
        b->set_focus_on_click(false);
        if (auto *l = dynamic_cast<Gtk::Label *>(b->get_child())) {
          l->set_wrap(false);
          l->set_max_width_chars(23);
          l->set_ellipsize(Pango::EllipsizeMode::END);
        }
      }
    } else {
      move_widget(*w, [&] { contextual_toolbar_.append(*w); });
      w->set_visible(false);
    }
  }
  editor_context_caption_.set_text(editor_specialization_ == "text" ? "Escrita"
                                   : editor_specialization_ == "semantic"
                                       ? "Semântica, Linguística e Vínculos"
                                       : "Instrumentos");
  editor_context_commands_.set_visible(count > 0 &&
                                       editor_specialization_ != "narrative");
  editor_properties_button_.set_visible(!focus_mode_ &&
                                        editor_specialization_ != "narrative");
  if (object_editor_)
    object_editor_->show_navigation(!focus_mode_ && editor_navigation_visible_);

}
} // namespace inde::ui

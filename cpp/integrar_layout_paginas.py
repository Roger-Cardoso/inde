"""Page-local layout repairs after replacing permanent module navigation."""

def expand(name,text):
    def replace(before,after):
        nonlocal text
        if text.count(before)!=1:
            raise RuntimeError(f'Page layout source changed: {name}: {before[:100]}')
        text=text.replace(before,after)
    injections={
        'src/ui/planning_workspace.cpp':('  reset();\n}\n\nvoid PlanningWorkspace::refresh_work_setup', '  page_switcher_.set_name("native-planning-toolbar");\n  reset();\n}\n\nvoid PlanningWorkspace::refresh_work_setup'),
        'src/ui/review_workspace.cpp':('  reset();','  layout::wrap_toolbar(header_,"native-review-toolbar");\n  layout::wrap_toolbar(comparison_header_,"native-review-comparison-tools");\n  reset();'),
        'src/ui/editorial_structure_workspace.cpp':('  append(library_header_);','  layout::wrap_toolbar(library_header_,"native-manuscript-toolbar");\n  append(library_header_);'),
        'src/ui/structural_editor.cpp':('  structure_panel_.append(organization_toolbar_);','  layout::wrap_toolbar(organization_toolbar_,"native-manuscript-organization");\n  structure_panel_.append(organization_toolbar_);'),
    }
    if name in injections:
        text='#include "page_layout.hpp"\n'+text
        replace(*injections[name])
    if name=='src/ui/planning_workspace.cpp':
        replace('  planning_root_.set_margin(16);','  planning_root_.set_margin(12);')
    if name=='src/ui/graphs_workspace.cpp':
        text='#include "page_layout.hpp"\n'+text
        replace('  context_controls_scroll_.set_child(context_controls_);','  layout::group(context_controls_,{&work_label_,&work_combo_});\n  layout::group(context_controls_,{&window_label_,&window_combo_});\n  layout::group(context_controls_,{&lens_label_,&lens_combo_});\n  layout::wrap_toolbar(context_controls_,"native-timeline-context");\n  context_controls_.add_css_class("timeline-toolbar");')
        replace('  append(context_controls_scroll_);','  append(context_controls_);')
        replace('  controls_scroll_.set_child(controls_);','  layout::group(controls_,{&zoom_title_,&zoom_out_button_,&zoom_label_,&zoom_in_button_,&zoom_reset_button_});\n  layout::wrap_toolbar(controls_,"native-timeline-tools");\n  controls_.add_css_class("timeline-toolbar");')
        replace('  append(controls_scroll_);','  append(controls_);')
        replace('  append(header_);','  layout::group(header_,{&axis_label_,&axis_combo_,&refresh_button_});\n  layout::wrap_toolbar(header_,"native-timeline-header");\n  append(header_);')
    if name=='src/ui/temporal_library_page.cpp':
        text='#include "page_layout.hpp"\n'+text
        replace('  try {\n    const auto values = service_.worldbuilding().calendars();','''  auto *actions=Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL,6);
  std::vector<Gtk::Widget *> buttons;
  for(auto *w=body_.get_first_child();w;w=w->get_next_sibling())if(dynamic_cast<Gtk::Button *>(w))buttons.push_back(w);
  for(auto *w:buttons){g_object_ref(w->gobj());body_.remove(*w);actions->append(*w);g_object_unref(w->gobj());}
  layout::wrap_toolbar(*actions,"native-calendar-actions");body_.append(*actions);
  try {
    const auto values = service_.worldbuilding().calendars();''')
    if name=='src/ui/timeline_view.cpp':
        replace('double red = -1.0, double green = -1.0, double blue = -1.0) {',
                'double red = -1.0, double green = -1.0, double blue = -1.0, bool shorten = true) {')
        replace('  context->show_text(elide(text));','  context->show_text(shorten ? elide(text) : text);')
        replace('draw_text(context, "Esta linha do tempo ainda não possui pontos.", 48.0, message_y,\n              15.0);',
                'draw_text(context, "Esta linha do tempo ainda não possui pontos.", 48.0, message_y,\n              15.0, -1.0, -1.0, -1.0, false);')
    if name=='src/ui/application_theme.cpp':
        marker='constexpr auto component_css = R"css('
        replace(marker,marker+'''\n.page-tools { padding: 0; background: transparent; }
.page-tools > flowboxchild { padding: 0; border: none; background: transparent; }
.page-tools button, .page-tools menubutton { margin: 0; }
.publication-form { padding: 14px; }
.publication-form .heading { margin-top: 8px; }
''')
    return text

def ui(name,text):
    if name=='src/ui/writing_workspace.cpp':
        marker='  library_page_.append(library_header_);'
        if text.count(marker)!=1:raise RuntimeError('Library header changed')
        text='#include "page_layout.hpp"\n'+text
        text=text.replace(marker,'  library_page_.set_margin(12);\n'+marker)
        marker='  build_recovery_ui();'
        if text.count(marker)!=1:raise RuntimeError('Library recovery construction changed')
        text=text.replace(marker,marker+'\n  layout::wrap_toolbar(library_header_,"native-library-toolbar");')
    return text

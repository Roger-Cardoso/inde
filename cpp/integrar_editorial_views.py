"""Explicit editorial views: selection never activates or moves author content."""
def expand(name,text):
    def change(before,after,count=1):
        nonlocal text
        if text.count(before)!=count:raise RuntimeError('Editorial views: '+name+': '+before[:90]+': '+str(text.count(before)))
        text=text.replace(before,after)
    if name=='include/inde/application/structural_service.hpp':
        change('nodes_for_work(const std::string &work_id) const;', 'nodes_for_work(const std::string &work_id, std::optional<std::string> structure_id = {}) const;')
        change('std::string title);','std::string title, std::optional<std::string> structure_id = {});')
        change('const std::string &template_name);','const std::string &template_name, std::optional<std::string> structure_id = {});')
    elif name=='src/application/structural_service.cpp':
        change('StructuralService::nodes_for_work(const std::string &work_id) const {','StructuralService::nodes_for_work(const std::string &work_id, std::optional<std::string> structure_id) const {')
        change('std::string structural_type_id, std::string designator, std::string title) {','std::string structural_type_id, std::string designator, std::string title, std::optional<std::string> structure_id) {')
        change('const std::string &name) {\n  static_cast<void>(require_project());','const std::string &name, std::optional<std::string> structure_id) {\n  static_cast<void>(require_project());')
        # Only the read and create operations receive an explicit view. Template
        # creation continues using the principal unless a selected view is passed.
        before='[](const auto &value) { return value.is_active; });'
        positions=[];start=0
        while True:
            i=text.find(before,start)
            if i<0:break
            positions.append(i);start=i+len(before)
        if len(positions)!=3:raise RuntimeError('Editorial active selectors changed')
        for i in reversed(positions):text=text[:i]+'[&](const auto &value) { return structure_id ? value.id==*structure_id : value.is_active; });'+text[i+len(before):]
    elif name=='include/inde/application/project_service.hpp':
        change('structural_nodes_for_work(const std::string &work_id) const;', 'structural_nodes_for_work(const std::string &work_id, std::optional<std::string> structure_id = {}) const;')
        change('std::string title);\n  const project::StructuralNode &','std::string title, std::optional<std::string> structure_id = {});\n  const project::StructuralNode &')
        change('const std::string &template_name);','const std::string &template_name, std::optional<std::string> structure_id = {});')
    elif name=='src/application/project_service.cpp':
        change('ProjectService::structural_nodes_for_work(const std::string &work_id) const {\n  return structural_service_.nodes_for_work(work_id);','ProjectService::structural_nodes_for_work(const std::string &work_id, std::optional<std::string> structure_id) const {\n  return structural_service_.nodes_for_work(work_id,structure_id);')
        change('std::string structural_type_id, std::string designator, std::string title) {','std::string structural_type_id, std::string designator, std::string title, std::optional<std::string> structure_id) {')
        change('std::move(designator), std::move(title));','std::move(designator), std::move(title),std::move(structure_id));')
        change('const std::string &work_id, const std::string &template_name) {','const std::string &work_id, const std::string &template_name, std::optional<std::string> structure_id) {')
        change('structural_service_.create_template(work_id, template_name);','structural_service_.create_template(work_id, template_name,structure_id);')
    elif name=='src/ui/production_page.cpp':
        text='#include "editorial_production.hpp"\n'+text
        change('application::prepare_work_production(\n            project_id_, structure_id_, *w,','editorial::prepare(\n            service_, structure_id_, *w,')
    elif name=='src/persistence/sqlite_writing_repository.cpp':
        change('std::string where_clause(const DocumentQuery &query) {','std::string where_clause(const DocumentQuery &query, bool placements) {')
        change('    sql += " AND d.editorial_node_id = ?";','''    sql += placements ?
      " AND EXISTS (SELECT 1 FROM (SELECT ? AS node) target JOIN editorial_nodes n ON n.id=target.node "
      "WHERE CASE WHEN EXISTS(SELECT 1 FROM editorial_document_placements p WHERE p.document_id=d.id AND p.structure_id=n.structure_id) "
      "THEN EXISTS(SELECT 1 FROM editorial_document_placements p WHERE p.document_id=d.id AND p.structure_id=n.structure_id AND p.node_id=target.node) "
      "ELSE d.editorial_node_id=target.node END)" : " AND d.editorial_node_id = ?";''')
        text=text.replace('where_clause(query)','where_clause(query,database.query_integer("SELECT count(*) FROM sqlite_master WHERE type=\'table\' AND name=\'editorial_document_placements\'")==1)')
    elif name=='include/inde/ui/structural_editor.hpp':
        change('  void set_work(std::optional<std::string> work_id);','  void set_work(std::optional<std::string> work_id);\n  void set_editorial_structure(std::optional<std::string> id) { capture_structure_view_state();editorial_view_=std::move(id);selected_structural_node_id_.reset();refresh(); }')
        change('  std::optional<std::string> selected_work_id_;','  std::optional<std::string> selected_work_id_;\n  std::optional<std::string> editorial_view_, rendered_editorial_view_;')
    elif name.startswith('src/ui/structural_editor') and name.endswith('.cpp'):
        text=text.replace('service_.structural_nodes_for_work(*selected_work_id_)','service_.structural_nodes_for_work(*selected_work_id_,editorial_view_)')
        if name.endswith('structural_editor_catalog.cpp'):
            change('designator->get_text().raw(), title->get_text().raw());','designator->get_text().raw(), title->get_text().raw(),editorial_view_);')
        if name.endswith('structural_editor_navigation.cpp'):
            change('*selected_work_id_, structure_template_combo_.get_active_id().raw());','*selected_work_id_, structure_template_combo_.get_active_id().raw(),editorial_view_);')
            change('  rendered_work_id_ = selected_work_id_;','  rendered_work_id_ = selected_work_id_;\n  rendered_editorial_view_=editorial_view_;')
            change('structure_view_states_[*rendered_work_id_]','structure_view_states_[*rendered_work_id_+\"|\"+rendered_editorial_view_.value_or(\"\")]')
            change('structure_view_states_.find(*selected_work_id_)','structure_view_states_.find(*selected_work_id_+\"|\"+editorial_view_.value_or(\"\"))')
            change('  selected_work_id_ = std::move(work_id);','  selected_work_id_ = std::move(work_id);\n  editorial_view_.reset();')
        if name.endswith('structural_editor_inspector.cpp'):
            change('#include "inde/ui/structural_editor.hpp"','#include "inde/ui/structural_editor.hpp"\n#include "editorial_organization.hpp"')
            change('  persistence::DocumentQuery query;\n  query.editorial_node_id = *selected_structural_node_id_;\n  query.limit = 200;\n','')
            change('  const auto documents = service_.writing().document_summaries(query);','  const auto documents = editorial::documents_for_node(service_,*selected_structural_node_id_);')
    elif name=='include/inde/ui/editorial_structure_workspace.hpp':
        change('activate_button_{"Ativar"}','activate_button_{"Definir principal"}')
    elif name=='src/ui/editorial_structure_workspace.cpp':
        change('  structural_editor_.set_work(selected_work_id_);\n  structural_editor_.show_structure();','  structural_editor_.set_work(selected_work_id_);\n  structural_editor_.set_editorial_structure(selected_structure_id_);\n  structural_editor_.show_structure();')
        before='''    if (!found->is_active) {
      signal_status_message_.emit(
          "Ative a alternativa antes de editá-la; a abertura nunca troca a "
          "ativa silenciosamente.");
      return;
    }
'''
        change(before,'')
        text=text.replace(' · ATIVA',' · PRINCIPAL').replace('Ativar organização do manuscrito','Definir estrutura principal').replace('Esta organização do manuscrito já está ativa.','Esta já é a estrutura principal.').replace('dialog->add_button("Ativar",','dialog->add_button("Definir principal",')
    return text

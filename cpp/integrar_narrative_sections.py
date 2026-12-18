"""Reviewed native Section integration. Never modifies the frozen source."""


def expand(name, text):
    def replace(old, new, count=1):
        nonlocal text
        if text.count(old) != count:
            raise RuntimeError(f'Narrative integration changed: {name}: {old[:70]!r}')
        text = text.replace(old, new)

    if name == 'include/inde/application/semantic_anchor_engine.hpp':
        replace('evidence(const project::Document &, const project::DocumentAnchor &);',
                'evidence(const project::Document &, const project::DocumentAnchor &, bool allow_empty = false);')
    elif name == 'src/application/semantic_anchor_engine.cpp':
        replace('#include "inde/application/semantic_anchor_engine.hpp"', '#include "inde/application/semantic_anchor_engine.hpp"\n#include "inde/application/narrative_anchor_policy.hpp"')
        replace('const project::DocumentAnchor &a) {\n  const TextIndex text(d.content);',
                'const project::DocumentAnchor &a, bool allow_empty) {\n  const TextIndex text(d.content);')
        replace('if (a.start_offset >= a.end_offset ||',
                'if ((allow_empty ? a.start_offset > a.end_offset : a.start_offset >= a.end_offset) ||')
        replace('auto fresh = evidence(d, candidate);',
                'auto fresh = evidence(d, candidate, annotation->type_key == "inde.author.narrative-section");')
        replace('start <= old.start_offset && end >= old.end_offset) {', '''start <= old.start_offset && end >= old.end_offset &&
        !std::any_of(d.semantics.annotations.begin(), d.semantics.annotations.end(),
          [&](const auto &a) { return a.anchor_id == e.anchor_id && a.type_key == "inde.author.narrative-section"; })) {''')
        replace('      it->start_offset = it->end_offset;', '''      it->start_offset = it->end_offset;
    if(it->start_offset==it->end_offset && e.end_gravity==project::AnchorGravity::Left &&
      std::any_of(d.semantics.annotations.begin(),d.semantics.annotations.end(),[&](const auto &a){return a.anchor_id==e.anchor_id && a.type_key=="inde.author.narrative-section";}))
      e.start_gravity=project::AnchorGravity::Left;
    // Removing a blank line preserves the structural position, not ownership
    // of the neighbour now occupying that character offset.
    if(start<end && it->start_offset==it->end_offset &&
      std::any_of(d.semantics.annotations.begin(),d.semantics.annotations.end(),[&](const auto &a){return a.anchor_id==e.anchor_id && a.type_key=="inde.author.narrative-section" && a.status!="archived";})) {
      const auto p=it->start_offset;
      const bool blank_start=p==0 || after_text.slice(p-1,p)=="\\n";
      const bool blank_end=p==after_text.length() || after_text.slice(p,p+1)=="\\n";
      if(!blank_start || !blank_end)e.start_gravity=e.end_gravity=project::AnchorGravity::Left;
    }''')
        replace('if (old_text.slice(a.start_offset, a.end_offset) != new_text.slice(b.start_offset, b.end_offset))', '''const bool structural = std::any_of(before.semantics.annotations.begin(), before.semantics.annotations.end(),
      [&](const auto &item) { return item.anchor_id == a.id && item.type_key == "inde.author.narrative-section" && item.status!="archived"; });
    if (!structural && !passive.contains(a.id) && old_text.slice(a.start_offset, a.end_offset) != new_text.slice(b.start_offset, b.end_offset))''')
        replace('  auto evidence = inspected.semantics.anchors;', '  auto evidence = inspected.semantics.anchors;\n  const auto passive=passive_narrative_anchors(before);')
        replace('    ++e.revision;\n    if (e.state == project::AnchorResolution::Resolved) refresh(new_text, b, e);', '''    ++e.revision;
    if(passive.contains(a.id) && old_text.slice(a.start_offset,a.end_offset)!=new_text.slice(b.start_offset,b.end_offset)) {
      // Keep the old fingerprint as evidence instead of blessing an envelope
      // which can now contain gaps. Retired organization is not live context.
      e.state=project::AnchorResolution::Ambiguous;
      if(e.reason.empty())e.reason="Seção retirada: alcance histórico descontínuo após reordenação";
    }else if (e.state == project::AnchorResolution::Resolved) refresh(new_text, b, e);''')
        replace('it->start_offset == it->end_offset) {', '''it->start_offset == it->end_offset &&
        !std::any_of(d.semantics.annotations.begin(), d.semantics.annotations.end(),
          [&](const auto &a) { return a.anchor_id == e.anchor_id && a.type_key == "inde.author.narrative-section"; })) {''')
        replace('}\nvoid SemanticAnchorEngine::inspect(project::Document &d) {', '''  // Several sibling scopes may collapse onto the same point after a bulk
  // deletion. Preserve them all, but do not choose one as the next writer.
  std::map<std::pair<std::string,std::size_t>,std::vector<project::SemanticAnchorEvidence *>> empty_sections;
  for(const auto &a:d.semantics.annotations)if(a.type_key=="inde.author.narrative-section" && a.status!="archived") {
    const auto &k=find_anchor(anchors,a.anchor_id);
    if(k.start_offset!=k.end_offset)continue;
    const auto parent=a.fields.find("parent");const std::string owner=parent==a.fields.end() || parent->second.values.empty()?"":parent->second.values.front();
    for(auto &e:d.semantics.anchors)if(e.anchor_id==a.anchor_id && e.state==project::AnchorResolution::Resolved && e.end_gravity==project::AnchorGravity::Right)
      empty_sections[{owner,k.start_offset}].push_back(&e);
  }
  for(auto &[key,group]:empty_sections){(void)key;if(group.size()>1)for(auto *e:group)e->end_gravity=project::AnchorGravity::Left;}
}
void SemanticAnchorEngine::inspect(project::Document &d) {''')
    elif name == 'src/project/semantic_registry.cpp':
        # Preserve the established default (Narração); callers use front().
        replace('field("fingerprint", "Fonte revisada (SHA-256)", K::Text, true)}}};', '''field("fingerprint", "Fonte revisada (SHA-256)", K::Text, true)}},
      {"inde.author.narrative-section", "Seção Narrativa",
       "Estrutura e contexto autoral; texto livre permanente", 1, true, true,
       {field("name", "Nome", K::Text, true),
        field("parent", "Seção superior", K::Text),
        field("kind", "Unidade", K::Enum, true, false, {"section", "passage"}),
        field("objects", "Objetos da seção", K::Text, false, true),
        field("pov", "Ponto de vista — texto livre", K::Text),
        field("pov-local", "Definir POV aqui", K::Boolean),
        field("pov-source", "Origem do POV", K::Enum, false, false, {"free"}),
        field("time", "Tempo — texto livre", K::Text),
        field("time-local", "Definir tempo aqui", K::Boolean),
        field("time-source", "Origem do tempo", K::Enum, false, false, {"free"}),
        field("place", "Lugar — texto livre", K::Text),
        field("place-local", "Definir lugar aqui", K::Boolean),
        field("place-source", "Origem do lugar", K::Enum, false, false, {"free"})}}};''')
    elif name == 'src/project/semantic_validation.cpp':
        replace('#include "inde/project/text_semantics.hpp"',
                '#include "inde/project/text_semantics.hpp"\n#include "inde/project/narrative_sections.hpp"')
        replace('  require(global_perspectives <= 1,',
                '  validate_narrative_sections(d);\n  require(global_perspectives <= 1,')
    elif name == 'include/inde/application/document_reading_order.hpp':
        replace('#include "inde/application/document_edit_session.hpp"', '#include "inde/application/document_edit_session.hpp"\n#include <map>')
        replace('const std::string &block_id, const std::string &before_block_id = {});', '''const std::string &block_id, const std::string &before_block_id = {},
    const std::map<std::string,std::pair<std::size_t,std::size_t>> &section_ranges = {},
    const std::map<std::string,std::string> &section_parents = {});''')
        replace('// A visible neighbour is an identity', '''// Complete permutation of ReadingBlock IDs. Shared relocation kernel for
// structural drafts; covered leaves and paragraph identities stay intact.
[[nodiscard]] DocumentEditState permute_reading_blocks(const DocumentEditState &,
    const std::vector<std::string> &order,
    const std::map<std::string,std::pair<std::size_t,std::size_t>> &section_ranges = {},
    const std::map<std::string,std::string> &section_parents = {});
// A visible neighbour is an identity''')
    elif name == 'src/application/document_reading_order.cpp':
        replace('#include "inde/application/semantic_anchor_engine.hpp"', '#include "inde/application/semantic_anchor_engine.hpp"\n#include "inde/application/narrative_anchor_policy.hpp"')
        replace('  if (source == target || (target != blocks.end() && source + 1 == target) ||\n      (target == blocks.end() && source + 1 == blocks.end())) return before;', '''  if (section_ranges.empty() && section_parents.empty() &&
      (source == target || (target != blocks.end() && source + 1 == target) ||
       (target == blocks.end() && source + 1 == blocks.end()))) return before;''')
        replace('const std::string &destination) {', '''const std::string &destination,
    const std::map<std::string,std::pair<std::size_t,std::size_t>> &section_ranges,
    const std::map<std::string,std::string> &section_parents) {''')
        replace('  for (auto &a : d.anchors) {\n    const auto [start, end] = interval(a.start_offset, a.end_offset);', '''  const auto passive=passive_narrative_anchors(before.document);
  for (auto &a : d.anchors) {
    if(passive.contains(a.id)) {
      const auto parts=pieces(a.start_offset,a.end_offset);
      if(parts.empty()) {
        const auto p=paragraph_at(old,a.start_offset);
        a.start_offset=a.end_offset=starts[p]+std::min(a.start_offset-old[p].start,old[p].end-old[p].start);
      }else {
        auto lo=parts.front().first,hi=parts.front().second;
        for(const auto &[x,y]:parts){lo=std::min(lo,x);hi=std::max(hi,y);}
        a.start_offset=lo;a.end_offset=hi;
      }
      continue;
    }
    const bool section = std::any_of(before.document.semantics.annotations.begin(), before.document.semantics.annotations.end(),
      [&](const auto &item) { return item.anchor_id == a.id && item.type_key == "inde.author.narrative-section" && item.status!="archived"; });
    if(section)if(const auto planned=section_ranges.find(a.id);planned!=section_ranges.end()) {
      a.start_offset=planned->second.first;a.end_offset=planned->second.second;continue;
    }
    if (section && a.start_offset < a.end_offset) {
      const auto first=std::find_if(old.begin(),old.end(),[&](const auto &p){return p.start==a.start_offset;});
      const auto last=std::find_if(old.begin(),old.end(),[&](const auto &p){return p.end==a.end_offset;});
      if(first!=old.end() && last!=old.end() && first<=last) {
        std::vector<std::size_t> occupied;
        for(auto p=first;p<=last;++p)occupied.push_back(positions[static_cast<std::size_t>(p-old.begin())]);
        std::sort(occupied.begin(),occupied.end());
        for(std::size_t n=1;n<occupied.size();++n)if(occupied[n]!=occupied[n-1]+1)
          throw std::runtime_error("O movimento fragmentaria uma seção. Mova a seção inteira ou redefina seus limites explicitamente.");
        const auto left=order[occupied.front()],right=order[occupied.back()];
        a.start_offset=starts[left];a.end_offset=starts[right]+old[right].end-old[right].start;
        continue;
      }
    }
    const auto [start, end] = interval(a.start_offset, a.end_offset);''')
        replace('  after.selection = {starts[source->first]', '''  for(auto &a:d.semantics.annotations)if(a.type_key=="inde.author.narrative-section" && a.status!="archived") {
    if(const auto p=section_parents.find(a.id);p!=section_parents.end())a.fields["parent"]={project::SemanticFieldKind::Text,{p->second}};
    if(section_ranges.contains(a.anchor_id))for(auto &e:d.semantics.anchors)if(e.anchor_id==a.anchor_id) {
      const auto anchor=std::find_if(d.anchors.begin(),d.anchors.end(),[&](const auto &k){return k.id==a.anchor_id;});
      e.start_gravity=project::AnchorGravity::Left;
      e.end_gravity=anchor->start_offset==anchor->end_offset?project::AnchorGravity::Left:project::AnchorGravity::Right;
    }
  }
  after.selection = {starts[source->first]''')
        # One relocation kernel for both block and complete section moves.
        begin = text.index('  auto after = before;\n  auto &d = after.document;')
        end = text.index('\nDocumentEditState move_reading_relative', begin)
        kernel = text[begin:end]
        kernel = kernel.replace('  after.selection = {starts[source->first], starts[source->last] + old[source->last].end - old[source->last].start};', '''  const auto point=[&](std::size_t p) {
    const auto i=paragraph_at(old,p);
    return starts[i]+p-old[i].start;
  };
  after.selection = {point(before.selection.cursor),point(before.selection.bound)};''')
        wrapper = '''  std::vector<std::string> sequence;
  std::set<std::size_t> block_starts;
  for(const auto &b:blocks)block_starts.insert(b.first);
  for(const auto n:order)if(block_starts.contains(n))sequence.push_back(old[n].id);
  auto after=permute_reading_blocks(before,sequence,section_ranges,section_parents);
  const auto &rows=after.document.paragraphs.rows;
  const auto a=std::find_if(rows.begin(),rows.end(),[&](const auto &r){return r.id==old[source->first].id;});
  const auto b=std::find_if(rows.begin(),rows.end(),[&](const auto &r){return r.id==old[source->last].id;});
  after.selection={a->start,b->end};return after;
}
DocumentEditState permute_reading_blocks(const DocumentEditState &before,
    const std::vector<std::string> &sequence,
    const std::map<std::string,std::pair<std::size_t,std::size_t>> &section_ranges,
    const std::map<std::string,std::string> &section_parents) {
  project::validate(before.document);
  const auto blocks=reading_blocks(before.document);
  if(sequence.size()!=blocks.size())throw std::runtime_error("Permutação de blocos incompleta.");
  const auto &old=before.document.paragraphs.rows;
  if(blocks.empty())throw std::runtime_error("O Documento não possui blocos identificados.");
  std::vector<std::size_t> order;std::set<std::string> seen;
  std::map<std::string,const ReadingBlock *> lookup;
  for(const auto &b:blocks)lookup.emplace(b.id,&b);
  for(const auto &id:sequence) {
    const auto b=lookup.find(id);
    if(b==lookup.end() || !seen.insert(id).second)throw std::runtime_error("Identidade de bloco ausente ou repetida.");
    for(auto n=b->second->first;n<=b->second->last;++n)order.push_back(n);
  }
'''
        text = text[:begin] + wrapper + kernel + text[end:]
        replace('#include <numeric>', '#include <numeric>\n#include <set>')
    elif name == 'src/application/writing_service.cpp':
        replace('#include "inde/application/writing_service.hpp"', '#include "inde/application/writing_service.hpp"\n#include "inde/application/narrative_move_guard.hpp"')
        replace('  std::unordered_set<std::string> retained_anchors;', '  guard_retired_narrative_references(*this,*current,value);\n  std::unordered_set<std::string> retained_anchors;')
    return text


def ui(name, text):
    def replace(old, new, count=1):
        nonlocal text
        if text.count(old) != count:
            raise RuntimeError(f'Narrative UI integration changed: {name}: {old[:70]!r}')
        text = text.replace(old, new)

    if name == 'include/inde/ui/writing_workspace.hpp':
        replace('#include <gtkmm.h>', '#include <gtkmm.h>\n#include "inde/project/narrative_sections.hpp"')
        replace('  void build_object_specializations();', '''  void build_narrative_sections();
  void refresh_narrative_sections();
  void preview_narrative_structure(const std::string &id, bool merge);
  void edit_narrative_section(bool passage = false, const std::string &id = {});
  void show_narrative_sections();
  void leave_narrative_section(const std::string &id = {});
  void start_narrative_section(bool nested = false);
  Gtk::Box narrative_bar_{Gtk::Orientation::HORIZONTAL, 6};
  Gtk::Label narrative_context_;
  Glib::RefPtr<Gtk::TextTag> narrative_highlight_;
  std::optional<project::NarrativeIndex> narrative_index_;
  std::string narrative_document_;
  std::uint64_t narrative_revision_{}, narrative_epoch_{};
  sigc::connection narrative_idle_;
  void build_object_specializations();''')
    elif name == 'src/ui/writing_workspace.cpp':
        replace('        refresh_formatting_toolbar();',
                '        refresh_formatting_toolbar();\n        refresh_narrative_sections();')
    elif name == 'src/ui/writing_workspace_specializations.cpp':
        replace('id != "text" && id != "semantic"', 'id != "narrative" && id != "text" && id != "semantic"')
        replace('    refresh_specialty_tools();', '    refresh_specialty_tools();\n    refresh_narrative_sections();')
        replace('    const bool object_mode =', '    specialization_hint_.set_visible(id!="narrative");\n    if(id=="narrative")specialization_hint_.set_text("");\n    const bool object_mode =')
    elif name == 'src/ui/writing_workspace_editor.cpp':
        replace('  current_document_ = state;', '  current_document_ = state;\n  narrative_index_.reset();\n  refresh_narrative_sections();')
    elif name == 'src/ui/writing_workspace_search.cpp':
        replace('#include "inde/ui/writing_workspace.hpp"', '#include "inde/ui/writing_workspace.hpp"\n#include "inde/application/narrative_move_guard.hpp"')
        replace('  bool changed = false;\n  try {\n    restore_edit_state(after);', '  application::guard_retired_narrative_references(service_.writing(),before.document,after.document);\n  bool changed = false;\n  try {\n    restore_edit_state(after);')
    elif name == 'src/ui/writing_workspace_paragraphs.cpp':
        replace('#include "inde/application/semantic_anchor_engine.hpp"', '#include "inde/application/semantic_anchor_engine.hpp"\n#include "inde/application/narrative_sections.hpp"')
        replace('    if (!semantics.anchors.empty()) {\n      auto before = capture_editor_state();', '''    auto before = capture_editor_state();
    if(!text.empty() && active_visibility_id_.empty()) {
      const project::NarrativeIndex index(before.anchors,before.semantics);
      if(index.at(start).path.empty())before=application::ensure_narrative_section(before,start);
    }
    const bool created=before.anchors.size()!=current_document_->anchors.size();
    const auto pending_anchors=before.anchors;
    if (!before.semantics.anchors.empty()) {''')
        replace('    current_document_->semantics=std::move(semantics);', '''    bool gravity_changed=created;
    std::map<std::string,std::pair<project::AnchorGravity,project::AnchorGravity>> old_gravity;
    for(const auto &old:current_document_->semantics.anchors)old_gravity.emplace(old.anchor_id,std::pair{old.start_gravity,old.end_gravity});
    for(const auto &e:semantics.anchors)if(const auto old=old_gravity.find(e.anchor_id);old!=old_gravity.end() && old->second!=std::pair{e.start_gravity,e.end_gravity})gravity_changed=true;
    current_document_->semantics=std::move(semantics);
    if(gravity_changed){current_document_->anchors=pending_anchors;restore_anchor_marks(pending_anchors);}''')
    elif name == 'src/ui/writing_workspace_keyboard.cpp':
        replace('  add("tools",', '''  add("narrative-next", "Novo parágrafo e nova seção", "<Control>Return", [this]{start_narrative_section();},document);
  add("narrative-child", "Novo parágrafo e subseção", "<Control><Alt>Return", [this]{start_narrative_section(true);},document);
  add("narrative-close", "Encerrar seção e continuar fora", "<Control><Shift>Return", [this]{leave_narrative_section();},document);
  add("tools",''')
    elif name == 'src/ui/writing_workspace_semantics.cpp':
        replace('if (a.status == "archived")', 'if (a.status == "archived" || a.type_key == "inde.author.narrative-section")', 2)
    elif name == 'src/ui/writing_workspace_semantic_fields.cpp':
        replace('    auto types = service_.writing().semantic_types();', '''    auto types = service_.writing().semantic_types();
    std::erase_if(types, [](const auto &t){return t.key=="inde.author.narrative-section";});''')
    elif name == 'src/ui/writing_workspace_semantic_inspector.cpp':
        replace('    const auto types = service_.writing().semantic_types();', '''    auto types = service_.writing().semantic_types();
    std::erase_if(types, [](const auto &t){return t.key=="inde.author.narrative-section";});
    std::erase_if(d.semantics.annotations, [](const auto &a){return a.type_key=="inde.author.narrative-section";});''')
    elif name == 'src/ui/writing_workspace_clipboard.cpp':
        replace('#include "inde/ui/writing_workspace.hpp"', '#include "inde/ui/writing_workspace.hpp"\n#include "inde/application/narrative_sections.hpp"')
        replace('      const auto before = capture_edit_state();\n      if(fragment.text.empty())return;', '      auto before = capture_edit_state();\n      if(fragment.text.empty())return;')
        replace('      auto after = active_visibility_id_.empty()\n        ? application::paste_leaf_fragment', '      if(active_visibility_id_.empty())before.document=application::ensure_narrative_section(before.document,a);\n      auto after = active_visibility_id_.empty()\n        ? application::paste_leaf_fragment')
    return text

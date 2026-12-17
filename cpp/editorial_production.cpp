#include "editorial_production.hpp"
#include <map>
#include <set>
namespace inde::editorial {
application::WorkProduction
prepare(application::ProjectService &service, const std::string &structure,
        const project::Work &work,
        const std::vector<project::StructuralNode> &nodes,
        const std::vector<project::Document> &documents,
        const application::ProductionChoices &choices,
        const application::ProductionOptions &options) {
  const auto snapshot = read(service);
  std::map<std::string, std::optional<std::string>> membership, canonical;
  for (const auto &org : snapshot.organizations)
    if (org.structure == structure)
      for (const auto &p : org.placements)
        membership.emplace(p.document, p.node);
  std::set<std::string> selected;
  for (const auto &[node, choice] : choices) {
    (void)node;
    selected.insert(choice.documents.begin(), choice.documents.end());
  }
  std::vector<project::Document> adapted;
  for (const auto &document : documents)
    if (selected.contains(document.id)) {
      canonical.emplace(document.id, document.editorial_node_id);
      auto value = document;
      value.editorial_node_id = membership.contains(document.id)
                                    ? membership.at(document.id)
                                    : std::nullopt;
      adapted.push_back(std::move(value));
    }
  for (const auto &id : selected)
    if (!canonical.contains(id)) {
      auto value = service.writing().document(id);
      if (!value)
        throw std::runtime_error("Documento selecionado ausente.");
      canonical.emplace(id, value->editorial_node_id);
      value->editorial_node_id =
          membership.contains(id) ? membership.at(id) : std::nullopt;
      adapted.push_back(std::move(*value));
    }
  auto output = application::prepare_work_production(
      service.current()->manifest().project_id, structure, work, nodes, adapted,
      choices, options);
  for (auto &unit : output.units)
    for (auto &document : unit.documents)
      document.editorial_node_id = canonical.at(document.id);
  return output;
}
} // namespace inde::editorial

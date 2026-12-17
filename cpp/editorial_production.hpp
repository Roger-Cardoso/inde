#pragma once
#include "editorial_organization.hpp"
#include "inde/application/work_production.hpp"
namespace inde::editorial {
// Output-only projection of membership; returned documents retain their exact
// canonical metadata so composed-object snapshot validation remains meaningful.
application::WorkProduction
prepare(application::ProjectService &, const std::string &structure,
        const project::Work &, const std::vector<project::StructuralNode> &,
        const std::vector<project::Document> &,
        const application::ProductionChoices &,
        const application::ProductionOptions &);
} // namespace inde::editorial

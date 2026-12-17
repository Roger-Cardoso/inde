#pragma once
#include "inde/project/text_semantics.hpp"
namespace inde::project {
inline constexpr auto semantic_names_field = "display-names";
// A presentation choice never replaces a typed entity UUID. A saved label
// survives removal of an alias; it does not create or retarget an identity.
struct SemanticEntityName {
  std::string field, entity, alias, label;
  bool operator==(const SemanticEntityName &) const = default;
};
std::vector<AnnotationTypeDefinition> editor_annotation_types(
    std::vector<AnnotationTypeDefinition>);
std::vector<SemanticEntityName> semantic_entity_names(const TextAnnotation &);
void set_semantic_entity_names(TextAnnotation &, const std::vector<SemanticEntityName> &);
const AnnotationTypeDefinition *latest_annotation_type(
    const std::vector<AnnotationTypeDefinition> &, const std::string &);
} // namespace inde::project

#include "inde/project/semantic_editor.hpp"
#include "inde/persistence/json.hpp"
#include <algorithm>
#include <glib.h>
#include <set>
#include <stdexcept>
namespace inde::project {
const AnnotationTypeDefinition *latest_annotation_type(
    const std::vector<AnnotationTypeDefinition> &types, const std::string &key) {
  const AnnotationTypeDefinition *result{};
  for (const auto &t : types)
    if (t.key == key && (!result || result->version < t.version)) result = &t;
  return result;
}
std::vector<AnnotationTypeDefinition> editor_annotation_types(
    std::vector<AnnotationTypeDefinition> types) {
  const std::map<std::string, std::map<std::string, std::vector<std::string>>> extra{
    {"inde.semantic.narration", {{"kind", {"narrative_scene", "ellipsis", "flashforward", "digression"}}}},
    {"inde.semantic.description", {{"aspects", {"sound", "smell", "texture", "lighting", "atmosphere"}}}},
    {"inde.semantic.dialogue", {{"medium", {"signed", "recorded", "radio"}},
      {"acts", {"agreement", "disagreement", "clarification", "negotiation", "consolation", "provocation"}},
      {"interaction", {"evasion", "resumption", "closing"}}}},
    {"inde.semantic.thought", {{"kinds", {"doubt", "fear", "desire", "suspicion", "realization"}}}},
    {"inde.semantic.marked-passage", {{"category", {"revelation", "turning_point", "conflict", "worldbuilding", "research", "continuity"}}}},
    {"inde.semantic.temporal-context", {{"exception", {"dream", "vision", "simultaneous", "hypothesis"}}}}
  };
  const auto original = types;
  for (auto type : original) {
    bool changed = false, names = false;
    const auto extras = extra.find(type.key);
    for (auto &field : type.fields) {
      names |= field.kind == SemanticFieldKind::Entity;
      if (extras != extra.end()) if (auto values = extras->second.find(field.key); values != extras->second.end()) {
        field.values.insert(field.values.end(), values->second.begin(), values->second.end());
        changed = true;
      }
    }
    if (names) {
      type.fields.push_back({semantic_names_field, "Nomes escolhidos dos elementos",
        SemanticFieldKind::Text, false, true, {}, {}});
      changed = true;
    }
    if (changed) { type.version = 2; types.push_back(std::move(type)); }
  }
  return types;
}
std::vector<SemanticEntityName> semantic_entity_names(const TextAnnotation &a) {
  std::vector<SemanticEntityName> out;
  const auto *definition=find_annotation_type(builtin_annotation_types(),a.type_key,a.type_version);
  if(a.type_version!=2 || !definition || std::none_of(definition->fields.begin(),definition->fields.end(),
      [](const auto &f){return f.key==semantic_names_field;}))return out;
  const auto field = a.fields.find(semantic_names_field);
  if (field == a.fields.end()) return out;
  if (field->second.kind != SemanticFieldKind::Text || field->second.values.size() > 128)
    throw std::runtime_error("Escolhas de nomes incompatíveis");
  std::set<std::pair<std::string,std::string>> seen;
  for (const auto &encoded : field->second.values) {
    if (encoded.size() > 4096 || !g_utf8_validate(encoded.data(), encoded.size(), nullptr))
      throw std::runtime_error("Escolha de nome inválida");
    bool quoted=false,escape=false;int depth=0;
    for(const char c:encoded) {
      if(quoted){if(escape)escape=false;else if(c=='\\')escape=true;else if(c=='"')quoted=false;}
      else if(c=='"')quoted=true;
      else if(c=='{' || c=='['){if(++depth>2)throw std::runtime_error("Escolha de nome profunda demais");}
      else if(c=='}' || c==']')--depth;
    }
    const auto value = persistence::json::parse(encoded);
    if (value.as_object().size() != 4) throw std::runtime_error("Escolha de nome incompatível");
    SemanticEntityName n{value.at("field").as_string(), value.at("entity").as_string(),
                         value.at("alias").as_string(), value.at("label").as_string()};
    const auto target = a.fields.find(n.field);
    if (n.field == semantic_names_field || target == a.fields.end() ||
        target->second.kind != SemanticFieldKind::Entity ||
        std::find(target->second.values.begin(), target->second.values.end(), n.entity) == target->second.values.end() ||
        !g_uuid_string_is_valid(n.entity.c_str()) || (!n.alias.empty() && !g_uuid_string_is_valid(n.alias.c_str())) ||
        n.label.empty() || n.label.size() > 1024 || n.label.find('\0')!=std::string::npos ||
        !seen.insert({n.field,n.entity}).second)
      throw std::runtime_error("Nome escolhido não pertence ao vínculo de identidade");
    out.push_back(std::move(n));
  }
  return out;
}
void set_semantic_entity_names(TextAnnotation &a, const std::vector<SemanticEntityName> &names) {
  const auto *definition=find_annotation_type(builtin_annotation_types(),a.type_key,a.type_version);
  const bool supported=a.type_version==2 && definition && std::any_of(definition->fields.begin(),definition->fields.end(),
      [](const auto &f){return f.key==semantic_names_field;});
  if(!supported) {
    if(!names.empty())throw std::runtime_error("Esta versão de marcação não admite escolhas de nomes");
    return; // A personal or future field with this name remains opaque.
  }
  auto next = a;
  next.fields.erase(semantic_names_field);
  if (!names.empty()) {
    SemanticFieldValue value{SemanticFieldKind::Text, {}};
    for (const auto &n : names) value.values.push_back(persistence::json::serialize(
      persistence::json::Value::Object{{"field",n.field},{"entity",n.entity},{"alias",n.alias},{"label",n.label}}));
    next.fields.emplace(semantic_names_field, std::move(value));
    (void)semantic_entity_names(next);
  }
  a = std::move(next);
}
} // namespace inde::project

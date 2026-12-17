#pragma once

#include "attribute_growth.hpp"
#include <cstdint>
#include <filesystem>
#include <string>

namespace inde::attribute_growth {
struct ExternalReference {
  std::string name, source;
};
struct Scenario {
  std::string id, title, attribute, character, activity, activity_entity;
  Parameters parameters;
  std::vector<Regime> regimes;
  double target{250};
  int query_hour{500};
  std::int64_t revision{};
  std::string character_name, activity_entity_name;
  ExternalReference external_character, external_activity;
};

std::vector<Scenario> list(const std::filesystem::path &project);
Scenario save(const std::filesystem::path &project, Scenario scenario);
// Read-only starting point from the planning catalogue; never creates a scenario.
Scenario for_entity(const std::filesystem::path &project, const std::string &entity);
bool related_to(const Scenario &, const std::string &entity);
}

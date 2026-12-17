#pragma once
#include "inde/application/contextual_planning.hpp"
#include "inde/persistence/sqlite_database.hpp"
namespace inde::application::contextual_route_detail {
void ensure(persistence::SqliteDatabase &);
void load(persistence::SqliteDatabase &, ContextualSnapshot &,
          std::string &proof);
void validate(const ContextualSnapshot &, const ContextualVisualItem &,
              persistence::SqliteDatabase &);
void write(persistence::SqliteDatabase &, const ContextualVisualItem &);
std::int64_t storage_budget(persistence::SqliteDatabase &,
                            const std::string &plan);
void budget(persistence::SqliteDatabase &, const std::string &plan);
} // namespace inde::application::contextual_route_detail

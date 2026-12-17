#pragma once

#include <string>

namespace inde::persistence {
class SqliteDatabase;
}

namespace inde::carto {
void copy_project_identity(persistence::SqliteDatabase &database,
                           const std::string &old_id,
                           const std::string &new_id);
}

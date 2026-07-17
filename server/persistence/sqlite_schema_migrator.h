#pragma once

#include <string>

struct sqlite3;

namespace svss {

bool migrateBehaviorGuardSchema(sqlite3* database, std::string& error);

}  // namespace svss

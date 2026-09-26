#ifndef RR99_TEST_DATABASEFIXTURE_H
#define RR99_TEST_DATABASEFIXTURE_H

#include "db/DatabaseManager.h"

namespace rr99test {

// DatabaseManager is a singleton, so the suite shares one in-memory database.
// Initialising is idempotent: whichever test runs first sets it up.
inline void ensureDatabase() {
    auto& db = rr99::DatabaseManager::instance();
    if (db.getDb() == nullptr) {
        db.initialize(":memory:");
        db.createTables();
    }
}

} // namespace rr99test

#endif // RR99_TEST_DATABASEFIXTURE_H

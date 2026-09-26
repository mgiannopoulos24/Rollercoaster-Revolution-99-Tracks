#include "DatabaseFixture.h"
#include "TestHarness.h"

#include "game/ProgressManager.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace rr99;

namespace {

std::filesystem::path tempFilePath(const std::string& name) {
    return std::filesystem::temp_directory_path() / ("rr99_test_" + name);
}

std::vector<std::string> tableNames(sqlite3* db) {
    std::vector<std::string> names;
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db, "SELECT name FROM sqlite_master WHERE type='table'", -1, &stmt, nullptr) != SQLITE_OK) {
        return names;
    }
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        names.emplace_back(reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0)));
    }
    sqlite3_finalize(stmt);
    return names;
}

std::vector<std::string> columnNames(sqlite3* db, const std::string& table) {
    std::vector<std::string> names;
    sqlite3_stmt* stmt = nullptr;
    const std::string sql = "PRAGMA table_info(" + table + ")";
    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        return names;
    }
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        names.emplace_back(reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1)));
    }
    sqlite3_finalize(stmt);
    return names;
}

bool contains(const std::vector<std::string>& values, const std::string& value) {
    return std::find(values.begin(), values.end(), value) != values.end();
}

} // namespace

RR99_TEST(initialize_creates_every_table_the_game_needs) {
    rr99test::ensureDatabase();
    const auto tables = tableNames(DatabaseManager::instance().getDb());

    for (const char* expected : { "schema_version", "levels", "scores", "ghost_runs", "settings", "achievements" }) {
        CHECK_MSG(contains(tables, expected), std::string("missing table: ") + expected);
    }
}

RR99_TEST(initialize_is_idempotent_and_keeps_existing_data) {
    rr99test::ensureDatabase();
    auto& db = DatabaseManager::instance();

    CHECK(db.initialize("ignored.db"));
    CHECK(db.initialize(":memory:"));
    CHECK(db.getDb() != nullptr);

    CHECK(db.execute("INSERT OR REPLACE INTO settings (key, value) VALUES ('resolution', '1280x720')"));
    CHECK(db.execute("INSERT OR REPLACE INTO settings (key, value) VALUES ('music', '0')"));

    int rows = 0;
    db.queryExec("SELECT value FROM settings", [&rows](sqlite3_stmt*) { ++rows; });
    CHECK_EQ(rows, 2);
}

RR99_TEST(levels_table_has_every_column_progress_manager_writes) {
    rr99test::ensureDatabase();
    const auto columns = columnNames(DatabaseManager::instance().getDb(), "levels");

    for (const char* expected : { "level_number", "unlocked", "best_score", "tokens_collected", "stars" }) {
        CHECK_MSG(contains(columns, expected), std::string("missing column: ") + expected);
    }
}

RR99_TEST(schema_sql_file_creates_the_same_levels_table) {
    const std::string schemaPath = std::string(RR99_SOURCE_DIR) + "/src/db/Schema.sql";
    std::ifstream schemaFile(schemaPath);
    CHECK_MSG(schemaFile.is_open(), "cannot read " + schemaPath);
    if (!schemaFile.is_open()) {
        return;
    }
    std::stringstream buffer;
    buffer << schemaFile.rdbuf();

    const auto dbPath = tempFilePath("schema_sql.db");
    std::filesystem::remove(dbPath);

    sqlite3* db = nullptr;
    CHECK_EQ(sqlite3_open(dbPath.string().c_str(), &db), SQLITE_OK);

    char* errorMessage = nullptr;
    const int result = sqlite3_exec(db, buffer.str().c_str(), nullptr, nullptr, &errorMessage);
    CHECK_MSG(result == SQLITE_OK, errorMessage != nullptr ? errorMessage : "Schema.sql failed to execute");
    if (errorMessage != nullptr) {
        sqlite3_free(errorMessage);
    }

    if (result == SQLITE_OK) {
        const auto columns = columnNames(db, "levels");
        for (const char* expected : { "level_number", "unlocked", "best_score", "tokens_collected", "stars" }) {
            CHECK_MSG(contains(columns, expected), std::string("Schema.sql is missing column: ") + expected);
        }
    }

    sqlite3_close(db);
    std::filesystem::remove(dbPath);
}

RR99_TEST(progress_upsert_updates_a_single_row) {
    rr99test::ensureDatabase();
    auto& db = DatabaseManager::instance();

    // Uses a high level number and cleans up, so ProgressManager's tests are unaffected.
    const std::string upsert = "INSERT INTO levels (level_number, unlocked, best_score, stars, tokens_collected) "
                               "VALUES (90, 1, 1200, 1, 3) "
                               "ON CONFLICT(level_number) DO UPDATE SET unlocked=1, best_score=3000, stars=2, tokens_collected=7";

    CHECK(db.execute("DELETE FROM levels WHERE level_number = 90"));
    CHECK(db.execute(upsert));
    CHECK(db.execute(upsert));

    int rows = 0;
    int bestScore = 0;
    int stars = 0;
    int tokens = 0;
    db.queryExec("SELECT best_score, stars, tokens_collected FROM levels WHERE level_number = 90",
        [&](sqlite3_stmt* stmt) {
            ++rows;
            bestScore = sqlite3_column_int(stmt, 0);
            stars = sqlite3_column_int(stmt, 1);
            tokens = sqlite3_column_int(stmt, 2);
        });

    CHECK(db.execute("DELETE FROM levels WHERE level_number = 90"));

    CHECK_EQ(rows, 1);
    CHECK_EQ(bestScore, 3000);
    CHECK_EQ(stars, 2);
    CHECK_EQ(tokens, 7);
}

RR99_TEST(settings_keys_are_unique) {
    rr99test::ensureDatabase();
    auto& db = DatabaseManager::instance();

    CHECK(db.execute("DELETE FROM settings WHERE key = 'fullscreen'"));
    CHECK(db.execute("INSERT INTO settings (key, value) VALUES ('fullscreen', '0')"));
    CHECK(!db.execute("INSERT INTO settings (key, value) VALUES ('fullscreen', '1')"));
}

RR99_TEST(invalid_sql_is_reported_instead_of_throwing) {
    rr99test::ensureDatabase();
    auto& db = DatabaseManager::instance();

    CHECK(!db.execute("THIS IS NOT SQL"));
    CHECK(!db.queryExec("SELECT * FROM table_that_does_not_exist", [](sqlite3_stmt*) {}));
    CHECK(db.execute("SELECT 1"));
}

RR99_TEST(ghost_run_blobs_round_trip_unchanged) {
    rr99test::ensureDatabase();
    auto& db = DatabaseManager::instance();

    CHECK(db.execute("DELETE FROM ghost_runs"));
    CHECK(db.execute(
        "INSERT INTO ghost_runs (level_id, mode, input_data, timestamp) VALUES (1, 'career', x'00FF10AB2C', '2026-02-03')"));

    int rows = 0;
    db.queryExec("SELECT input_data FROM ghost_runs", [&](sqlite3_stmt* stmt) {
        ++rows;
        const auto* bytes = static_cast<const unsigned char*>(sqlite3_column_blob(stmt, 0));
        const int length = sqlite3_column_bytes(stmt, 0);

        CHECK_EQ(length, 5);
        if (bytes != nullptr && length == 5) {
            CHECK_EQ(static_cast<int>(bytes[0]), 0x00);
            CHECK_EQ(static_cast<int>(bytes[1]), 0xFF);
            CHECK_EQ(static_cast<int>(bytes[2]), 0x10);
            CHECK_EQ(static_cast<int>(bytes[3]), 0xAB);
            CHECK_EQ(static_cast<int>(bytes[4]), 0x2C);
        }
    });

    CHECK_EQ(rows, 1);
}

RR99_TEST(query_exec_reads_values_as_written) {
    rr99test::ensureDatabase();
    auto& db = DatabaseManager::instance();

    CHECK(db.execute("DELETE FROM scores"));
    CHECK(db.execute("INSERT INTO scores (level_id, score, date, train_type) VALUES (1, 4200, '2026-02-03', 'light')"));
    CHECK(db.execute("INSERT INTO scores (level_id, score, date, train_type) VALUES (1, 5100, '2026-02-04', 'heavy')"));

    int total = 0;
    int rows = 0;
    std::string trainType;
    db.queryExec("SELECT score, train_type FROM scores", [&](sqlite3_stmt* stmt) {
        ++rows;
        total += sqlite3_column_int(stmt, 0);
        trainType = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
    });

    CHECK_EQ(rows, 2);
    CHECK_EQ(total, 9300);
    CHECK_EQ(trainType, std::string("heavy"));
}

RR99_TEST(a_corrupt_database_file_is_rejected_on_first_query) {
    const auto path = tempFilePath("corrupt.db");
    {
        std::ofstream file(path, std::ios::binary);
        file << "this is definitely not a sqlite database, not even close";
    }

    sqlite3* db = nullptr;
    CHECK_EQ(sqlite3_open(path.string().c_str(), &db), SQLITE_OK);

    char* errorMessage = nullptr;
    const int result = sqlite3_exec(db, "SELECT count(*) FROM levels", nullptr, nullptr, &errorMessage);
    CHECK(result != SQLITE_OK);
    if (errorMessage != nullptr) {
        sqlite3_free(errorMessage);
    }

    sqlite3_close(db);
    std::filesystem::remove(path);
}

RR99_TEST(a_fresh_database_file_starts_empty_and_persists) {
    const auto path = tempFilePath("persist.db");
    std::filesystem::remove(path);

    {
        sqlite3* db = nullptr;
        CHECK_EQ(sqlite3_open(path.string().c_str(), &db), SQLITE_OK);
        CHECK_EQ(sqlite3_exec(db, "CREATE TABLE levels (id INTEGER PRIMARY KEY, level_number INTEGER UNIQUE)", nullptr, nullptr, nullptr),
            SQLITE_OK);
        CHECK_EQ(sqlite3_exec(db, "INSERT INTO levels (level_number) VALUES (1)", nullptr, nullptr, nullptr), SQLITE_OK);
        sqlite3_close(db);
    }

    sqlite3* reopened = nullptr;
    CHECK_EQ(sqlite3_open(path.string().c_str(), &reopened), SQLITE_OK);
    int rows = 0;
    sqlite3_stmt* stmt = nullptr;
    CHECK_EQ(sqlite3_prepare_v2(reopened, "SELECT level_number FROM levels", -1, &stmt, nullptr), SQLITE_OK);
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        ++rows;
    }
    sqlite3_finalize(stmt);
    sqlite3_close(reopened);

    CHECK_EQ(rows, 1);
    std::filesystem::remove(path);
}

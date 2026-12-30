#pragma once

#include <sqlite3.h>
#include <stdexcept>
#include <string>

namespace attendance {

// For fixed SQL such as schema setup. Bind user input with Statement instead.
inline void execute(sqlite3* db, const std::string& sql) {
    if (sqlite3_exec(db, sql.c_str(), nullptr, nullptr, nullptr) != SQLITE_OK)
        throw std::runtime_error(std::string("SQL execution failed: ") + sqlite3_errmsg(db));
}

// A group of writes either finishes together or rolls back on an error.
class Transaction {
    sqlite3* db;
    bool saved = false;
public:
    explicit Transaction(sqlite3* connection) : db(connection) { execute(db, "BEGIN IMMEDIATE"); }
    void commit() {
        execute(db, "COMMIT");
        saved = true;
    }
    ~Transaction() {
        if (!saved) sqlite3_exec(db, "ROLLBACK", nullptr, nullptr, nullptr);
    }
};

class Statement {
public:
    Statement(sqlite3* db, const char* sql) : db_(db) {
        if (sqlite3_prepare_v2(db_, sql, -1, &stmt_, nullptr) != SQLITE_OK)
            throw std::runtime_error(std::string("SQL prepare failed: ") + sqlite3_errmsg(db_));
    }

    ~Statement() { sqlite3_finalize(stmt_); }
    Statement(const Statement&) = delete;
    Statement& operator=(const Statement&) = delete;

    sqlite3_stmt* get() const { return stmt_; }

    void bindInt(int index, long long value) {
        if (sqlite3_bind_int64(stmt_, index, value) != SQLITE_OK)
            throw std::runtime_error("Failed to bind integer parameter");
    }

    void bindText(int index, const std::string& value) {
        if (sqlite3_bind_text(stmt_, index, value.c_str(), -1, SQLITE_TRANSIENT) != SQLITE_OK)
            throw std::runtime_error("Failed to bind text parameter");
    }

    int step(const char* constraintMessage = nullptr) {
        const int result = sqlite3_step(stmt_);
        if (constraintMessage && result == SQLITE_CONSTRAINT)
            throw std::invalid_argument(constraintMessage);
        if (result != SQLITE_DONE && result != SQLITE_ROW)
            throw std::runtime_error(std::string("SQL query failed: ") + sqlite3_errmsg(db_));
        return result;
    }

private:
    sqlite3* db_;
    sqlite3_stmt* stmt_ = nullptr;
};

inline std::string columnText(sqlite3_stmt* stmt, int index) {
    const unsigned char* text = sqlite3_column_text(stmt, index);
    return text ? reinterpret_cast<const char*>(text) : "";
}

} // namespace attendance

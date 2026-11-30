#include "database.hpp"

#include <filesystem>
#include <stdexcept>

namespace bankos {
Database::Database(const std::string& path) {
    const auto parent = std::filesystem::path(path).parent_path();
    if (!parent.empty()) std::filesystem::create_directories(parent);
    if (sqlite3_open_v2(path.c_str(), &db_, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX, nullptr) != SQLITE_OK) {
        const std::string error = db_ ? sqlite3_errmsg(db_) : "unknown SQLite error";
        if (db_) sqlite3_close(db_);
        db_ = nullptr;
        throw std::runtime_error("SQLite open failed: " + error);
    }
    sqlite3_busy_timeout(db_, 5000);
    exec("PRAGMA foreign_keys=ON;");
    exec("PRAGMA synchronous=FULL;");
}
Database::~Database() {
    if (db_) sqlite3_close(db_);
}
void Database::exec(const std::string& sql) {
    char* error = nullptr;
    if (sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &error) != SQLITE_OK) {
        std::string message = error ? error : sqlite3_errmsg(db_);
        sqlite3_free(error);
        throw std::runtime_error("SQLite error: " + message);
    }
}

void initialize_database(const std::string& path) {
    Database db(path);
    db.exec("PRAGMA journal_mode=WAL;");
    db.exec(R"SQL(
      CREATE TABLE IF NOT EXISTS accounts (
        account_id TEXT PRIMARY KEY,
        pin TEXT NOT NULL,
        balance INTEGER NOT NULL CHECK(balance >= 0),
        created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP
      );
      CREATE TABLE IF NOT EXISTS atm_cash (
        atm_id TEXT PRIMARY KEY,
        cash_balance INTEGER NOT NULL CHECK(cash_balance >= 0)
      );
      CREATE TABLE IF NOT EXISTS transactions (
        tx_id TEXT PRIMARY KEY,
        atm_id TEXT NOT NULL,
        type TEXT NOT NULL,
        from_account TEXT,
        to_account TEXT,
        amount INTEGER NOT NULL,
        status TEXT NOT NULL,
        message TEXT NOT NULL,
        created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP
      );
      CREATE INDEX IF NOT EXISTS idx_transactions_from ON transactions(from_account, created_at);
      CREATE INDEX IF NOT EXISTS idx_transactions_to ON transactions(to_account, created_at);
    )SQL");

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db.get(), "SELECT COUNT(*) FROM accounts", -1, &stmt, nullptr) != SQLITE_OK)
        throw std::runtime_error(sqlite3_errmsg(db.get()));
    int count = 0;
    if (sqlite3_step(stmt) == SQLITE_ROW) count = sqlite3_column_int(stmt, 0);
    sqlite3_finalize(stmt);
    if (count == 0) {
        db.exec("INSERT INTO accounts(account_id,pin,balance) VALUES ('1001','1111',10000),('1002','2222',5000),('1003','3333',20000);");
    }
    db.exec("INSERT OR IGNORE INTO atm_cash(atm_id,cash_balance) VALUES ('ATM01',50000),('ATM02',50000),('ATM03',50000);");
}
}

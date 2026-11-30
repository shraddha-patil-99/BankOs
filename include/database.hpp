#pragma once

#include <sqlite3.h>
#include <string>

namespace bankos {
class Database {
public:
    explicit Database(const std::string& path);
    ~Database();
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;
    sqlite3* get() const { return db_; }
    void exec(const std::string& sql);
private:
    sqlite3* db_{nullptr};
};
void initialize_database(const std::string& path);
}

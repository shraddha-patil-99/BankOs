#include "bank_service.hpp"
#include "database.hpp"
#include "protocol.hpp"

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <charconv>
#include <sstream>
#include <stdexcept>
#include <thread>

namespace bankos {
namespace {
class Statement {
public:
    Statement(sqlite3* db, const std::string& sql) : db_(db) {
        if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt_, nullptr) != SQLITE_OK)
            throw std::runtime_error(sqlite3_errmsg(db_));
    }
    ~Statement() { if (stmt_) sqlite3_finalize(stmt_); }
    sqlite3_stmt* get() const { return stmt_; }
    void text(int i, const std::string& v) { sqlite3_bind_text(stmt_, i, v.c_str(), -1, SQLITE_TRANSIENT); }
    void integer(int i, long long v) { sqlite3_bind_int64(stmt_, i, v); }
    int step() { const int rc = sqlite3_step(stmt_); if (rc != SQLITE_ROW && rc != SQLITE_DONE) throw std::runtime_error(sqlite3_errmsg(db_)); return rc; }
private:
    sqlite3* db_{};
    sqlite3_stmt* stmt_{};
};
class SqlTransaction {
public:
    explicit SqlTransaction(Database& db) : db_(db) { db_.exec("BEGIN IMMEDIATE;"); }
    ~SqlTransaction() { if (!finished_) { try { db_.exec("ROLLBACK;"); } catch (...) {} } }
    void commit() { db_.exec("COMMIT;"); finished_ = true; }
private:
    Database& db_;
    bool finished_{false};
};
long long number(const std::string& value) {
    long long result = 0;
    const auto* begin = value.data();
    const auto* end = begin + value.size();
    const auto parsed = std::from_chars(begin, end, result);
    if (parsed.ec != std::errc{} || parsed.ptr != end) throw std::runtime_error("Amount must be a whole number");
    return result;
}
std::string column_text(sqlite3_stmt* stmt, int column) {
    const auto* value = sqlite3_column_text(stmt, column);
    return value ? reinterpret_cast<const char*>(value) : "";
}
std::string ok(const std::string& message) { return "OK|" + clean_field(message); }
std::string error(const std::string& message) { return "ERR|" + clean_field(message); }
bool verify_pin(sqlite3* db, const std::string& account, const std::string& pin) {
    Statement q(db, "SELECT pin FROM accounts WHERE account_id=?");
    q.text(1, account);
    if (q.step() != SQLITE_ROW) return false;
    return column_text(q.get(), 0) == pin;
}
long long account_balance(sqlite3* db, const std::string& account) {
    Statement q(db, "SELECT balance FROM accounts WHERE account_id=?");
    q.text(1, account);
    if (q.step() != SQLITE_ROW) throw std::runtime_error("Account does not exist");
    return sqlite3_column_int64(q.get(), 0);
}
void set_balance(sqlite3* db, const std::string& account, long long amount) {
    Statement q(db, "UPDATE accounts SET balance=? WHERE account_id=?");
    q.integer(1, amount); q.text(2, account); q.step();
}
long long atm_balance(sqlite3* db, const std::string& atm) {
    Statement q(db, "SELECT cash_balance FROM atm_cash WHERE atm_id=?");
    q.text(1, atm);
    if (q.step() != SQLITE_ROW) throw std::runtime_error("Unknown ATM");
    return sqlite3_column_int64(q.get(), 0);
}
void set_atm_balance(sqlite3* db, const std::string& atm, long long amount) {
    Statement q(db, "UPDATE atm_cash SET cash_balance=? WHERE atm_id=?");
    q.integer(1, amount); q.text(2, atm); q.step();
}
void insert_transaction(sqlite3* db, const std::string& txid, const std::string& atm,
                        const std::string& type, const std::string& from, const std::string& to,
                        long long amount, const std::string& status, const std::string& message) {
    Statement q(db, "INSERT INTO transactions(tx_id,atm_id,type,from_account,to_account,amount,status,message) VALUES(?,?,?,?,?,?,?,?)");
    q.text(1,txid); q.text(2,atm); q.text(3,type); q.text(4,from); q.text(5,to);
    q.integer(6,amount); q.text(7,status); q.text(8,message); q.step();
}
struct SemaphoreGuard {
    explicit SemaphoreGuard(sem_t* s) : sem(s) {
        while (sem_wait(sem) == -1) {
            if (errno == EINTR) continue;
            throw std::runtime_error("Could not acquire ATM cash-dispensing slot");
        }
        acquired = true;
    }
    ~SemaphoreGuard() { if (acquired) sem_post(sem); }
    sem_t* sem;
    bool acquired{false};
};
}

std::vector<std::unique_lock<std::mutex>> AccountLockManager::lock_accounts(std::vector<std::string> ids) {
    std::sort(ids.begin(), ids.end());
    ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
    std::vector<std::shared_ptr<std::mutex>> mutexes;
    {
        std::lock_guard<std::mutex> guard(map_mutex_);
        for (const auto& id : ids) {
            auto& ptr = locks_[id];
            if (!ptr) ptr = std::make_shared<std::mutex>();
            mutexes.push_back(ptr);
        }
    }
    std::vector<std::unique_lock<std::mutex>> held;
    held.reserve(mutexes.size());
    for (auto& m : mutexes) held.emplace_back(*m);
    return held;
}

BankService::BankService(std::string db_path, std::string audit_path, std::atomic<bool>& stop_flag)
    : path_db_(std::move(db_path)), stop_flag_(stop_flag), audit_(std::move(audit_path)) {
    if (sem_init(&dispenser_slots_, 0, 2) != 0) throw std::runtime_error("Could not initialize ATM semaphore");
}
BankService::~BankService() { sem_destroy(&dispenser_slots_); }

std::string BankService::handle(const std::string& request) {
    try {
        const auto f = split(request, '|');
        if (f.empty()) return error("Empty request");
        if (f[0] == "PING") return ok("BankOS server is running");
        if (f[0] == "STOP") { stop_flag_ = true; return ok("Server shutdown requested"); }
        if (f[0] == "BALANCE") return balance(f);
        if (f[0] == "HISTORY") return history(f);
        if (f[0] == "WITHDRAW" || f[0] == "DEPOSIT" || f[0] == "TRANSFER") return process_money(f);
        if (f[0] == "CREATE") return create_account(f);
        if (f[0] == "ACCOUNTS") return list_accounts();
        if (f[0] == "ATM_CASH") return atm_cash(f);
        if (f[0] == "REFILL") return refill_atm(f);
        return error("Unknown command");
    } catch (const std::exception& e) {
        return error(e.what());
    }
}

std::string BankService::balance(const std::vector<std::string>& f) {
    if (f.size() != 3) return error("Usage: BALANCE|account|pin");
    Database db(path_db_);
    if (!verify_pin(db.get(), f[1], f[2])) return error("Invalid account ID or PIN");
    return ok("Balance for account " + f[1] + ": Rs " + std::to_string(account_balance(db.get(), f[1])));
}

std::string BankService::history(const std::vector<std::string>& f) {
    if (f.size() != 3) return error("Usage: HISTORY|account|pin");
    Database db(path_db_);
    if (!verify_pin(db.get(), f[1], f[2])) return error("Invalid account ID or PIN");
    Statement q(db.get(), "SELECT tx_id,type,amount,status,created_at FROM transactions WHERE from_account=? OR to_account=? ORDER BY rowid DESC LIMIT 20");
    q.text(1, f[1]); q.text(2, f[1]);
    std::ostringstream out; out << "History for " << f[1];
    bool any = false;
    while (q.step() == SQLITE_ROW) {
        any = true;
        out << " ; " << column_text(q.get(),0) << " / " << column_text(q.get(),1)
            << " / Rs " << sqlite3_column_int64(q.get(),2) << " / " << column_text(q.get(),3)
            << " / " << column_text(q.get(),4);
    }
    if (!any) out << "\nNo transactions yet";
    return ok(out.str());
}

std::string BankService::process_money(const std::vector<std::string>& f) {
    const std::string type = f[0];
    const std::size_t expected = type == "TRANSFER" ? 7 : 6;
    if (f.size() != expected) return error("Invalid transaction fields");
    const std::string from = f[1], pin = f[2];
    const std::string to = type == "TRANSFER" ? f[3] : "";
    const std::size_t amount_index = type == "TRANSFER" ? 4 : 3;
    const std::size_t atm_index = type == "TRANSFER" ? 5 : 4;
    const std::size_t tx_index = type == "TRANSFER" ? 6 : 5;
    const long long amount = number(f[amount_index]);
    const std::string atm = f[atm_index], txid = f[tx_index];
    if (amount <= 0 || amount > 1000000000LL) return error("Amount must be between Rs 1 and Rs 1,000,000,000");
    if (from.empty() || pin.empty() || atm.empty() || txid.empty()) return error("Missing transaction information");
    if (type == "TRANSFER" && (to.empty() || to == from)) return error("Choose a different destination account");

    auto account_locks = locks_.lock_accounts(type == "TRANSFER" ? std::vector<std::string>{from,to} : std::vector<std::string>{from});
    std::unique_ptr<SemaphoreGuard> cash_guard;
    if (type == "WITHDRAW") {
        cash_guard = std::make_unique<SemaphoreGuard>(&dispenser_slots_);
        std::this_thread::sleep_for(std::chrono::milliseconds(50)); // represent the physical dispense window
    }

    Database db(path_db_);
    SqlTransaction transaction(db);
    {
        Statement existing(db.get(), "SELECT status,message FROM transactions WHERE tx_id=?");
        existing.text(1, txid);
        if (existing.step() == SQLITE_ROW) {
            const std::string prior_status = column_text(existing.get(),0);
            const std::string prior_message = column_text(existing.get(),1);
            transaction.commit();
            return ok("Duplicate request ignored; previous status: " + prior_status + "; " + prior_message);
        }
    }
    if (!verify_pin(db.get(), from, pin)) return error("Invalid account ID or PIN");
    const long long current = account_balance(db.get(), from);
    if (type == "WITHDRAW") {
        if (current < amount) return error("Insufficient account balance");
        const long long cash = atm_balance(db.get(), atm);
        if (cash < amount) return error("ATM has insufficient cash; choose another ATM");
        set_balance(db.get(), from, current - amount);
        set_atm_balance(db.get(), atm, cash - amount);
    } else if (type == "DEPOSIT") {
        set_balance(db.get(), from, current + amount);
        const long long cash = atm_balance(db.get(), atm);
        set_atm_balance(db.get(), atm, cash + amount);
    } else {
        if (current < amount) return error("Insufficient account balance");
        const long long destination = account_balance(db.get(), to);
        set_balance(db.get(), from, current - amount);
        set_balance(db.get(), to, destination + amount);
    }
    insert_transaction(db.get(), txid, atm, type, from, to, amount, "SUCCESS", "Transaction completed");
    transaction.commit();
    audit_.push(txid + " | " + type + " | from=" + from + " | to=" + to + " | amount=" + std::to_string(amount) + " | SUCCESS");
    return ok("Transaction successful. ID: " + txid + ". New balance: Rs " + std::to_string(account_balance(db.get(), from)));
}

std::string BankService::create_account(const std::vector<std::string>& f) {
    if (f.size() != 4) return error("Usage: CREATE|account|pin|opening_balance");
    if (f[1].empty() || f[2].size() < 4 || f[2].size() > 8) return error("Account ID required; PIN must have 4 to 8 digits");
    for (char c : f[2]) if (c < '0' || c > '9') return error("PIN must contain digits only");
    const auto amount = number(f[3]);
    if (amount < 0) return error("Opening balance cannot be negative");
    Database db(path_db_);
    Statement q(db.get(), "INSERT INTO accounts(account_id,pin,balance) VALUES(?,?,?)");
    q.text(1,f[1]); q.text(2,f[2]); q.integer(3,amount);
    q.step();
    audit_.push("ACCOUNT CREATED | " + f[1] + " | opening balance=" + std::to_string(amount));
    return ok("Account " + f[1] + " created with balance Rs " + std::to_string(amount));
}

std::string BankService::list_accounts() {
    Database db(path_db_);
    Statement q(db.get(), "SELECT account_id,balance FROM accounts ORDER BY account_id");
    std::ostringstream out; out << "Accounts";
    while (q.step() == SQLITE_ROW) out << "\n" << column_text(q.get(),0) << " | Rs " << sqlite3_column_int64(q.get(),1);
    return ok(out.str());
}
std::string BankService::atm_cash(const std::vector<std::string>& f) {
    if (f.size() != 2) return error("Usage: ATM_CASH|atm_id");
    Database db(path_db_);
    return ok("ATM " + f[1] + " cash: Rs " + std::to_string(atm_balance(db.get(), f[1])));
}
std::string BankService::refill_atm(const std::vector<std::string>& f) {
    if (f.size() != 3) return error("Usage: REFILL|atm_id|amount");
    const long long amount = number(f[2]);
    if (amount <= 0) return error("Refill amount must be positive");
    Database db(path_db_);
    SqlTransaction tx(db);
    const long long old = atm_balance(db.get(), f[1]);
    set_atm_balance(db.get(), f[1], old + amount);
    tx.commit();
    audit_.push("ATM REFILL | " + f[1] + " | amount=" + std::to_string(amount));
    return ok("ATM " + f[1] + " refilled. New cash: Rs " + std::to_string(old + amount));
}
}

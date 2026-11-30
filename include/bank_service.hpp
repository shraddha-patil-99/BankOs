#pragma once

#include "audit_logger.hpp"

#include <atomic>
#include <memory>
#include <mutex>
#include <semaphore.h>
#include <string>
#include <unordered_map>
#include <vector>

namespace bankos {
class AccountLockManager {
public:
    std::vector<std::unique_lock<std::mutex>> lock_accounts(std::vector<std::string> ids);
private:
    std::mutex map_mutex_;
    std::unordered_map<std::string, std::shared_ptr<std::mutex>> locks_;
};

class BankService {
public:
    BankService(std::string db_path, std::string audit_path, std::atomic<bool>& stop_flag);
    ~BankService();
    std::string handle(const std::string& request);
private:
    std::string process_money(const std::vector<std::string>& fields);
    std::string balance(const std::vector<std::string>& fields);
    std::string history(const std::vector<std::string>& fields);
    std::string create_account(const std::vector<std::string>& fields);
    std::string list_accounts();
    std::string atm_cash(const std::vector<std::string>& fields);
    std::string refill_atm(const std::vector<std::string>& fields);
    std::string path_db_;
    std::atomic<bool>& stop_flag_;
    AccountLockManager locks_;
    sem_t dispenser_slots_{};
    AuditLogger audit_;
};
}

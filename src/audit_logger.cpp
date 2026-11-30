#include "audit_logger.hpp"

#include <filesystem>
#include <fstream>

namespace bankos {
AuditLogger::AuditLogger(std::string path) : path_(std::move(path)), thread_(&AuditLogger::run, this) {}
AuditLogger::~AuditLogger() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stopping_ = true;
    }
    ready_.notify_one();
    if (thread_.joinable()) thread_.join();
}
void AuditLogger::push(std::string message) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        queue_.push(std::move(message));
    }
    ready_.notify_one();
}
void AuditLogger::run() {
    const auto parent = std::filesystem::path(path_).parent_path();
    if (!parent.empty()) std::filesystem::create_directories(parent);
    std::ofstream out(path_, std::ios::app);
    while (true) {
        std::string item;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            ready_.wait(lock, [this] { return stopping_ || !queue_.empty(); });
            if (queue_.empty() && stopping_) break;
            item = std::move(queue_.front());
            queue_.pop();
        }
        if (out) {
            out << item << '\n';
            out.flush();
        }
    }
}
}

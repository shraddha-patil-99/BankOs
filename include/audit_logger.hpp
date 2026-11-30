#pragma once

#include <condition_variable>
#include <mutex>
#include <queue>
#include <string>
#include <thread>

namespace bankos {
class AuditLogger {
public:
    explicit AuditLogger(std::string path);
    ~AuditLogger();
    void push(std::string message);
private:
    void run();
    std::string path_;
    std::mutex mutex_;
    std::condition_variable ready_;
    std::queue<std::string> queue_;
    bool stopping_{false};
    std::thread thread_;
};
}

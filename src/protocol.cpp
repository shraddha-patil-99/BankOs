#include "protocol.hpp"

#include <chrono>
#include <cstdlib>
#include <stdexcept>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

namespace bankos {
std::vector<std::string> split(const std::string& input, char delimiter) {
    std::vector<std::string> result;
    std::string current;
    for (char c : input) {
        if (c == delimiter) {
            result.push_back(current);
            current.clear();
        } else {
            current.push_back(c);
        }
    }
    result.push_back(current);
    return result;
}

std::string join(const std::vector<std::string>& parts, char delimiter) {
    std::string result;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (i) result.push_back(delimiter);
        result += parts[i];
    }
    return result;
}

std::string make_transaction_id(const std::string& atm_id) {
    static unsigned long long counter = 0;
    const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
    return atm_id + "-" + std::to_string(now) + "-" + std::to_string(++counter);
}

std::string socket_path() {
    const char* value = std::getenv("BANKOS_SOCKET");
    return value ? value : "data/bankos.sock";
}
std::string database_path() {
    const char* value = std::getenv("BANKOS_DB");
    return value ? value : "data/bankos.db";
}
std::string audit_path() {
    const char* value = std::getenv("BANKOS_AUDIT");
    return value ? value : "logs/audit.log";
}

std::string clean_field(std::string value) {
    for (char& c : value) {
        if (c == '|') c = '_';
        else if (c == '\n' || c == '\r') c = ' ';
    }
    return value;
}

std::string send_request(const std::string& request) {
    const std::string path = socket_path();
    if (path.size() >= sizeof(sockaddr_un::sun_path)) {
        throw std::runtime_error("Socket path is too long: " + path);
    }
    const int fd = ::socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) throw std::runtime_error("Could not create socket");

    sockaddr_un address{};
    address.sun_family = AF_UNIX;
    std::snprintf(address.sun_path, sizeof(address.sun_path), "%s", path.c_str());
    if (::connect(fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) < 0) {
        ::close(fd);
        throw std::runtime_error("Cannot connect to BankOS server. Is it running? Start it with ./scripts/start.sh");
    }

    std::string payload = request + "\n";
    std::size_t sent = 0;
    while (sent < payload.size()) {
        const ssize_t n = ::send(fd, payload.data() + sent, payload.size() - sent, 0);
        if (n <= 0) {
            ::close(fd);
            throw std::runtime_error("Failed to send request to server");
        }
        sent += static_cast<std::size_t>(n);
    }

    std::string response;
    char buffer[1024];
    while (response.find('\n') == std::string::npos) {
        const ssize_t n = ::recv(fd, buffer, sizeof(buffer), 0);
        if (n <= 0) break;
        response.append(buffer, static_cast<std::size_t>(n));
        if (response.size() > 65536) break;
    }
    ::close(fd);
    const auto newline = response.find('\n');
    if (newline != std::string::npos) response.resize(newline);
    if (response.empty()) throw std::runtime_error("Server closed the connection without a response");
    return response;
}
}

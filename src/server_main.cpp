#include "audit_logger.hpp"
#include "bank_service.hpp"
#include "database.hpp"
#include "protocol.hpp"

#include <atomic>
#include <cerrno>
#include <csignal>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <poll.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <thread>
#include <unistd.h>
#include <vector>

namespace {
std::atomic<bool> stopping{false};
void on_signal(int) { stopping.store(true); }
void handle_client(int fd, bankos::BankService& service) {
    std::string request;
    char buffer[1024];
    while (request.find('\n') == std::string::npos && request.size() < 16384) {
        const ssize_t n = ::recv(fd, buffer, sizeof(buffer), 0);
        if (n <= 0) break;
        request.append(buffer, static_cast<std::size_t>(n));
    }
    const auto newline = request.find('\n');
    if (newline != std::string::npos) request.resize(newline);
    std::string response = service.handle(request) + "\n";
    std::size_t sent = 0;
    while (sent < response.size()) {
        const ssize_t n = ::send(fd, response.data() + sent, response.size() - sent, MSG_NOSIGNAL);
        if (n <= 0) break;
        sent += static_cast<std::size_t>(n);
    }
    ::close(fd);
}
}

int main(int argc, char** argv) {
    std::string sock = bankos::socket_path();
    std::string db = bankos::database_path();
    std::string audit = bankos::audit_path();
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--socket" && i + 1 < argc) sock = argv[++i];
        else if (arg == "--db" && i + 1 < argc) db = argv[++i];
        else if (arg == "--audit" && i + 1 < argc) audit = argv[++i];
        else if (arg == "--help") {
            std::cout << "Usage: bank-server [--socket PATH] [--db PATH] [--audit PATH]\n";
            return 0;
        } else {
            std::cerr << "Unknown option: " << arg << '\n';
            return 2;
        }
    }
    try {
        const auto socket_parent = std::filesystem::path(sock).parent_path();
        if (!socket_parent.empty()) std::filesystem::create_directories(socket_parent);
        std::filesystem::create_directories(std::filesystem::path(audit).parent_path().empty() ? "." : std::filesystem::path(audit).parent_path());
        bankos::initialize_database(db);

        const int server_fd = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
        if (server_fd < 0) throw std::runtime_error("Could not create server socket");
        sockaddr_un address{};
        address.sun_family = AF_UNIX;
        if (sock.size() >= sizeof(address.sun_path)) throw std::runtime_error("Socket path is too long");
        std::snprintf(address.sun_path, sizeof(address.sun_path), "%s", sock.c_str());
        ::unlink(sock.c_str());
        if (::bind(server_fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) < 0) {
            const std::string why = std::strerror(errno); ::close(server_fd);
            throw std::runtime_error("Could not bind socket: " + why);
        }
        ::chmod(sock.c_str(), 0600);
        if (::listen(server_fd, 32) < 0) { ::close(server_fd); throw std::runtime_error("Could not listen on socket"); }

        std::signal(SIGINT, on_signal);
        std::signal(SIGTERM, on_signal);
        std::signal(SIGPIPE, SIG_IGN);
        bankos::BankService service(db, audit, stopping);
        std::vector<std::thread> clients;
        std::cout << "BankOS server is running.\n"
                  << "Socket: " << sock << "\nDatabase: " << db
                  << "\nDemo accounts: 1001 / PIN 1111, 1002 / PIN 2222, 1003 / PIN 3333\n"
                  << "Press Ctrl+C or run './build/bankctl stop' to stop.\n" << std::flush;

        while (!stopping.load()) {
            pollfd pfd{server_fd, POLLIN, 0};
            const int ready = ::poll(&pfd, 1, 250);
            if (ready < 0) { if (errno == EINTR) continue; break; }
            if (ready == 0 || !(pfd.revents & POLLIN)) continue;
            const int client_fd = ::accept4(server_fd, nullptr, nullptr, SOCK_CLOEXEC);
            if (client_fd < 0) { if (errno == EINTR) continue; if (stopping.load()) break; continue; }
            clients.emplace_back(handle_client, client_fd, std::ref(service));
        }
        ::close(server_fd);
        for (auto& thread : clients) if (thread.joinable()) thread.join();
        ::unlink(sock.c_str());
        std::cout << "BankOS server stopped cleanly.\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "BankOS server error: " << e.what() << '\n';
        return 1;
    }
}

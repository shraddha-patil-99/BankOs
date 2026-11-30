#include "protocol.hpp"

#include <iostream>
#include <string>
#include <vector>

namespace {
void usage() {
    std::cout << R"TXT(BankOS Admin Commands

  ./build/bankctl ping
  ./build/bankctl accounts
  ./build/bankctl create-account ACCOUNT_ID PIN OPENING_BALANCE
  ./build/bankctl cash ATM_ID
  ./build/bankctl refill ATM_ID AMOUNT
  ./build/bankctl history ACCOUNT_ID PIN
  ./build/bankctl stop

Demo accounts are created automatically on first start:
  1001 / PIN 1111 / Rs 10000
  1002 / PIN 2222 / Rs 5000
  1003 / PIN 3333 / Rs 20000
)TXT";
}
void show(const std::string& response) {
    const auto p = response.find('|');
    const bool success = response.rfind("OK|",0) == 0;
    std::cout << (success ? "SUCCESS: " : "ERROR: ")
              << (p == std::string::npos ? response : response.substr(p+1)) << '\n';
    if (!success) std::exit(1);
}
}
int main(int argc, char** argv) {
    if (argc < 2 || std::string(argv[1]) == "help" || std::string(argv[1]) == "--help") { usage(); return argc < 2 ? 0 : 0; }
    try {
        const std::string command = argv[1];
        std::string request;
        if (command == "ping" && argc == 2) request = "PING";
        else if (command == "accounts" && argc == 2) request = "ACCOUNTS";
        else if (command == "create-account" && argc == 5) request = "CREATE|" + bankos::clean_field(argv[2]) + "|" + argv[3] + "|" + argv[4];
        else if (command == "cash" && argc == 3) request = std::string("ATM_CASH|") + argv[2];
        else if (command == "refill" && argc == 4) request = std::string("REFILL|") + argv[2] + "|" + argv[3];
        else if (command == "history" && argc == 4) request = std::string("HISTORY|") + argv[2] + "|" + argv[3];
        else if (command == "stop" && argc == 2) request = "STOP";
        else { usage(); return 2; }
        show(bankos::send_request(request));
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}

#include "protocol.hpp"

#include <iostream>
#include <limits>
#include <string>

namespace {
std::string ask(const std::string& prompt) {
    std::cout << prompt;
    std::string value;
    std::getline(std::cin, value);
    return value;
}
long long ask_amount(const std::string& prompt) {
    while (true) {
        const std::string value = ask(prompt);
        try {
            std::size_t used = 0;
            const long long amount = std::stoll(value, &used);
            if (used == value.size() && amount > 0) return amount;
        } catch (...) {}
        std::cout << "Please enter a positive whole-number amount.\n";
    }
}
void print_response(const std::string& response) {
    const auto p = response.find('|');
    const bool success = response.rfind("OK|",0) == 0;
    std::cout << (success ? "\n[APPROVED] " : "\n[DECLINED] ")
              << (p == std::string::npos ? response : response.substr(p+1)) << "\n\n";
}
}
int main(int argc, char** argv) {
    std::string atm_id = "ATM01";
    if (argc == 3 && std::string(argv[1]) == "--id") atm_id = argv[2];
    else if (argc != 1) { std::cout << "Usage: ./build/bank-atm [--id ATM01]\n"; return 2; }
    try {
        std::cout << "====================================\n"
                  << "        BANKOS ATM TERMINAL          \n"
                  << "====================================\n"
                  << "ATM: " << atm_id << "\n\n";
        while (true) {
            const std::string account = ask("Account number (or Q to quit): ");
            if (account == "q" || account == "Q") break;
            const std::string pin = ask("PIN: ");
            const std::string check = bankos::send_request("BALANCE|" + account + "|" + pin);
            print_response(check);
            if (check.rfind("OK|",0) != 0) continue;
            bool logged_in = true;
            while (logged_in) {
                std::cout << "---------- ATM MENU ----------\n"
                          << "1. Check balance\n2. Withdraw cash\n3. Deposit cash\n"
                          << "4. Transfer money\n5. Transaction history\n6. Logout\n";
                const std::string choice = ask("Choose an option: ");
                std::string request;
                if (choice == "1") request = "BALANCE|" + account + "|" + pin;
                else if (choice == "2") {
                    const auto amount = ask_amount("Amount to withdraw (Rs): ");
                    request = "WITHDRAW|" + account + "|" + pin + "|" + std::to_string(amount) + "|" + atm_id + "|" + bankos::make_transaction_id(atm_id);
                } else if (choice == "3") {
                    const auto amount = ask_amount("Amount to deposit (Rs): ");
                    request = "DEPOSIT|" + account + "|" + pin + "|" + std::to_string(amount) + "|" + atm_id + "|" + bankos::make_transaction_id(atm_id);
                } else if (choice == "4") {
                    const auto destination = ask("Destination account: ");
                    const auto amount = ask_amount("Amount to transfer (Rs): ");
                    request = "TRANSFER|" + account + "|" + pin + "|" + destination + "|" + std::to_string(amount) + "|" + atm_id + "|" + bankos::make_transaction_id(atm_id);
                } else if (choice == "5") request = "HISTORY|" + account + "|" + pin;
                else if (choice == "6") { logged_in = false; continue; }
                else { std::cout << "Please choose 1 to 6.\n"; continue; }
                print_response(bankos::send_request(request));
            }
        }
        std::cout << "Thank you for using BankOS.\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "ATM error: " << e.what() << '\n';
        return 1;
    }
}

#pragma once

#include <string>
#include <vector>

namespace bankos {
std::vector<std::string> split(const std::string& input, char delimiter);
std::string join(const std::vector<std::string>& parts, char delimiter);
std::string make_transaction_id(const std::string& atm_id);
std::string socket_path();
std::string database_path();
std::string audit_path();
std::string send_request(const std::string& request);
std::string clean_field(std::string value);
}

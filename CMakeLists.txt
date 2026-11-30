cmake_minimum_required(VERSION 3.16)
project(BankOS VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)
find_package(SQLite3 REQUIRED)

add_library(bankos_core
    src/bank_service.cpp
    src/database.cpp
    src/audit_logger.cpp
    src/protocol.cpp
)
target_include_directories(bankos_core PUBLIC include)
target_link_libraries(bankos_core PUBLIC SQLite::SQLite3 Threads::Threads)
target_compile_options(bankos_core PRIVATE -Wall -Wextra -Wpedantic)

add_executable(bank-server src/server_main.cpp)
target_link_libraries(bank-server PRIVATE bankos_core)

add_executable(bank-atm src/atm_main.cpp)
target_link_libraries(bank-atm PRIVATE bankos_core)

add_executable(bankctl src/bankctl_main.cpp)
target_link_libraries(bankctl PRIVATE bankos_core)

include(CTest)
if(BUILD_TESTING)
  find_package(Python3 COMPONENTS Interpreter REQUIRED)
  add_test(NAME bankos-integration
           COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/integration_test.py
                   --server $<TARGET_FILE:bank-server>
                   --ctl $<TARGET_FILE:bankctl>
                   --source ${CMAKE_SOURCE_DIR})
  set_tests_properties(bankos-integration PROPERTIES TIMEOUT 45)
endif()

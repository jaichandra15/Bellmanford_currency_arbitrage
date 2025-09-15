cmake_minimum_required(VERSION 3.10)
project(CurrencyArbitrageBot)

set(CMAKE_CXX_STANDARD 17)

# Find required packages
find_package(CURL REQUIRED)
find_package(nlohmann_json REQUIRED)

include_directories(include)

add_executable(arbitrage_bot
    src/main.cpp
    src/websocket_handler.cpp
    src/bellman_ford.cpp
    src/graph.cpp
    src/trade_executor.cpp
    src/logger.cpp
)

target_link_libraries(arbitrage_bot CURL::libcurl nlohmann_json::nlohmann_json)

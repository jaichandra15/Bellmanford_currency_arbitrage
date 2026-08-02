cmake_minimum_required(VERSION 3.10)
project(CurrencyArbitrageBot)

set(CMAKE_CXX_STANDARD 17)

# Find required packages
find_package(CURL REQUIRED)
find_package(nlohmann_json REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(LWS REQUIRED libwebsockets)

include_directories(include)

add_executable(arbitrage_bot
    src/main.cpp
    src/websocket_handler.cpp
    src/bellman_ford.cpp
    src/graph.cpp
    src/trade_executor.cpp
    src/logger.cpp
    src/web_server.cpp
)

target_link_libraries(arbitrage_bot 
    CURL::libcurl 
    nlohmann_json::nlohmann_json
    ${LWS_LIBRARIES}
)
target_include_directories(arbitrage_bot PRIVATE ${LWS_INCLUDE_DIRS})
target_compile_options(arbitrage_bot PRIVATE ${LWS_CFLAGS_OTHER})
target_link_directories(arbitrage_bot PRIVATE ${LWS_LIBRARY_DIRS})

cmake_minimum_required(VERSION 3.10)
project(CurrencyArbitrageBot)

set(CMAKE_CXX_STANDARD 17)

# Find required packages
find_package(CURL REQUIRED)
find_package(nlohmann_json REQUIRED)
find_package(PkgConfig REQUIRED)
# Boost.Interprocess is header-only; we just need headers.
find_package(Boost REQUIRED)
pkg_check_modules(LWS REQUIRED libwebsockets)

include_directories(include ${Boost_INCLUDE_DIRS})

set(SHARED_SOURCES
    src/websocket_handler.cpp
    src/coinbase_client.cpp
    src/bellman_ford.cpp
    src/graph.cpp
    src/trade_executor.cpp
    src/logger.cpp
    src/web_server.cpp
    src/shared_memory_graph.cpp
)

add_executable(market_collector
    src/market_collector.cpp
    ${SHARED_SOURCES}
)

add_executable(arbitrage_detector
    src/main.cpp
    ${SHARED_SOURCES}
)

add_executable(system_monitor
    src/system_monitor.cpp
    ${SHARED_SOURCES}
)

foreach(target market_collector arbitrage_detector system_monitor)
    target_link_libraries(${target}
        CURL::libcurl
        nlohmann_json::nlohmann_json
        ${LWS_LIBRARIES}
    )
    target_include_directories(${target} PRIVATE ${LWS_INCLUDE_DIRS})
    target_compile_options(${target} PRIVATE ${LWS_CFLAGS_OTHER})
    target_link_directories(${target} PRIVATE ${LWS_LIBRARY_DIRS})
endforeach()

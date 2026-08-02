# Currency Arbitrage Bot

A distributed, real-time cryptocurrency arbitrage detection system. Connects to **Binance** and **Coinbase** WebSocket feeds, runs **Bellman-Ford** negative-cycle detection with exchange-fee integration, and monitors system health with a watchdog service.

## Architecture

```
┌──────────────────┐    shared memory     ┌─────────────────────┐
│ market_collector  │ ──────────────────▶  │  arbitrage_detector  │
│  (Binance + CB)  │    (ArbitrageGraph)  │  (Bellman-Ford + UI) │
└──────────────────┘          ▲            └─────────────────────┘
                              │
                    ┌─────────┴──────────┐
                    │   system_monitor    │
                    │   (Watchdog)        │
                    └────────────────────┘
```

| Process | Role |
|---|---|
| `market_collector` | Connects to Binance & Coinbase WebSockets, publishes graph snapshots to shared memory |
| `arbitrage_detector` | Reads snapshots, runs Bellman-Ford with fee-adjusted weights, renders CLI dashboard |
| `system_monitor` | Polls exchange heartbeats, logs CRITICAL errors if any feed goes silent |

## Features

- **Multi-Exchange**: Binance and Coinbase WebSocket streams
- **Fee-Adjusted Detection**: 0.1% per-hop fee baked into Bellman-Ford edge weights
- **Profit Validation**: Only flags cycles with > 0.05% net profit after fees
- **Stale Data Protection**: Skips edges not updated within 5 seconds
- **Trade Simulation**: Simulates $1000 USDT through detected cycles
- **Tick-to-Signal Latency**: Nanosecond-precision measurement from data write to cycle detection
- **CLI Dashboard**: Real-time terminal display of exchange status, best cycle, and average latency
- **Watchdog Service**: Independent health monitor with CRITICAL alerts
- **Cache-Line Alignment**: Shared-memory structs aligned to 64-byte boundaries
- **Lock Profiling**: Warns if interprocess mutex acquisition exceeds 1ms
- **Graceful Recovery**: Collectors can restart without corrupting shared memory

## Prerequisites

- macOS with Homebrew
- C++17 compiler (Clang or GCC)
- CMake 3.10+

## Installation

```bash
git clone <repository-url>
cd bellman_arbitrage

# Install dependencies
./install_dependencies.sh

# Build
mkdir -p build && cd build
cmake ..
make -j$(sysctl -n hw.ncpu)
```

## Usage

Start the three processes in separate terminals (or background them):

### Terminal 1 — Market Collector
```bash
cd build
./market_collector
```
Connects to Binance and Coinbase, subscribes to trading pairs, and publishes graph snapshots + heartbeats to shared memory every 100ms.

### Terminal 2 — Arbitrage Detector
```bash
cd build
./arbitrage_detector
```
Reads shared-memory snapshots, runs Bellman-Ford with fee-adjusted weights, and displays a live CLI dashboard showing:
- **Exchange Status** — ONLINE / STALE / DOWN with color indicators
- **Best Arbitrage Cycle** — Current detected cycle and profit %
- **System Latency** — Last and average Tick-to-Signal latency

Detailed logs go to `arbitrage_detector.log`. A web dashboard is also available at `http://localhost:8080`.

### Terminal 3 — System Monitor (Watchdog)
```bash
cd build
./system_monitor
```
Polls exchange heartbeats every second. Logs `CRITICAL` errors if any exchange hasn't sent data for 10+ seconds. Logs go to `system_monitor.log`.

### Stopping
Press `Ctrl+C` in any terminal for graceful shutdown.

## Project Structure

```
bellman_arbitrage/
├── include/
│   ├── bellman_ford.h         # Bellman-Ford with fee & stale-data support
│   ├── coinbase_client.h      # Coinbase WebSocket client
│   ├── exchange_client.h      # Abstract exchange interface
│   ├── graph.h                # Thread-safe graph with shared_mutex
│   ├── logger.h               # File + console logger
│   ├── market_data.h          # Normalized ticker structs
│   ├── shared_memory_graph.h  # Cache-aligned shared-memory schema
│   ├── trade_executor.h       # Trade simulation
│   ├── web_server.h           # HTTP + WebSocket dashboard
│   └── websocket_handler.h    # Binance WebSocket client
├── src/
│   ├── bellman_ford.cpp       # Fee integration + stale edge skipping
│   ├── coinbase_client.cpp
│   ├── graph.cpp
│   ├── logger.cpp
│   ├── main.cpp               # Arbitrage detector + CLI dashboard
│   ├── market_collector.cpp   # Data collector (entry point)
│   ├── shared_memory_graph.cpp# Snapshot I/O + lock profiling
│   ├── system_monitor.cpp     # Watchdog service (entry point)
│   ├── trade_executor.cpp     # $1000 USDT trade simulation
│   ├── web_server.cpp
│   └── websocket_handler.cpp
├── CMakeLists.txt
├── install_dependencies.sh
└── README.md
```

## How It Works

1. **Data Collection**: `market_collector` connects to exchange WebSockets and builds an in-process graph where currencies are nodes and exchange rates are edges (stored as `-log(rate)`).

2. **Shared Memory**: The graph is serialized into a Boost.Interprocess managed segment every 100ms. Cache-line-aligned structs (`alignas(64)`) minimize false sharing.

3. **Detection**: `arbitrage_detector` reads the snapshot and runs Bellman-Ford. Each edge weight is adjusted with a fee penalty: `-log(rate * (1 - 0.001))`. Edges older than 5 seconds are skipped.

4. **Validation**: Only cycles where the product of fee-adjusted rates exceeds 1.0005 (0.05% net profit) are flagged.

5. **Simulation**: Profitable cycles are simulated with a $1000 USDT starting balance, applying 0.1% fee per hop.

6. **Monitoring**: `system_monitor` independently watches heartbeat timestamps and alerts if any exchange feed goes silent.

## Disclaimer

This software is for educational and demonstration purposes only. Cryptocurrency trading involves significant risk.

## License

MIT License — see LICENSE for details.
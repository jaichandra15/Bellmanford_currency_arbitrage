# Currency Arbitrage Bot

A real-time cryptocurrency arbitrage detection system that connects to Binance WebSocket API to monitor market prices and detect arbitrage opportunities using the Bellman-Ford algorithm.

## Features

- **Real-time Market Data**: Connects to Binance WebSocket API for live cryptocurrency prices
- **Arbitrage Detection**: Uses Bellman-Ford algorithm to detect negative cycles (arbitrage opportunities)
- **Multi-Currency Support**: Monitors multiple cryptocurrency pairs simultaneously
- **Automatic Graph Updates**: Updates exchange rates in real-time as market data arrives
- **Graceful Shutdown**: Handles interrupts and cleanup properly

## Prerequisites

- macOS (tested on macOS 24.5.0)
- Homebrew package manager
- C++17 compatible compiler
- CMake 3.10 or higher

## Installation

1. **Clone the repository**:
   ```bash
   git clone <repository-url>
   cd bellman_arbitrage
   ```

2. **Install dependencies**:
   ```bash
   ./install_dependencies.sh
   ```

3. **Build the project**:
   ```bash
   mkdir build
   cd build
   cmake ..
   make
   ```

## Usage

1. **Run the arbitrage bot**:
   ```bash
   ./arbitrage_bot
   ```

2. **The bot will**:
   - Connect to Binance WebSocket API
   - Subscribe to popular cryptocurrency pairs (BTCUSDT, ETHUSDT, etc.)
   - Monitor prices in real-time
   - Update the exchange rate graph automatically
   - Check for arbitrage opportunities every 5 seconds
   - Display detected arbitrage cycles with profit calculations

3. **Stop the bot**:
   - Press `Ctrl+C` for graceful shutdown

## How It Works

### 1. WebSocket Connection
The bot connects to Binance's WebSocket stream at `wss://stream.binance.com:9443/ws/` and subscribes to ticker data for multiple cryptocurrency pairs.

### 2. Market Data Processing
When price updates are received, the bot:
- Parses the JSON market data
- Extracts symbol, price, bid, and ask information
- Updates the corresponding edges in the exchange rate graph

### 3. Arbitrage Detection
The Bellman-Ford algorithm is used to detect negative cycles in the exchange rate graph:
- Each currency is a node in the graph
- Exchange rates are edges with weights (log of exchange rate)
- A negative cycle indicates an arbitrage opportunity

### 4. Real-time Updates
The graph is continuously updated as new market data arrives, ensuring the arbitrage detection is based on the most current prices.

## Configuration

### Adding More Currency Pairs
Edit the `symbols` vector in `src/main.cpp`:

```cpp
std::vector<std::string> symbols = {
    "BTCUSDT", "ETHUSDT", "BNBUSDT", "ADAUSDT", "SOLUSDT",
    "DOTUSDT", "LINKUSDT", "LTCUSDT", "BCHUSDT", "XRPUSDT",
    // Add more pairs here
    "MATICUSDT", "AVAXUSDT", "UNIUSDT"
};
```

### Adjusting Check Frequency
Modify the arbitrage check frequency in `src/main.cpp`:

```cpp
// Check every 5 seconds (50 * 100ms)
if (arbitrage_check_counter++ % 50 == 0) {
    // ... arbitrage detection code
}
```

## Project Structure

```
bellman_arbitrage/
├── include/                 # Header files
│   ├── bellman_ford.h      # Bellman-Ford algorithm
│   ├── graph.h             # Graph data structure
│   ├── trade_executor.h    # Trade execution (placeholder)
│   └── websocket_handler.h # WebSocket connection
├── src/                    # Source files
│   ├── bellman_ford.cpp    # Bellman-Ford implementation
│   ├── graph.cpp           # Graph implementation
│   ├── main.cpp            # Main application
│   ├── trade_executor.cpp  # Trade execution (placeholder)
│   └── websocket_handler.cpp # WebSocket implementation
├── CMakeLists.txt          # Build configuration
├── install_dependencies.sh # Dependency installation script
└── README.md              # This file
```

## API Reference

### WebSocketHandler
- `connect()`: Establishes WebSocket connection to Binance
- `subscribe(symbol)`: Subscribe to a single trading pair
- `subscribeMultiple(symbols)`: Subscribe to multiple trading pairs
- `setGraph(graph)`: Set the graph for automatic updates
- `setMarketDataCallback(callback)`: Set callback for market data events

### Graph
- `addCurrencyPair(base, quote, rate)`: Add a currency pair with exchange rate
- `updateCurrencyRate(pair, rate)`: Update exchange rate for a pair
- `getCurrencyRate(pair)`: Get current exchange rate
- `printGraph()`: Print current graph state

### BellmanFord
- `detectArbitrage(graph)`: Detect arbitrage opportunities, returns cycle if found

## Limitations

- **Demo Only**: This is a demonstration system. Real trading requires additional validation, risk management, and compliance considerations.
- **Single Exchange**: Only monitors Binance. Real arbitrage often involves multiple exchanges.
- **No Trade Execution**: The trade execution component is a placeholder.
- **Rate Limits**: Binance has rate limits that may affect high-frequency monitoring.

## Disclaimer

This software is for educational and demonstration purposes only. Cryptocurrency trading involves significant risk. Always do your own research and consider consulting with financial advisors before making investment decisions.

## Contributing

1. Fork the repository
2. Create a feature branch
3. Make your changes
4. Add tests if applicable
5. Submit a pull request

## License

This project is licensed under the MIT License - see the LICENSE file for details. 
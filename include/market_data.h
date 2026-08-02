#ifndef MARKET_DATA_H
#define MARKET_DATA_H

#include <string>

// Normalized ticker representation used across all exchanges.
struct NormalizedTicker {
    std::string exchange_id;          // e.g. "binance", "coinbase"
    std::string symbol;              // unified symbol, e.g. "BTCUSDT"
    double best_bid;
    double best_ask;
    long long receive_timestamp_ns;  // time at which this process received the tick
};

// Legacy per-exchange market data used by existing Binance client.
struct MarketData {
    std::string symbol;
    double price{0.0};
    double bid{0.0};
    double ask{0.0};
    long timestamp{0}; // milliseconds since epoch
};

#endif


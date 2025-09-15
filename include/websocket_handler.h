#ifndef WEBSOCKET_HANDLER_H
#define WEBSOCKET_HANDLER_H

#include <string>
#include <vector>
#include <unordered_map>
#include <functional>
#include <thread>
#include <atomic>
#include <mutex>

// Forward declaration
class Graph;
#include "logger.h"

struct MarketData {
    std::string symbol;
    double price;
    double bid;
    double ask;
    long timestamp;
};

class WebSocketHandler {
public:
    WebSocketHandler(const std::string& url = "https://api.binance.com/api/v3/");
    ~WebSocketHandler();
    
    void connect();
    void disconnect();
    void subscribe(const std::string& symbol);
    void subscribeMultiple(const std::vector<std::string>& symbols);
    void listen();
    void stopListening();
    
    // Set callback for when market data is received
    void setMarketDataCallback(std::function<void(const MarketData&)> callback);
    
    // Set graph for updating exchange rates
    void setGraph(Graph* graph);
    
    // Set logger for output logging
    void setLogger(Logger* logger);
    
    // Get current market data
    MarketData getMarketData(const std::string& symbol) const;
    
    // Get all subscribed symbols
    std::vector<std::string> getSubscribedSymbols() const;

private:
    std::string ws_url;
    std::thread listen_thread;
    std::atomic<bool> running;
    std::atomic<bool> connected;
    
    std::vector<std::string> subscribed_symbols;
    std::unordered_map<std::string, MarketData> market_data;
    std::function<void(const MarketData&)> market_data_callback;
    Graph* graph;
    
    mutable std::mutex data_mutex;
    
    // Helper functions
    void updateGraphWithMarketData(const MarketData& data);
    void startRealDataFetching(const std::vector<std::string>& symbols);
    MarketData fetchMarketDataFromBinance(const std::string& symbol);
    std::string createSubscriptionMessage(const std::vector<std::string>& symbols);
    void reconnect();
    
    Logger* logger_ptr;
};

#endif

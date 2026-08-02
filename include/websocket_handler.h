#ifndef WEBSOCKET_HANDLER_H
#define WEBSOCKET_HANDLER_H

#include <string>
#include <vector>
#include <unordered_map>
#include <functional>
#include <thread>
#include <atomic>
#include <mutex>
#include <queue>
#include <condition_variable>
#include "exchange_client.h"
#include "market_data.h"
using namespace std;

// Forward declaration
class Graph;
#include "logger.h"
#include <nlohmann/json_fwd.hpp>

// Binance-specific implementation of ExchangeClient using WebSockets.
class WebSocketHandler : public ExchangeClient {
public:
    WebSocketHandler(const std::string& url = "wss://stream.binance.com:9443");
    ~WebSocketHandler();

    void connect() override;
    void disconnect() override;
    void subscribe(const std::string& symbol) override;
    void subscribeMultiple(const std::vector<std::string>& symbols) override;
    void listen();
    void stopListening();
    
    // Set callback for when market data is received
    void setMarketDataCallback(std::function<void(const MarketData&)> callback);
    
    // Set graph for updating exchange rates
    void setGraph(Graph* graph) override;
    
    // Set logger for output logging
    void setLogger(Logger* logger) override;
    
    // Set notification queue for event-driven updates
    void setNotificationQueue(std::mutex* m, std::condition_variable* cv, std::queue<bool>* q);
    
    // Get current market data
    MarketData getMarketData(const std::string& symbol) const;
    
    // Get all subscribed symbols
    std::vector<std::string> getSubscribedSymbols() const;

    // Helper methods (used by C callback, must be public)
    void logMessage(const std::string& message);
    void processWebSocketMessage(const std::string& message);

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
    
    // WebSocket context and connection
    void* ws_context;
    void* ws_connection;
    
    // Helper functions
    void updateGraphWithMarketData(const MarketData& data);
    void parseTickerData(const nlohmann::json& json_data);
    std::string buildStreamUrl(const std::vector<std::string>& symbols);
    void reconnect();
    void listenThreadFunction();
    
    Logger* logger_ptr;
    
    // Notification queue pointers for event-driven updates
    std::mutex* queue_mutex_ptr;
    std::condition_variable* cv_ptr;
    std::queue<bool>* update_queue_ptr;
};

#endif

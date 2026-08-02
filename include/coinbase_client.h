#ifndef COINBASE_CLIENT_H
#define COINBASE_CLIENT_H

#include "exchange_client.h"
#include "market_data.h"

#include <thread>
#include <atomic>

class Graph;
class Logger;

// Coinbase client implementing the ExchangeClient interface using libwebsockets.
class CoinbaseClient : public ExchangeClient {
public:
    CoinbaseClient(const std::string& url = "wss://ws-feed.exchange.coinbase.com");
    ~CoinbaseClient() override;

    void connect() override;
    void disconnect() override;

    void subscribe(const std::string& symbol) override;
    void subscribeMultiple(const std::vector<std::string>& symbols) override;

    void setGraph(Graph* graph) override;
    void setLogger(Logger* logger) override;

    Logger* getLogger() const { return logger_ptr; }

    void processMessage(const std::string& message);

private:
    std::string ws_url;
    std::thread listen_thread;
    std::atomic<bool> running{false};
    std::atomic<bool> connected{false};

    std::vector<std::string> subscribed_products;
    Graph* graph{nullptr};
    Logger* logger_ptr{nullptr};

    // WebSocket context and connection
    void* ws_context{nullptr};
    void* ws_connection{nullptr};

    void listenThreadFunction();
    void updateGraphFromTicker(const NormalizedTicker& ticker);
};

#endif


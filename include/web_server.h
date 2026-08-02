#ifndef WEB_SERVER_H
#define WEB_SERVER_H

#include <string>
#include <thread>
#include <atomic>
#include <mutex>
#include <vector>
#include <unordered_map>
#include "graph.h"
#include "logger.h"
#include "bellman_ford.h"
#include <libwebsockets.h>
#include <nlohmann/json.hpp>

using namespace std;
using json = nlohmann::json;

struct ArbitrageOpportunity {
    vector<int> cycle;
    double profit_multiplier;
    double profit_percent;
    string cycle_str;
    long timestamp;
};

class WebServer {
public:
    WebServer(int port = 8080);
    ~WebServer();
    
    void start();
    void stop();
    bool isRunning() const { return running; }
    
    // Set data sources
    void setGraph(Graph* g) { graph = g; }
    void setBellmanFord(BellmanFord* bf) { bellman_ford = bf; }
    void setLogger(Logger* l) { logger_ptr = l; }
    
    // Update methods for real-time data
    void updateArbitrageOpportunity(const ArbitrageOpportunity& opp);
    void clearArbitrageOpportunity();
    
    // Get current state
    json getGraphState() const;
    json getArbitrageState() const;
    json getMarketData() const;
    
private:
    int port;
    atomic<bool> running;
    atomic<bool> should_stop;
    thread server_thread;
    
    Graph* graph;
    BellmanFord* bellman_ford;
    Logger* logger_ptr;
    
    // WebSocket context
    void* ws_context;
    
    // State data (protected by mutex)
    mutable mutex state_mutex;
    ArbitrageOpportunity current_arbitrage;
    bool has_arbitrage;
    unordered_map<string, double> market_prices;
    
public:
    // libwebsockets callback (must be public for C callbacks)
    static int callback_http(struct lws *wsi, enum lws_callback_reasons reason,
                            void *user, void *in, size_t len);
    static int callback_ws(struct lws *wsi, enum lws_callback_reasons reason,
                          void *user, void *in, size_t len);
    
private:
    
    void serverThreadFunction();
    string serveFile(const string& path);
    string handleAPI(const string& path);
    void broadcastWebSocket(const string& message);
    
    // Static instance for C callbacks
    static WebServer* instance;
};

#endif


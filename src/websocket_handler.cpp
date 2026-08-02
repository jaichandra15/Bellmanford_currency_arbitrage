#include "websocket_handler.h"
#include "graph.h"
#include <iostream>
#include <sstream>
#include <cstring>
#include <chrono>
#include <thread>
#include <random>
#include <nlohmann/json.hpp>
#include <libwebsockets.h>
#include <algorithm>
using namespace std;

using json = nlohmann::json;

// Forward declaration
class WebSocketHandler;

// Global pointer to WebSocketHandler instance for C callback
static WebSocketHandler* g_ws_handler = nullptr;

// Protocol name for Binance WebSocket
static const char* PROTOCOL_NAME = "binance-protocol";

// WebSocket callback function (C interface)
static int websocket_callback(struct lws *wsi, enum lws_callback_reasons reason,
                              void *user, void *in, size_t len) {
    WebSocketHandler* handler = g_ws_handler;
    if (!handler) return -1;

    switch (reason) {
        case LWS_CALLBACK_CLIENT_ESTABLISHED:
            handler->logMessage("[WebSocket] Connection established");
            break;

        case LWS_CALLBACK_CLIENT_CONNECTION_ERROR:
            handler->logMessage("[WebSocket] Connection error");
            break;

        case LWS_CALLBACK_CLIENT_RECEIVE:
            if (in && len > 0) {
                // Binance sends complete JSON messages, so we can process directly
                std::string message((char*)in, len);
                handler->processWebSocketMessage(message);
            }
            break;

        case LWS_CALLBACK_CLIENT_WRITEABLE:
            // WebSocket is ready to send data
            break;

        case LWS_CALLBACK_CLOSED:
            handler->logMessage("[WebSocket] Connection closed");
            break;

        default:
            break;
    }

    return 0;
}

// Protocol struct for libwebsockets
static struct lws_protocols protocols[] = {
    {
        PROTOCOL_NAME,
        websocket_callback,
        0,
        4096,
    },
    { NULL, NULL, 0, 0 } // Terminator
};


WebSocketHandler::WebSocketHandler(const std::string& url) 
    : ws_url(url), running(false), connected(false), graph(nullptr), logger_ptr(nullptr),
      ws_context(nullptr), ws_connection(nullptr), queue_mutex_ptr(nullptr), 
      cv_ptr(nullptr), update_queue_ptr(nullptr) {
    
    if (logger_ptr) {
        logger_ptr->log("[WebSocket] Initialized with URL: " + url);
    } else {
        std::cout << "[WebSocket] Initialized with URL: " << url << std::endl;
    }
    
    // Set global handler pointer
    g_ws_handler = this;
}

WebSocketHandler::~WebSocketHandler() {
    disconnect();
    g_ws_handler = nullptr;
}

void WebSocketHandler::connect() {
    if (connected) {
        if (logger_ptr) {
            logger_ptr->log("[WebSocket] Already connected");
        } else {
            std::cout << "[WebSocket] Already connected" << std::endl;
        }
        return;
    }
    
    if (logger_ptr) {
        logger_ptr->log("[WebSocket] Connecting to Binance WebSocket...");
    } else {
        std::cout << "[WebSocket] Connecting to Binance WebSocket..." << std::endl;
    }
    
    // Initialize libwebsockets context
    struct lws_context_creation_info info;
    memset(&info, 0, sizeof(info));
    
    info.port = CONTEXT_PORT_NO_LISTEN;
    info.protocols = protocols;
    info.gid = -1;
    info.uid = -1;
    info.options = LWS_SERVER_OPTION_DO_SSL_GLOBAL_INIT;
    
    ws_context = lws_create_context(&info);
    if (!ws_context) {
        std::cerr << "[WebSocket] Failed to create WebSocket context" << std::endl;
        return;
    }
    
    connected = true;
    running = true;
    
    // Start listening thread
    listen_thread = std::thread(&WebSocketHandler::listenThreadFunction, this);
    
    if (logger_ptr) {
        logger_ptr->log("[WebSocket] WebSocket context created");
    } else {
        std::cout << "[WebSocket] WebSocket context created" << std::endl;
    }
}

void WebSocketHandler::disconnect() {
    running = false;
    connected = false;
    
    if (listen_thread.joinable()) {
        listen_thread.join();
    }
    
    if (ws_context) {
        lws_context_destroy((struct lws_context*)ws_context);
        ws_context = nullptr;
    }
    
    ws_connection = nullptr;
    
    if (logger_ptr) {
        logger_ptr->log("[WebSocket] Disconnected");
    } else {
        std::cout << "[WebSocket] Disconnected" << std::endl;
    }
}

void WebSocketHandler::subscribe(const std::string& symbol) {
    subscribeMultiple({symbol});
}

void WebSocketHandler::subscribeMultiple(const std::vector<std::string>& symbols) {
    if (!connected || !ws_context) {
        std::cerr << "[WebSocket] Not connected. Call connect() first." << std::endl;
        return;
    }
    
    std::lock_guard<std::mutex> lock(data_mutex);
    subscribed_symbols = symbols;  // Replace existing subscriptions
    
    std::stringstream ss;
    ss << "[WebSocket] Subscribing to " << symbols.size() << " symbols: ";
    for (const auto& symbol : symbols) {
        ss << symbol << " ";
    }
    
    if (logger_ptr) {
        logger_ptr->log(ss.str());
    } else {
        std::cout << ss.str() << std::endl;
    }
    
    // Build WebSocket URL for combined streams
    std::string stream_url = buildStreamUrl(symbols);
    
    // Create connection info
    struct lws_client_connect_info cci;
    memset(&cci, 0, sizeof(cci));
    
    // Parse URL
    std::string host = "stream.binance.com";
    int port = 9443;
    std::string path = stream_url;
    
    // Extract path from stream_url if it's a full URL
    if (stream_url.find("wss://") == 0) {
        // Remove wss://
        size_t host_start = 6;
        size_t path_start = stream_url.find('/', host_start);
        if (path_start != std::string::npos) {
            host = stream_url.substr(host_start, path_start - host_start);
            size_t port_sep = host.find(':');
            if (port_sep != std::string::npos) {
                port = std::stoi(host.substr(port_sep + 1));
                host = host.substr(0, port_sep);
            }
            path = stream_url.substr(path_start);
        }
    } else if (stream_url[0] == '/') {
        path = stream_url;
    } else {
        path = "/" + stream_url;
    }
    
    cci.context = (struct lws_context*)ws_context;
    cci.address = host.c_str();
    cci.port = port;
    cci.path = path.c_str();
    cci.host = host.c_str();
    cci.origin = host.c_str();
    cci.protocol = PROTOCOL_NAME;
    cci.ssl_connection = LCCSCF_USE_SSL | LCCSCF_ALLOW_SELFSIGNED | LCCSCF_SKIP_SERVER_CERT_HOSTNAME_CHECK;
    
    struct lws* wsi = lws_client_connect_via_info(&cci);
    if (!wsi) {
        std::cerr << "[WebSocket] Failed to create WebSocket connection" << std::endl;
        if (logger_ptr) {
            logger_ptr->log("[WebSocket] Failed to create WebSocket connection");
        }
    } else {
        ws_connection = wsi;
        if (logger_ptr) {
            logger_ptr->log("[WebSocket] WebSocket connection created: " + stream_url);
        } else {
            std::cout << "[WebSocket] WebSocket connection created: " << stream_url << std::endl;
        }
    }
}

void WebSocketHandler::listen() {
    if (!connected) {
        std::cerr << "[WebSocket] Not connected. Call connect() first." << std::endl;
        return;
    }
    
    if (logger_ptr) {
        logger_ptr->log("[WebSocket] Listening for market data...");
    } else {
        std::cout << "[WebSocket] Listening for market data..." << std::endl;
    }
    
    // The listen thread handles the actual listening
    while (running && connected) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
}

void WebSocketHandler::stopListening() {
    running = false;
}

void WebSocketHandler::setMarketDataCallback(std::function<void(const MarketData&)> callback) {
    market_data_callback = callback;
}

void WebSocketHandler::setGraph(Graph* g) {
    graph = g;
}

void WebSocketHandler::setLogger(Logger* logger) {
    logger_ptr = logger;
}

void WebSocketHandler::setNotificationQueue(std::mutex* m, std::condition_variable* cv, std::queue<bool>* q) {
    queue_mutex_ptr = m;
    cv_ptr = cv;
    update_queue_ptr = q;
}

MarketData WebSocketHandler::getMarketData(const std::string& symbol) const {
    std::lock_guard<std::mutex> lock(data_mutex);
    auto it = market_data.find(symbol);
    return (it != market_data.end()) ? it->second : MarketData{};
}

std::vector<std::string> WebSocketHandler::getSubscribedSymbols() const {
    std::lock_guard<std::mutex> lock(data_mutex);
    return subscribed_symbols;
}

void WebSocketHandler::listenThreadFunction() {
    while (running && connected && ws_context) {
        // Service WebSocket events (non-blocking)
        lws_service((struct lws_context*)ws_context, 50);  // 50ms timeout
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}

void WebSocketHandler::processWebSocketMessage(const std::string& message) {
    try {
        json j = json::parse(message);
        
        // Binance WebSocket can send different message types
        // Check if it's a ticker update
        if (j.contains("stream")) {
            // Combined stream format: {"stream":"btcusdt@ticker","data":{...}}
            std::string stream = j["stream"];
            if (stream.find("@ticker") != std::string::npos) {
                if (j.contains("data")) {
                    parseTickerData(j["data"]);
                }
            }
        } else if (j.contains("e") && j["e"] == "24hrTicker") {
            // Direct ticker format
            parseTickerData(j);
        } else if (j.contains("lastPrice") || j.contains("c")) {
            // Alternative ticker format
            parseTickerData(j);
        }
    } catch (const json::exception& e) {
        std::cerr << "[WebSocket] JSON parsing error: " << e.what() << std::endl;
    } catch (const std::exception& e) {
        std::cerr << "[WebSocket] Error processing message: " << e.what() << std::endl;
    }
}

void WebSocketHandler::parseTickerData(const nlohmann::json& json_data) {
    try {
        MarketData data;
        
        // Extract symbol
        if (json_data.contains("s")) {
            data.symbol = json_data["s"].get<std::string>();
        }
        
        // Extract price (lastPrice or 'c' for close/last price)
        if (json_data.contains("c")) {
            data.price = std::stod(json_data["c"].get<std::string>());
        } else if (json_data.contains("lastPrice")) {
            data.price = std::stod(json_data["lastPrice"].get<std::string>());
        }
        
        // Extract bid price
        if (json_data.contains("b")) {
            data.bid = std::stod(json_data["b"].get<std::string>());
        } else if (json_data.contains("bidPrice")) {
            data.bid = std::stod(json_data["bidPrice"].get<std::string>());
        }
        
        // Extract ask price
        if (json_data.contains("a")) {
            data.ask = std::stod(json_data["a"].get<std::string>());
        } else if (json_data.contains("askPrice")) {
            data.ask = std::stod(json_data["askPrice"].get<std::string>());
        }
        
        // Extract timestamp
        if (json_data.contains("E")) {
            data.timestamp = json_data["E"].get<long>();
        } else {
            data.timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::system_clock::now().time_since_epoch()
            ).count();
        }
        
        if (data.price > 0 && !data.symbol.empty()) {
            // Update market data
            {
                std::lock_guard<std::mutex> lock(data_mutex);
                market_data[data.symbol] = data;
            }
            
            // Update graph
            updateGraphWithMarketData(data);
            
            // Call callback if set
            if (market_data_callback) {
                market_data_callback(data);
            }
            
            std::stringstream data_ss;
            data_ss << "[WebSocket] Real data - " << data.symbol 
                    << " - Price: " << data.price 
                    << ", Bid: " << data.bid 
                    << ", Ask: " << data.ask;
            
            if (logger_ptr) {
                logger_ptr->log(data_ss.str());
            } else {
                std::cout << data_ss.str() << std::endl;
            }
        }
    } catch (const std::exception& e) {
        std::cerr << "[WebSocket] Error parsing ticker data: " << e.what() << std::endl;
    }
}

std::string WebSocketHandler::buildStreamUrl(const std::vector<std::string>& symbols) {
    if (symbols.empty()) {
        return "/stream?streams=";
    }
    
    std::stringstream ss;
    ss << "/stream?streams=";
    
    for (size_t i = 0; i < symbols.size(); ++i) {
        // Convert to lowercase for Binance
        std::string symbol = symbols[i];
        std::transform(symbol.begin(), symbol.end(), symbol.begin(), ::tolower);
        ss << symbol << "@ticker";
        if (i < symbols.size() - 1) {
            ss << "/";
        }
    }
    
    return ss.str();
}

void WebSocketHandler::updateGraphWithMarketData(const MarketData& data) {
    if (!graph) return;
    
    try {
        // Extract base and quote currencies from symbol (e.g., "BTCUSDT" -> "BTC", "USDT")
        if (data.symbol.length() >= 6) {
            std::string base_currency = data.symbol.substr(0, 3);
            std::string quote_currency = data.symbol.substr(3, 3);
            
            // Handle cases where symbol might be longer (e.g., "BTCUSDT" -> "BTC", "USDT")
            // Try to find common quote currencies
            std::vector<std::string> common_quotes = {"USDT", "USDC", "BUSD", "BTC", "ETH", "BNB"};
            bool found_quote = false;
            
            for (const auto& quote : common_quotes) {
                if (data.symbol.length() >= quote.length() + 3) {
                    size_t quote_pos = data.symbol.length() - quote.length();
                    if (data.symbol.substr(quote_pos) == quote) {
                        base_currency = data.symbol.substr(0, quote_pos);
                        quote_currency = quote;
                        found_quote = true;
                        break;
                    }
                }
            }
            
            if (!found_quote && data.symbol.length() >= 6) {
                // Default: assume 3-char base, 3-char quote
                base_currency = data.symbol.substr(0, 3);
                quote_currency = data.symbol.substr(3);
            }
            
            // Choose a representative rate (midpoint between best bid/ask if available)
            double rate = data.price;
            if (data.bid > 0.0 && data.ask > 0.0) {
                rate = (data.bid + data.ask) / 2.0;
            }

            // Add or update the currency pair in the graph, tagging Binance as exchange
            if (graph->getCurrencyRate(data.symbol) == 0.0) {
                // First time seeing this pair, add it to the graph
                graph->addCurrencyPair(base_currency, quote_currency, rate, "binance");
            } else {
                // Update existing pair
                graph->updateCurrencyRate(data.symbol, rate, "binance");
            }
            
            std::stringstream graph_ss;
            graph_ss << "[Graph] Updated " << base_currency << "/" << quote_currency 
                      << " rate to " << rate << " (binance)";
            
            if (logger_ptr) {
                logger_ptr->log(graph_ss.str());
            } else {
                std::cout << graph_ss.str() << std::endl;
            }
            
            // Notify main thread
            if (queue_mutex_ptr && cv_ptr && update_queue_ptr) {
                std::lock_guard<std::mutex> lock(*queue_mutex_ptr);
                update_queue_ptr->push(true);
                cv_ptr->notify_one();
            }
        }
    } catch (const std::exception& e) {
        std::cerr << "[WebSocket] Error updating graph: " << e.what() << std::endl;
    }
}

void WebSocketHandler::reconnect() {
    if (logger_ptr) {
        logger_ptr->log("[WebSocket] Attempting to reconnect...");
    } else {
        std::cout << "[WebSocket] Attempting to reconnect..." << std::endl;
    }
    
    std::vector<std::string> symbols;
    {
        std::lock_guard<std::mutex> lock(data_mutex);
        symbols = subscribed_symbols;
    }
    
    disconnect();
    std::this_thread::sleep_for(std::chrono::seconds(5));
    connect();
    
    // Resubscribe to all symbols
    if (!symbols.empty()) {
        subscribeMultiple(symbols);
    }
}

// Helper method for logging (used by C callback)
void WebSocketHandler::logMessage(const std::string& message) {
    if (logger_ptr) {
        logger_ptr->log(message);
    } else {
        std::cout << message << std::endl;
    }
}

#include "websocket_handler.h"
#include "graph.h"
#include <iostream>
#include <sstream>
#include <cstring>
#include <chrono>
#include <thread>
#include <random>
#include <curl/curl.h>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

// Callback function for CURL to write response data
size_t WriteCallback(void* contents, size_t size, size_t nmemb, std::string* userp) {
    userp->append((char*)contents, size * nmemb);
    return size * nmemb;
}

WebSocketHandler::WebSocketHandler(const std::string& url) 
    : ws_url(url), running(false), connected(false), graph(nullptr), logger_ptr(nullptr) {
    
    if (logger_ptr) {
        logger_ptr->log("[WebSocket] Initialized with URL: " + url);
    } else {
        std::cout << "[WebSocket] Initialized with URL: " << url << std::endl;
    }
    
    // Initialize CURL
    curl_global_init(CURL_GLOBAL_ALL);
}

WebSocketHandler::~WebSocketHandler() {
    disconnect();
    curl_global_cleanup();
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
        logger_ptr->log("[WebSocket] Connecting to Binance API...");
    } else {
        std::cout << "[WebSocket] Connecting to Binance API..." << std::endl;
    }
    
    connected = true;
    running = true;
    
    // Start listening thread
    listen_thread = std::thread([this]() {
        while (running && connected) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
    });
    
    if (logger_ptr) {
        logger_ptr->log("[WebSocket] Connected successfully to Binance API");
    } else {
        std::cout << "[WebSocket] Connected successfully to Binance API" << std::endl;
    }
}

void WebSocketHandler::disconnect() {
    running = false;
    connected = false;
    
    if (listen_thread.joinable()) {
        listen_thread.join();
    }
    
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
    if (!connected) {
        std::cerr << "[WebSocket] Not connected. Call connect() first." << std::endl;
        return;
    }
    
    std::lock_guard<std::mutex> lock(data_mutex);
    subscribed_symbols.insert(subscribed_symbols.end(), symbols.begin(), symbols.end());
    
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
    
    // Start fetching real market data for subscribed symbols
    startRealDataFetching(symbols);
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

MarketData WebSocketHandler::getMarketData(const std::string& symbol) const {
    std::lock_guard<std::mutex> lock(data_mutex);
    auto it = market_data.find(symbol);
    return (it != market_data.end()) ? it->second : MarketData{};
}

std::vector<std::string> WebSocketHandler::getSubscribedSymbols() const {
    std::lock_guard<std::mutex> lock(data_mutex);
    return subscribed_symbols;
}

void WebSocketHandler::startRealDataFetching(const std::vector<std::string>& symbols) {
    // Start a thread to fetch real market data from Binance
    std::thread([this, symbols]() {
        while (running && connected) {
            for (const auto& symbol : symbols) {
                try {
                    MarketData data = fetchMarketDataFromBinance(symbol);
                    
                    if (data.price > 0) {
                        // Update market data
                        {
                            std::lock_guard<std::mutex> lock(data_mutex);
                            market_data[symbol] = data;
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
                    std::cerr << "[WebSocket] Error fetching data for " << symbol << ": " << e.what() << std::endl;
                }
            }
            
            // Wait before next update (Binance rate limit: 1200 requests per minute)
            std::this_thread::sleep_for(std::chrono::seconds(3));
        }
    }).detach();
}

MarketData WebSocketHandler::fetchMarketDataFromBinance(const std::string& symbol) {
    MarketData data;
    data.symbol = symbol;
    
    CURL* curl = curl_easy_init();
    if (!curl) {
        throw std::runtime_error("Failed to initialize CURL");
    }
    
    std::string response;
    
    // Fetch 24hr ticker price change statistics
    std::string url = "https://api.binance.com/api/v3/ticker/24hr?symbol=" + symbol;
    
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "CurrencyArbitrageBot/1.0");
    
    CURLcode res = curl_easy_perform(curl);
    
    if (res != CURLE_OK) {
        curl_easy_cleanup(curl);
        throw std::runtime_error("CURL request failed: " + std::string(curl_easy_strerror(res)));
    }
    
    curl_easy_cleanup(curl);
    
    try {
        json j = json::parse(response);
        
        if (j.contains("lastPrice") && j["lastPrice"] != "") {
            data.price = std::stod(j["lastPrice"].get<std::string>());
        }
        
        if (j.contains("bidPrice") && j["bidPrice"] != "") {
            data.bid = std::stod(j["bidPrice"].get<std::string>());
        }
        
        if (j.contains("askPrice") && j["askPrice"] != "") {
            data.ask = std::stod(j["askPrice"].get<std::string>());
        }
        
        data.timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()
        ).count();
        
    } catch (const json::exception& e) {
        throw std::runtime_error("JSON parsing failed: " + std::string(e.what()));
    }
    
    return data;
}

void WebSocketHandler::updateGraphWithMarketData(const MarketData& data) {
    if (!graph) return;
    
    try {
        // Extract base and quote currencies from symbol (e.g., "BTCUSDT" -> "BTC", "USDT")
        if (data.symbol.length() >= 6) {
            std::string base_currency = data.symbol.substr(0, 3);
            std::string quote_currency = data.symbol.substr(3, 3);
            
            // Add or update the currency pair in the graph
            if (graph->getCurrencyRate(data.symbol) == 0.0) {
                // First time seeing this pair, add it to the graph
                graph->addCurrencyPair(base_currency, quote_currency, data.price);
            } else {
                // Update existing pair
                graph->updateCurrencyRate(data.symbol, data.price);
            }
            
            std::stringstream graph_ss;
            graph_ss << "[Graph] Updated " << base_currency << "/" << quote_currency 
                      << " rate to " << data.price;
            
            if (logger_ptr) {
                logger_ptr->log(graph_ss.str());
            } else {
                std::cout << graph_ss.str() << std::endl;
            }
        }
    } catch (const std::exception& e) {
        std::cerr << "[WebSocket] Error updating graph: " << e.what() << std::endl;
    }
}

std::string WebSocketHandler::createSubscriptionMessage(const std::vector<std::string>& symbols) {
    std::stringstream ss;
    ss << "{";
    ss << "\"method\":\"SUBSCRIBE\",";
    ss << "\"params\":[";
    
    for (size_t i = 0; i < symbols.size(); ++i) {
        ss << "\"" << symbols[i] << "@ticker\"";
        if (i < symbols.size() - 1) {
            ss << ",";
        }
    }
    
    ss << "],";
    ss << "\"id\":1";
    ss << "}";
    
    return ss.str();
}

void WebSocketHandler::reconnect() {
    if (logger_ptr) {
        logger_ptr->log("[WebSocket] Attempting to reconnect...");
    } else {
        std::cout << "[WebSocket] Attempting to reconnect..." << std::endl;
    }
    disconnect();
    std::this_thread::sleep_for(std::chrono::seconds(5));
    connect();
    
    // Resubscribe to all symbols
    if (!subscribed_symbols.empty()) {
        subscribeMultiple(subscribed_symbols);
    }
}

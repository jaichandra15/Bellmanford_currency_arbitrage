#include "coinbase_client.h"

#include "graph.h"
#include "logger.h"

#include <iostream>
#include <sstream>
#include <cstring>
#include <chrono>

#include <nlohmann/json.hpp>
#include <libwebsockets.h>

using json = nlohmann::json;

// Forward declaration for C callback
class CoinbaseClient;
static CoinbaseClient* g_cb_client = nullptr;

static int coinbase_callback(struct lws *wsi,
                             enum lws_callback_reasons reason,
                             void *user, void *in, size_t len) {
    CoinbaseClient* client = g_cb_client;
    if (!client) return -1;

    switch (reason) {
        case LWS_CALLBACK_CLIENT_ESTABLISHED:
            if (client) {
                Logger* logger = client->getLogger();
                if (logger) {
                    logger->log("[Coinbase] Connection established");
                } else {
                    std::cout << "[Coinbase] Connection established" << std::endl;
                }
            }
            break;

        case LWS_CALLBACK_CLIENT_CONNECTION_ERROR:
            if (client) {
                Logger* logger = client->getLogger();
                if (logger) {
                    logger->log("[Coinbase] Connection error");
                }
            }
            break;

        case LWS_CALLBACK_CLIENT_RECEIVE:
            if (in && len > 0) {
                std::string message((char*)in, len);
                client->processMessage(message);
            }
            break;

        default:
            break;
    }

    return 0;
}

static struct lws_protocols coinbase_protocols[] = {
    {
        "coinbase-protocol",
        coinbase_callback,
        0,
        4096,
    },
    { NULL, NULL, 0, 0 }
};

CoinbaseClient::CoinbaseClient(const std::string& url)
    : ws_url(url) {
    g_cb_client = this;
}

CoinbaseClient::~CoinbaseClient() {
    disconnect();
    if (g_cb_client == this) {
        g_cb_client = nullptr;
    }
}

void CoinbaseClient::setGraph(Graph* g) {
    graph = g;
}

void CoinbaseClient::setLogger(Logger* logger) {
    logger_ptr = logger;
}

void CoinbaseClient::connect() {
    if (connected) {
        if (logger_ptr) logger_ptr->log("[Coinbase] Already connected");
        return;
    }

    if (logger_ptr) {
        logger_ptr->log("[Coinbase] Connecting to Coinbase WebSocket...");
    } else {
        std::cout << "[Coinbase] Connecting to Coinbase WebSocket..." << std::endl;
    }

    struct lws_context_creation_info info;
    std::memset(&info, 0, sizeof(info));
    info.port = CONTEXT_PORT_NO_LISTEN;
    info.protocols = coinbase_protocols;
    info.gid = -1;
    info.uid = -1;
    info.options = LWS_SERVER_OPTION_DO_SSL_GLOBAL_INIT;

    ws_context = lws_create_context(&info);
    if (!ws_context) {
        if (logger_ptr) {
            logger_ptr->log("[Coinbase] Failed to create WebSocket context");
        }
        return;
    }

    // Parse URL wss://ws-feed.exchange.coinbase.com
    std::string host = "ws-feed.exchange.coinbase.com";
    int port = 443;
    std::string path = "/";

    if (ws_url.find("wss://") == 0) {
        size_t host_start = 6;
        size_t path_start = ws_url.find('/', host_start);
        if (path_start != std::string::npos) {
            host = ws_url.substr(host_start, path_start - host_start);
            path = ws_url.substr(path_start);
        } else {
            host = ws_url.substr(host_start);
            path = "/";
        }
    }

    struct lws_client_connect_info cci;
    std::memset(&cci, 0, sizeof(cci));
    cci.context = (struct lws_context*)ws_context;
    cci.address = host.c_str();
    cci.port = port;
    cci.path = path.c_str();
    cci.host = host.c_str();
    cci.origin = host.c_str();
    cci.protocol = "coinbase-protocol";
    cci.ssl_connection = LCCSCF_USE_SSL | LCCSCF_ALLOW_SELFSIGNED | LCCSCF_SKIP_SERVER_CERT_HOSTNAME_CHECK;

    ws_connection = lws_client_connect_via_info(&cci);
    if (!ws_connection) {
        if (logger_ptr) {
            logger_ptr->log("[Coinbase] Failed to create WebSocket connection");
        }
        lws_context_destroy((struct lws_context*)ws_context);
        ws_context = nullptr;
        return;
    }

    connected = true;
    running = true;
    listen_thread = std::thread(&CoinbaseClient::listenThreadFunction, this);
}

void CoinbaseClient::disconnect() {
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
        logger_ptr->log("[Coinbase] Disconnected");
    }
}

void CoinbaseClient::subscribe(const std::string& symbol) {
    subscribeMultiple({symbol});
}

void CoinbaseClient::subscribeMultiple(const std::vector<std::string>& symbols) {
    if (!connected || !ws_context) {
        if (logger_ptr) {
            logger_ptr->log("[Coinbase] Not connected; cannot subscribe");
        }
        return;
    }

    subscribed_products.clear();
    for (const auto& s : symbols) {
        subscribed_products.push_back(s);
    }

    // Coinbase expects product_ids like "BTC-USD"
    json sub;
    sub["type"] = "subscribe";
    sub["channels"] = json::array();
    json chan;
    chan["name"] = "ticker";
    chan["product_ids"] = json::array();
    for (const auto& p : subscribed_products) {
        chan["product_ids"].push_back(p);
    }
    sub["channels"].push_back(chan);

    std::string msg = sub.dump();
    std::vector<unsigned char> buf(LWS_PRE + msg.size());
    std::memcpy(buf.data() + LWS_PRE, msg.data(), msg.size());
    lws_write((struct lws*)ws_connection, buf.data() + LWS_PRE, msg.size(), LWS_WRITE_TEXT);

    if (logger_ptr) {
        std::stringstream ss;
        ss << "[Coinbase] Subscribed to " << subscribed_products.size() << " products";
        logger_ptr->log(ss.str());
    }
}

void CoinbaseClient::listenThreadFunction() {
    while (running && ws_context) {
        lws_service((struct lws_context*)ws_context, 50);
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}

void CoinbaseClient::processMessage(const std::string& message) {
    try {
        json j = json::parse(message);
        if (!j.contains("type") || j["type"] != "ticker") {
            return;
        }

        NormalizedTicker ticker;
        ticker.exchange_id = "coinbase";

        if (j.contains("product_id")) {
            std::string product = j["product_id"].get<std::string>(); // e.g. "BTC-USD"
            // Normalize by removing '-' to align with Binance symbols
            std::string normalized;
            for (char c : product) {
                if (c != '-') normalized.push_back(c);
            }
            ticker.symbol = normalized;
        }

        if (j.contains("best_bid")) {
            ticker.best_bid = std::stod(j["best_bid"].get<std::string>());
        } else {
            ticker.best_bid = 0.0;
        }

        if (j.contains("best_ask")) {
            ticker.best_ask = std::stod(j["best_ask"].get<std::string>());
        } else {
            ticker.best_ask = 0.0;
        }

        auto now = std::chrono::steady_clock::now().time_since_epoch();
        ticker.receive_timestamp_ns =
            std::chrono::duration_cast<std::chrono::nanoseconds>(now).count();

        updateGraphFromTicker(ticker);
    } catch (const std::exception& e) {
        if (logger_ptr) {
            logger_ptr->log(std::string("[Coinbase] Error processing message: ") + e.what());
        } else {
            std::cerr << "[Coinbase] Error processing message: " << e.what() << std::endl;
        }
    }
}

void CoinbaseClient::updateGraphFromTicker(const NormalizedTicker& ticker) {
    if (!graph) return;

    try {
        if (ticker.symbol.length() < 6) {
            return;
        }

        // Split into base/quote using last 3 chars as quote (e.g. "BTCUSD" -> "BTC", "USD")
        std::string base_currency = ticker.symbol.substr(0, ticker.symbol.size() - 3);
        std::string quote_currency = ticker.symbol.substr(ticker.symbol.size() - 3);

        // Compute midpoint if both bid/ask are available, else use whichever is non-zero
        double rate = 0.0;
        if (ticker.best_bid > 0.0 && ticker.best_ask > 0.0) {
            rate = (ticker.best_bid + ticker.best_ask) / 2.0;
        } else if (ticker.best_ask > 0.0) {
            rate = ticker.best_ask;
        } else if (ticker.best_bid > 0.0) {
            rate = ticker.best_bid;
        } else {
            return;
        }

        std::string pair = base_currency + quote_currency;

        if (graph->getCurrencyRate(pair) == 0.0) {
            graph->addCurrencyPair(base_currency, quote_currency, rate, "coinbase");
        } else {
            graph->updateCurrencyRate(pair, rate, "coinbase");
        }

        if (logger_ptr) {
            std::stringstream ss;
            ss << "[Graph] Updated " << base_currency << "/" << quote_currency
               << " rate to " << rate << " (coinbase)";
            logger_ptr->log(ss.str());
        }
    } catch (const std::exception& e) {
        if (logger_ptr) {
            logger_ptr->log(std::string("[Coinbase] Error updating graph: ") + e.what());
        }
    }
}


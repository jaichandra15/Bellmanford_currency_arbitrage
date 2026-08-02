#include "web_server.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <algorithm>

using namespace std;

// Static instance for C callbacks
WebServer* WebServer::instance = nullptr;

// HTTP protocol
static const char* HTTP_PROTOCOL = "http-only";
// WebSocket protocol
static const char* WS_PROTOCOL = "arbitrage-ws";

// HTTP callback
int WebServer::callback_http(struct lws *wsi, enum lws_callback_reasons reason,
                             void *user, void *in, size_t len) {
    WebServer* server = WebServer::instance;
    if (!server) return -1;
    
    switch (reason) {
        case LWS_CALLBACK_HTTP_PMO: {
            // Handle CORS preflight (OPTIONS requests)
            char method[10];
            if (lws_hdr_total_length(wsi, WSI_TOKEN_HTTP_COLON_METHOD) >= sizeof(method)) {
                return 0;
            }
            lws_hdr_copy(wsi, method, sizeof(method), WSI_TOKEN_HTTP_COLON_METHOD);
            
            if (strcmp(method, "OPTIONS") == 0) {
                unsigned char buffer[LWS_PRE + 256];
                unsigned char *p = buffer + LWS_PRE;
                
                if (lws_add_http_header_status(wsi, HTTP_STATUS_OK, &p, (unsigned char *)buffer + sizeof(buffer) - 1)) {
                    return -1;
                }
                if (lws_add_http_header_by_token(wsi, WSI_TOKEN_HTTP_ACCESS_CONTROL_ALLOW_ORIGIN, (unsigned char *)"*", 1, &p, (unsigned char *)buffer + sizeof(buffer) - 1)) {
                    return -1;
                }
                if (lws_add_http_header_by_name(wsi, (unsigned char *)"access-control-allow-methods", (unsigned char *)"GET, POST, OPTIONS", 18, &p, (unsigned char *)buffer + sizeof(buffer) - 1)) {
                    return -1;
                }
                if (lws_add_http_header_by_name(wsi, (unsigned char *)"access-control-allow-headers", (unsigned char *)"Content-Type", 12, &p, (unsigned char *)buffer + sizeof(buffer) - 1)) {
                    return -1;
                }
                if (lws_finalize_http_header(wsi, &p, (unsigned char *)buffer + sizeof(buffer) - 1)) {
                    return -1;
                }
                if (lws_write(wsi, buffer + LWS_PRE, p - (buffer + LWS_PRE), LWS_WRITE_HTTP_HEADERS) < 0) {
                    return -1;
                }
                if (lws_http_transaction_completed(wsi)) {
                    return -1;
                }
                return 0;
            }
            return 0;
        }
        case LWS_CALLBACK_HTTP: {
            char uri[512];
            if (lws_hdr_total_length(wsi, WSI_TOKEN_GET_URI) >= sizeof(uri)) {
                lws_return_http_status(wsi, HTTP_STATUS_BAD_REQUEST, NULL);
                return -1;
            }
            lws_hdr_copy(wsi, uri, sizeof(uri), WSI_TOKEN_GET_URI);
            
            string request_path = uri;
            
            // Remove query string
            size_t qs_pos = request_path.find('?');
            if (qs_pos != string::npos) {
                request_path = request_path.substr(0, qs_pos);
            }
            
            // Handle root - serve dashboard
            if (request_path == "/" || request_path.empty()) {
                request_path = "/dashboard.html";
            }
            
            // Handle API endpoints
            if (request_path.find("/api/") == 0) {
                string response = server->handleAPI(request_path);
                if (!response.empty()) {
                    unsigned char buffer[LWS_PRE + 4096];
                    unsigned char *p = buffer + LWS_PRE;
                    size_t n = response.length();
                    if (n > 4096) n = 4096;
                    memcpy(p, response.c_str(), n);
                    
                    // Send headers
                    if (lws_add_http_header_status(wsi, HTTP_STATUS_OK, &p, (unsigned char *)buffer + sizeof(buffer) - 1)) {
                        return -1;
                    }
                    if (lws_add_http_header_content_length(wsi, response.length(), &p, (unsigned char *)buffer + sizeof(buffer) - 1)) {
                        return -1;
                    }
                    if (lws_add_http_header_by_token(wsi, WSI_TOKEN_HTTP_CONTENT_TYPE, (unsigned char *)"application/json", 16, &p, (unsigned char *)buffer + sizeof(buffer) - 1)) {
                        return -1;
                    }
                    // Add CORS headers
                    if (lws_add_http_header_by_token(wsi, WSI_TOKEN_HTTP_ACCESS_CONTROL_ALLOW_ORIGIN, (unsigned char *)"*", 1, &p, (unsigned char *)buffer + sizeof(buffer) - 1)) {
                        return -1;
                    }
                    if (lws_finalize_http_header(wsi, &p, (unsigned char *)buffer + sizeof(buffer) - 1)) {
                        return -1;
                    }
                    if (lws_write(wsi, buffer + LWS_PRE, p - (buffer + LWS_PRE), LWS_WRITE_HTTP_HEADERS) < 0) {
                        return -1;
                    }
                    
                    // Send body
                    memcpy(buffer + LWS_PRE, response.c_str(), response.length());
                    if (lws_write(wsi, buffer + LWS_PRE, response.length(), LWS_WRITE_HTTP) < 0) {
                        return -1;
                    }
                    if (lws_http_transaction_completed(wsi)) {
                        return -1;
                    }
                    return 0;
                }
            }
            
            // Serve static files
            string file_content = server->serveFile(request_path);
            if (!file_content.empty()) {
                // Determine content type
                string content_type = "text/html";
                if (request_path.length() >= 3 && request_path.substr(request_path.length() - 3) == ".js") {
                    content_type = "application/javascript";
                } else if (request_path.length() >= 4 && request_path.substr(request_path.length() - 4) == ".css") {
                    content_type = "text/css";
                } else if (request_path.length() >= 5 && request_path.substr(request_path.length() - 5) == ".json") {
                    content_type = "application/json";
                }
                
                unsigned char buffer[LWS_PRE + 8192];
                unsigned char *p = buffer + LWS_PRE;
                
                // Send headers
                if (lws_add_http_header_status(wsi, HTTP_STATUS_OK, &p, (unsigned char *)buffer + sizeof(buffer) - 1)) {
                    return -1;
                }
                if (lws_add_http_header_content_length(wsi, file_content.length(), &p, (unsigned char *)buffer + sizeof(buffer) - 1)) {
                    return -1;
                }
                if (lws_add_http_header_by_token(wsi, WSI_TOKEN_HTTP_CONTENT_TYPE, 
                    (unsigned char *)content_type.c_str(), content_type.length(), 
                    &p, (unsigned char *)buffer + sizeof(buffer) - 1)) {
                    return -1;
                }
                // Add CORS headers for JavaScript files
                if (content_type == "application/javascript" || content_type == "text/html") {
                    if (lws_add_http_header_by_token(wsi, WSI_TOKEN_HTTP_ACCESS_CONTROL_ALLOW_ORIGIN, (unsigned char *)"*", 1, &p, (unsigned char *)buffer + sizeof(buffer) - 1)) {
                        return -1;
                    }
                }
                if (lws_finalize_http_header(wsi, &p, (unsigned char *)buffer + sizeof(buffer) - 1)) {
                    return -1;
                }
                if (lws_write(wsi, buffer + LWS_PRE, p - (buffer + LWS_PRE), LWS_WRITE_HTTP_HEADERS) < 0) {
                    return -1;
                }
                
                // Send body in chunks if needed
                size_t remaining = file_content.length();
                const char* data = file_content.c_str();
                while (remaining > 0) {
                    size_t chunk_size = (remaining > 8192) ? 8192 : remaining;
                    memcpy(buffer + LWS_PRE, data, chunk_size);
                    int n = lws_write(wsi, buffer + LWS_PRE, chunk_size, LWS_WRITE_HTTP);
                    if (n < 0) {
                        return -1;
                    }
                    data += chunk_size;
                    remaining -= chunk_size;
                }
                if (lws_http_transaction_completed(wsi)) {
                    return -1;
                }
                return 0;
            }
            
            // 404 Not Found
            lws_return_http_status(wsi, HTTP_STATUS_NOT_FOUND, NULL);
            if (lws_http_transaction_completed(wsi)) {
                return -1;
            }
            return -1;
        }
        default:
            break;
    }
    return 0;
}

// WebSocket callback
int WebServer::callback_ws(struct lws *wsi, enum lws_callback_reasons reason,
                           void *user, void *in, size_t len) {
    WebServer* server = WebServer::instance;
    if (!server) return -1;
    
    switch (reason) {
        case LWS_CALLBACK_ESTABLISHED:
            if (server->logger_ptr) {
                server->logger_ptr->log("[WebServer] WebSocket client connected");
            }
            break;
            
        case LWS_CALLBACK_RECEIVE:
            // Echo back or handle client messages
            break;
            
        case LWS_CALLBACK_CLOSED:
            if (server->logger_ptr) {
                server->logger_ptr->log("[WebServer] WebSocket client disconnected");
            }
            break;
            
        default:
            break;
    }
    return 0;
}

// Protocol definitions
static struct lws_protocols protocols[] = {
    {
        "http",
        WebServer::callback_http,
        0,
        4096,
    },
    {
        WS_PROTOCOL,
        WebServer::callback_ws,
        0,
        4096,
    },
    { NULL, NULL, 0, 0 }
};

WebServer::WebServer(int port) 
    : port(port), running(false), should_stop(false),
      graph(nullptr), bellman_ford(nullptr), logger_ptr(nullptr),
      ws_context(nullptr), has_arbitrage(false) {
    instance = this;
}

WebServer::~WebServer() {
    stop();
    instance = nullptr;
}

void WebServer::start() {
    if (running) return;
    
    should_stop = false;
    server_thread = thread(&WebServer::serverThreadFunction, this);
    
    // Wait a bit for server to start
    this_thread::sleep_for(chrono::milliseconds(100));
}

void WebServer::stop() {
    if (!running) return;
    
    should_stop = true;
    if (server_thread.joinable()) {
        server_thread.join();
    }
    
    if (ws_context) {
        lws_context_destroy((struct lws_context*)ws_context);
        ws_context = nullptr;
    }
}

void WebServer::serverThreadFunction() {
    struct lws_context_creation_info info;
    memset(&info, 0, sizeof(info));
    
    info.port = port;
    info.protocols = protocols;
    info.gid = -1;
    info.uid = -1;
    info.options = LWS_SERVER_OPTION_VALIDATE_UTF8 | LWS_SERVER_OPTION_HTTP_HEADERS_SECURITY_BEST_PRACTICES_ENFORCE;
    info.iface = NULL;  // Listen on all interfaces
    
    ws_context = lws_create_context(&info);
    if (!ws_context) {
        if (logger_ptr) {
            logger_ptr->logError("[WebServer] Failed to create context");
        } else {
            cerr << "[WebServer] Failed to create context" << endl;
        }
        return;
    }
    
    running = true;
    if (logger_ptr) {
        logger_ptr->log("[WebServer] Started on port " + to_string(port) + " - Dashboard: http://localhost:" + to_string(port));
    } else {
        cout << "[WebServer] Started on port " << port << " - Dashboard: http://localhost:" << port << endl;
    }
    
    // Service loop
    while (!should_stop && ws_context) {
        lws_service((struct lws_context*)ws_context, 50);
        this_thread::sleep_for(chrono::milliseconds(10));
    }
    
    running = false;
}

string WebServer::serveFile(const string& path) {
    // Remove leading slash
    string file_path = path;
    if (file_path[0] == '/') {
        file_path = file_path.substr(1);
    }
    
    // Security: prevent directory traversal
    if (file_path.find("..") != string::npos) {
        return "";
    }
    
    // Try multiple paths: web/ relative to project root, and relative to current directory
    vector<string> paths_to_try = {
        "../web/" + file_path,  // From build directory
        "web/" + file_path,     // From project root
        file_path                // Direct path
    };
    
    for (const auto& try_path : paths_to_try) {
        ifstream file(try_path, ios::binary);
        if (file.is_open()) {
            stringstream buffer;
            buffer << file.rdbuf();
            file.close();
            return buffer.str();
        }
    }
    
    return "";
}

string WebServer::handleAPI(const string& path) {
    json response;
    
    if (path == "/api/graph") {
        response = getGraphState();
    } else if (path == "/api/arbitrage") {
        response = getArbitrageState();
    } else if (path == "/api/market") {
        response = getMarketData();
    } else if (path == "/api/status") {
        response["status"] = "running";
        response["graph_nodes"] = graph ? graph->getNumNodes() : 0;
        response["graph_edges"] = graph ? graph->getNumEdges() : 0;
    } else {
        response["error"] = "Unknown endpoint";
    }
    
    return response.dump();
}

json WebServer::getGraphState() const {
    json j;
    
    if (!graph) {
        j["error"] = "Graph not set";
        return j;
    }
    
    // Don't lock state_mutex here - Graph methods have their own locks
    // Locking here would cause double-locking
    
    j["nodes"] = graph->getNumNodes();
    j["edges_count"] = graph->getNumEdges();
    
    vector<string> currencies = graph->getAllCurrencies();
    j["currencies"] = currencies;
    
    // Get edges snapshot
    vector<Edge> edges = graph->getEdgesSnapshot();
    json edges_array = json::array();
    for (const auto& edge : edges) {
        json edge_obj;
        edge_obj["from"] = graph->getCurrency(edge.from);
        edge_obj["to"] = graph->getCurrency(edge.to);
        edge_obj["rate"] = exp(-edge.weight);
        edge_obj["pair"] = edge.currency_pair;
        edge_obj["exchange"] = edge.exchange;
        edge_obj["timestamp"] = edge.timestamp;
        edges_array.push_back(edge_obj);
    }
    j["edges"] = edges_array;
    
    return j;
}

json WebServer::getArbitrageState() const {
    json j;
    
    lock_guard<mutex> lock(state_mutex);
    
    j["has_arbitrage"] = has_arbitrage;
    if (has_arbitrage) {
        j["cycle"] = current_arbitrage.cycle;
        j["profit_multiplier"] = current_arbitrage.profit_multiplier;
        j["profit_percent"] = current_arbitrage.profit_percent;
        j["cycle_str"] = current_arbitrage.cycle_str;
        j["timestamp"] = current_arbitrage.timestamp;
    }
    
    return j;
}

json WebServer::getMarketData() const {
    json j;
    
    lock_guard<mutex> lock(state_mutex);
    j = market_prices;
    
    return j;
}

void WebServer::updateArbitrageOpportunity(const ArbitrageOpportunity& opp) {
    {
        lock_guard<mutex> lock(state_mutex);
        current_arbitrage = opp;
        has_arbitrage = true;
    }
    
    // Broadcast via WebSocket (simplified - would need proper WebSocket handling)
    json update;
    update["type"] = "arbitrage";
    update["data"] = getArbitrageState();
    // broadcastWebSocket(update.dump());
}

void WebServer::clearArbitrageOpportunity() {
    lock_guard<mutex> lock(state_mutex);
    has_arbitrage = false;
}

void WebServer::broadcastWebSocket(const string& message) {
    // Implementation would iterate through connected WebSocket clients
    // For now, this is a placeholder
}


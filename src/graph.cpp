#include "graph.h"
#include <iostream>
#include <algorithm>
#include <sstream>
#include <cmath>
#include <shared_mutex>
using namespace std;

Graph::Graph(int nodes) : numNodes(nodes), next_node_id(0), logger_ptr(nullptr) {}

void Graph::addEdge(int from, int to, double weight, const std::string& currency_pair) {
    std::unique_lock<std::shared_mutex> lock(graph_mutex);
    long timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();
    
    // Use logarithmic weight for arbitrage detection
    double log_weight = -std::log(weight);  // Negative log for Bellman-Ford
    
    edges.push_back({from, to, log_weight, currency_pair, timestamp});
}

void Graph::updateEdge(int from, int to, double newWeight, const std::string& currency_pair) {
    std::unique_lock<std::shared_mutex> lock(graph_mutex);
    for (auto& e : edges) {
        if (e.from == from && e.to == to) {
            // Use logarithmic weight for arbitrage detection
            e.weight = -std::log(newWeight);  // Negative log for Bellman-Ford
            if (!currency_pair.empty()) {
                e.currency_pair = currency_pair;
            }
            e.timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::system_clock::now().time_since_epoch()
            ).count();
            return;
        }
    }
}

void Graph::updateEdgeByCurrencyPair(const std::string& currency_pair, double newWeight) {
    std::unique_lock<std::shared_mutex> lock(graph_mutex);
    for (auto& e : edges) {
        if (e.currency_pair == currency_pair) {
            // Use logarithmic weight for arbitrage detection
            e.weight = -std::log(newWeight);  // Negative log for Bellman-Ford
            e.timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::system_clock::now().time_since_epoch()
            ).count();
            return;
        }
    }
}

void Graph::addCurrencyPair(const std::string& base, const std::string& quote, double rate) {
    std::unique_lock<std::shared_mutex> lock(graph_mutex);
    // Add currencies if they don't exist (inline to avoid nested locks)
    if (currency_to_node.find(base) == currency_to_node.end()) {
        currency_to_node[base] = next_node_id;
        node_to_currency[next_node_id] = base;
        next_node_id++;
        numNodes = std::max(numNodes, next_node_id);
    }
    if (currency_to_node.find(quote) == currency_to_node.end()) {
        currency_to_node[quote] = next_node_id;
        node_to_currency[next_node_id] = quote;
        next_node_id++;
        numNodes = std::max(numNodes, next_node_id);
    }
    
    std::string currency_pair = base + quote;
    currency_rates[currency_pair] = rate;
    
    int base_node = currency_to_node[base];
    int quote_node = currency_to_node[quote];
    
    // Add edge from base to quote (direct rate) - inline to avoid nested locks
    long timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();
    double log_weight = -std::log(rate);
    edges.push_back({base_node, quote_node, log_weight, currency_pair, timestamp});
    
    // Add edge from quote to base (inverse rate)
    std::string inverse_pair = quote + base;
    double inverse_log_weight = -std::log(1.0 / rate);
    edges.push_back({quote_node, base_node, inverse_log_weight, inverse_pair, timestamp});
}

void Graph::updateCurrencyRate(const std::string& currency_pair, double newRate) {
    std::unique_lock<std::shared_mutex> lock(graph_mutex);
    currency_rates[currency_pair] = newRate;
    
    // Update edge by currency pair (inline to avoid nested locks)
    long timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();
    double log_weight = -std::log(newRate);
    for (auto& e : edges) {
        if (e.currency_pair == currency_pair) {
            e.weight = log_weight;
            e.timestamp = timestamp;
            break;
        }
    }
    
    // Also update inverse rate
    if (currency_pair.length() >= 6) {
        std::string base = currency_pair.substr(0, 3);
        std::string quote = currency_pair.substr(3, 3);
        std::string inverse_pair = quote + base;
        double inverse_log_weight = -std::log(1.0 / newRate);
        for (auto& e : edges) {
            if (e.currency_pair == inverse_pair) {
                e.weight = inverse_log_weight;
                e.timestamp = timestamp;
                break;
            }
        }
    }
}

double Graph::getCurrencyRate(const std::string& currency_pair) const {
    std::shared_lock<std::shared_mutex> lock(graph_mutex);
    auto it = currency_rates.find(currency_pair);
    return (it != currency_rates.end()) ? it->second : 0.0;
}

int Graph::getNodeId(const std::string& currency) const {
    std::shared_lock<std::shared_mutex> lock(graph_mutex);
    auto it = currency_to_node.find(currency);
    return (it != currency_to_node.end()) ? it->second : -1;
}

std::string Graph::getCurrency(int nodeId) const {
    std::shared_lock<std::shared_mutex> lock(graph_mutex);
    auto it = node_to_currency.find(nodeId);
    return (it != node_to_currency.end()) ? it->second : "";
}

void Graph::addCurrency(const std::string& currency) {
    std::unique_lock<std::shared_mutex> lock(graph_mutex);
    if (currency_to_node.find(currency) == currency_to_node.end()) {
        currency_to_node[currency] = next_node_id;
        node_to_currency[next_node_id] = currency;
        next_node_id++;
        numNodes = std::max(numNodes, next_node_id);
    }
}

const std::vector<Edge>& Graph::getEdges() const {
    std::shared_lock<std::shared_mutex> lock(graph_mutex);
    return edges;
}

int Graph::getNumNodes() const {
    std::shared_lock<std::shared_mutex> lock(graph_mutex);
    return numNodes;
}

int Graph::getNumEdges() const {
    std::shared_lock<std::shared_mutex> lock(graph_mutex);
    return edges.size();
}

void Graph::setLogger(Logger* logger) {
    logger_ptr = logger;
}

void Graph::printGraph() const {
    std::shared_lock<std::shared_mutex> lock(graph_mutex);
    std::stringstream ss;
    ss << "Graph with " << numNodes << " nodes and " << edges.size() << " edges:";
    
    if (logger_ptr) {
        logger_ptr->log(ss.str());
    } else {
        std::cout << ss.str() << std::endl;
    }
    
    for (const auto& edge : edges) {
        // Access node_to_currency directly while holding the shared lock
        auto it_from = node_to_currency.find(edge.from);
        auto it_to = node_to_currency.find(edge.to);
        std::string from_currency = (it_from != node_to_currency.end()) ? it_from->second : std::to_string(edge.from);
        std::string to_currency = (it_to != node_to_currency.end()) ? it_to->second : std::to_string(edge.to);
        // Convert back to original rate for display
        double original_rate = std::exp(-edge.weight);
        
        std::stringstream edge_ss;
        edge_ss << "  " << from_currency << " -> " << to_currency 
                << " (rate: " << original_rate << ", log_weight: " << edge.weight 
                << ", pair: " << edge.currency_pair << ")";
        
        if (logger_ptr) {
            logger_ptr->log(edge_ss.str());
        } else {
            std::cout << edge_ss.str() << std::endl;
        }
    }
}

std::vector<std::string> Graph::getAllCurrencies() const {
    std::shared_lock<std::shared_mutex> lock(graph_mutex);
    std::vector<std::string> currencies;
    for (const auto& pair : currency_to_node) {
        currencies.push_back(pair.first);
    }
    return currencies;
}

std::vector<Edge> Graph::getEdgesSnapshot() const {
    std::shared_lock<std::shared_mutex> lock(graph_mutex);
    return edges;
}

#include "graph.h"
#include <iostream>
#include <algorithm>
#include <sstream>
#include <cmath>

Graph::Graph(int nodes) : numNodes(nodes), next_node_id(0), logger_ptr(nullptr) {}

void Graph::addEdge(int from, int to, double weight, const std::string& currency_pair) {
    long timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();
    
    // Use logarithmic weight for arbitrage detection
    double log_weight = -std::log(weight);  // Negative log for Bellman-Ford
    
    edges.push_back({from, to, log_weight, currency_pair, timestamp});
}

void Graph::updateEdge(int from, int to, double newWeight, const std::string& currency_pair) {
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
    // Add currencies if they don't exist
    addCurrency(base);
    addCurrency(quote);
    
    std::string currency_pair = base + quote;
    currency_rates[currency_pair] = rate;
    
    int base_node = getNodeId(base);
    int quote_node = getNodeId(quote);
    
    // Add edge from base to quote (direct rate)
    addEdge(base_node, quote_node, rate, currency_pair);
    
    // Add edge from quote to base (inverse rate)
    addEdge(quote_node, base_node, 1.0 / rate, quote + base);
}

void Graph::updateCurrencyRate(const std::string& currency_pair, double newRate) {
    currency_rates[currency_pair] = newRate;
    updateEdgeByCurrencyPair(currency_pair, newRate);
    
    // Also update inverse rate
    if (currency_pair.length() >= 6) {
        std::string base = currency_pair.substr(0, 3);
        std::string quote = currency_pair.substr(3, 3);
        std::string inverse_pair = quote + base;
        updateEdgeByCurrencyPair(inverse_pair, 1.0 / newRate);
    }
}

double Graph::getCurrencyRate(const std::string& currency_pair) const {
    auto it = currency_rates.find(currency_pair);
    return (it != currency_rates.end()) ? it->second : 0.0;
}

int Graph::getNodeId(const std::string& currency) const {
    auto it = currency_to_node.find(currency);
    return (it != currency_to_node.end()) ? it->second : -1;
}

std::string Graph::getCurrency(int nodeId) const {
    auto it = node_to_currency.find(nodeId);
    return (it != node_to_currency.end()) ? it->second : "";
}

void Graph::addCurrency(const std::string& currency) {
    if (currency_to_node.find(currency) == currency_to_node.end()) {
        currency_to_node[currency] = next_node_id;
        node_to_currency[next_node_id] = currency;
        next_node_id++;
        numNodes = std::max(numNodes, next_node_id);
    }
}

const std::vector<Edge>& Graph::getEdges() const {
    return edges;
}

int Graph::getNumNodes() const {
    return numNodes;
}

int Graph::getNumEdges() const {
    return edges.size();
}

void Graph::setLogger(Logger* logger) {
    logger_ptr = logger;
}

void Graph::printGraph() const {
    std::stringstream ss;
    ss << "Graph with " << numNodes << " nodes and " << edges.size() << " edges:";
    
    if (logger_ptr) {
        logger_ptr->log(ss.str());
    } else {
        std::cout << ss.str() << std::endl;
    }
    
    for (const auto& edge : edges) {
        std::string from_currency = getCurrency(edge.from);
        std::string to_currency = getCurrency(edge.to);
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
    std::vector<std::string> currencies;
    for (const auto& pair : currency_to_node) {
        currencies.push_back(pair.first);
    }
    return currencies;
}

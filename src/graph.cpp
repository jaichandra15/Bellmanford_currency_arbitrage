#include "graph.h"
#include <iostream>
#include <algorithm>
#include <sstream>
#include <cmath>
#include <shared_mutex>
using namespace std;

Graph::Graph(int nodes) : numNodes(nodes), next_node_id(0), logger_ptr(nullptr) {}

void Graph::addEdge(int from, int to, double weight,
                    const std::string& currency_pair,
                    const std::string& exchange) {
    std::unique_lock<std::shared_mutex> lock(graph_mutex);
    long timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();
    
    // Use logarithmic weight for arbitrage detection
    double log_weight = -std::log(weight);  // Negative log for Bellman-Ford
    
    Edge e;
    e.from = from;
    e.to = to;
    e.weight = log_weight;
    e.currency_pair = currency_pair;
    e.exchange = exchange;
    e.timestamp = timestamp;
    edges.push_back(e);
}

void Graph::updateEdge(int from, int to, double newWeight,
                       const std::string& currency_pair,
                       const std::string& exchange) {
    std::unique_lock<std::shared_mutex> lock(graph_mutex);
    for (auto& e : edges) {
        if (e.from == from && e.to == to) {
            // Use logarithmic weight for arbitrage detection
            e.weight = -std::log(newWeight);  // Negative log for Bellman-Ford
            if (!currency_pair.empty()) {
                e.currency_pair = currency_pair;
            }
            if (!exchange.empty()) {
                e.exchange = exchange;
            }
            e.timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::system_clock::now().time_since_epoch()
            ).count();
            return;
        }
    }
}

void Graph::updateEdgeByCurrencyPair(const std::string& currency_pair,
                                     double newWeight,
                                     const std::string& exchange) {
    std::unique_lock<std::shared_mutex> lock(graph_mutex);
    for (auto& e : edges) {
        if (e.currency_pair == currency_pair) {
            // Use logarithmic weight for arbitrage detection
            e.weight = -std::log(newWeight);  // Negative log for Bellman-Ford
            if (!exchange.empty()) {
                e.exchange = exchange;
            }
            e.timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::system_clock::now().time_since_epoch()
            ).count();
            return;
        }
    }
}

void Graph::addCurrencyPair(const std::string& base, const std::string& quote,
                            double rate, const std::string& exchange) {
    if (rate <= 0.0) {
        return;
    }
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
    Edge direct;
    direct.from = base_node;
    direct.to = quote_node;
    direct.weight = log_weight;
    direct.currency_pair = currency_pair;
    direct.exchange = exchange;
    direct.timestamp = timestamp;
    edges.push_back(direct);
    
    // Add edge from quote to base (inverse rate)
    std::string inverse_pair = quote + base;
    double inverse_log_weight = -std::log(1.0 / rate);
    Edge inverse;
    inverse.from = quote_node;
    inverse.to = base_node;
    inverse.weight = inverse_log_weight;
    inverse.currency_pair = inverse_pair;
    inverse.exchange = exchange;
    inverse.timestamp = timestamp;
    edges.push_back(inverse);
    currency_rates[inverse_pair] = 1.0 / rate;
}

void Graph::updateCurrencyRate(const std::string& currency_pair, double newRate,
                               const std::string& exchange) {
    if (newRate <= 0.0) {
        return;
    }

    std::unique_lock<std::shared_mutex> lock(graph_mutex);

    long timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();

    currency_rates[currency_pair] = newRate;

    double forward_weight = -std::log(newRate);
    int base_node = -1;
    int quote_node = -1;

    for (auto& e : edges) {
        if (e.currency_pair == currency_pair) {
            e.weight = forward_weight;
            if (!exchange.empty()) {
                e.exchange = exchange;
            }
            e.timestamp = timestamp;
            base_node = e.from;
            quote_node = e.to;
            break;
        }
    }

    if (base_node == -1 || quote_node == -1) {
        return;
    }

    auto it_base = node_to_currency.find(base_node);
    auto it_quote = node_to_currency.find(quote_node);
    if (it_base == node_to_currency.end() || it_quote == node_to_currency.end()) {
        return;
    }

    std::string base_currency = it_base->second;
    std::string quote_currency = it_quote->second;
    std::string inverse_pair = quote_currency + base_currency;
    double inverse_rate = 1.0 / newRate;
    double inverse_weight = -std::log(inverse_rate);

    currency_rates[inverse_pair] = inverse_rate;

    bool inverse_found = false;
    for (auto& e : edges) {
        if (e.currency_pair == inverse_pair) {
            e.weight = inverse_weight;
            if (!exchange.empty()) {
                e.exchange = exchange;
            }
            e.timestamp = timestamp;
            inverse_found = true;
            break;
        }
    }

    if (!inverse_found) {
        Edge inverse;
        inverse.from = quote_node;
        inverse.to = base_node;
        inverse.weight = inverse_weight;
        inverse.currency_pair = inverse_pair;
        inverse.exchange = exchange;
        inverse.timestamp = timestamp;
        edges.push_back(inverse);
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

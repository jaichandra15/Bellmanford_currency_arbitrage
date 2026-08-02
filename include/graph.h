#ifndef GRAPH_H
#define GRAPH_H

#include <vector>
#include <string>
#include <unordered_map>
#include <shared_mutex>
#include "logger.h"
using namespace std;

struct Edge {
    int from;
    int to;
    double weight;
    std::string currency_pair;  // e.g., "BTCUSDT"
    std::string exchange;       // e.g., "binance", "coinbase"
    long timestamp;
};

class Graph {
public:
    Graph(int nodes);
    
    // Edge management
    void addEdge(int from, int to, double weight,
                 const std::string& currency_pair = "",
                 const std::string& exchange = "");
    void updateEdge(int from, int to, double newWeight,
                    const std::string& currency_pair = "",
                    const std::string& exchange = "");
    void updateEdgeByCurrencyPair(const std::string& currency_pair,
                                  double newWeight,
                                  const std::string& exchange = "");
    
    // Currency pair management
    void addCurrencyPair(const std::string& base, const std::string& quote,
                         double rate, const std::string& exchange = "");
    void updateCurrencyRate(const std::string& currency_pair, double newRate,
                            const std::string& exchange = "");
    double getCurrencyRate(const std::string& currency_pair) const;
    
    // Node management
    int getNodeId(const std::string& currency) const;
    std::string getCurrency(int nodeId) const;
    void addCurrency(const std::string& currency);
    
    // Graph queries
    const std::vector<Edge>& getEdges() const;
    std::vector<Edge> getEdgesSnapshot() const;
    int getNumNodes() const;
    int getNumEdges() const;
    
    // Utility functions
    void printGraph() const;
    void setLogger(Logger* logger);
    std::vector<std::string> getAllCurrencies() const;

private:
    int numNodes;
    std::vector<Edge> edges;
    std::unordered_map<std::string, int> currency_to_node;
    std::unordered_map<int, std::string> node_to_currency;
    std::unordered_map<std::string, double> currency_rates;
    
    int next_node_id;
    Logger* logger_ptr;
    
    // Thread-safety
    mutable std::shared_mutex graph_mutex;
};

#endif

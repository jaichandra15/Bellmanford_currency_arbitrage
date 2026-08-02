// #include "bellman_ford.h"
// #include <iostream>
// #include <limits>
// #include <unordered_set>

// BellmanFord::BellmanFord(int nodes) : numNodes(nodes) {}

// std::vector<int> BellmanFord::detectArbitrage(const Graph& graph) {
//     std::vector<double> dist(numNodes, std::numeric_limits<double>::infinity());
//     std::vector<int> parent(numNodes, -1);
    
//     // Start from node 0
//     dist[0] = 0;

//     // Relax edges V-1 times
//     for (int i = 0; i < numNodes - 1; i++) {
//         for (const auto& edge : graph.getEdges()) {
//             if (dist[edge.from] != std::numeric_limits<double>::infinity() &&
//                 dist[edge.from] + edge.weight < dist[edge.to]) {
//                 dist[edge.to] = dist[edge.from] + edge.weight;
//                 parent[edge.to] = edge.from;
//             }
//         }
//     }

//     // Check for negative cycle
//     for (const auto& edge : graph.getEdges()) {
//         if (dist[edge.from] != std::numeric_limits<double>::infinity() &&
//             dist[edge.from] + edge.weight < dist[edge.to]) {
//             std::cout << "[Arbitrage] Negative cycle detected!" << std::endl;
//             return findNegativeCycle(graph, dist);
//         }
//     }

//     return std::vector<int>(); // No arbitrage found
// }

// std::vector<int> BellmanFord::findNegativeCycle(const Graph& graph, const std::vector<double>& dist) {
//     // Find a node that can be relaxed further
//     int start_node = -1;
//     for (const auto& edge : graph.getEdges()) {
//         if (edge.from == current && 
//             dist[edge.from] != std::numeric_limits<double>::infinity() &&
//             dist[edge.from] + edge.weight < dist[edge.to]) {
//             start_node = edge.to;
//             break;
//         }
//     }
        
//     if (start_node == -1) {
//         return std::vector<int>();
//     }
    
//     // Use Floyd's cycle-finding algorithm to find the cycle
//     std::vector<int> cycle;
//     std::unordered_set<int> visited;
    
//     int current = start_node;
//     while (visited.find(current) == visited.end()) {
//         visited.insert(current);
//         cycle.push_back(current);
        
//         // Find next node in the cycle
//         bool found_next = false;
//         for (const auto& edge : graph.getEdges()) {
//             if (edge.from == current && 
//                 dist[edge.from] != std::numeric_limits<double>::infinity() &&
//                 dist[edge.from] + edge.weight < dist[edge.to]) {
//                 current = edge.to;
//                 found_next = true;
//                 break;
//             }
//         }
        
//         if (!found_next) {
//             break;
//         }
//     }
    
//     // Find the start of the cycle
//     auto cycle_start = std::find(cycle.begin(), cycle.end(), current);
//     if (cycle_start != cycle.end()) {
//         cycle.erase(cycle.begin(), cycle_start);
//     }
    
//     return cycle;
// }
#include "bellman_ford.h"
#include <iostream>
#include <limits>
#include <algorithm> // for reverse
using namespace std;

BellmanFord::BellmanFord(int nodes) : numNodes(nodes), logger_ptr(nullptr) {}

void BellmanFord::setLogger(Logger* logger) {
    logger_ptr = logger;
}

std::vector<int> BellmanFord::detectArbitrage(const Graph& graph) {
    std::vector<double> dist(numNodes, std::numeric_limits<double>::infinity());
    std::vector<int> parent(numNodes, -1);

    dist[0] = 0;
    int x = -1;

    // Relax edges V-1 times
    for (int i = 0; i < numNodes - 1; i++) {
        auto edges_snapshot = graph.getEdgesSnapshot();
        for (const auto& edge : edges_snapshot) {
            if (dist[edge.from] != std::numeric_limits<double>::infinity() &&
                dist[edge.from] + edge.weight < dist[edge.to]) {
                dist[edge.to] = dist[edge.from] + edge.weight;
                parent[edge.to] = edge.from;
            }
        }
    }

    // Check for negative cycle
    for (const auto& edge : graph.getEdgesSnapshot()) {
        if (dist[edge.from] != std::numeric_limits<double>::infinity() &&
            dist[edge.from] + edge.weight < dist[edge.to]) {
            if (logger_ptr) {
                logger_ptr->log("[Arbitrage] Negative cycle detected!");
            } else {
                std::cout << "[Arbitrage] Negative cycle detected!" << std::endl;
            }
            x = edge.to;
            return findNegativeCycle(parent, x);
        }
    }

    return std::vector<int>(); // No arbitrage found
}

std::vector<int> BellmanFord::findNegativeCycle(const std::vector<int>& parent, int start_node) {
    int x = start_node;

    // Step 1: move back V times to ensure x is in the cycle
    for (int i = 0; i < numNodes; i++) {
        x = parent[x];
    }

    // Step 2: reconstruct the cycle
    std::vector<int> cycle;
    int current = x;
    do {
        cycle.push_back(current);
        current = parent[current];
    } while (current != x && current != -1);

    cycle.push_back(x);
    std::reverse(cycle.begin(), cycle.end());

    return cycle;
}

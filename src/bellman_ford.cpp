// #include "bellman_ford.h"
// #include <iostream>
// #include <limits>
// #include <unordered_set>

// BellmanFord::BellmanFord(int nodes) : numNodes(nodes) {}

// std::vector<int> BellmanFord::detectArbitrage(const Graph& graph) {
//     std::vector<double> dist(numNodes,
//     std::numeric_limits<double>::infinity()); std::vector<int>
//     parent(numNodes, -1);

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

// std::vector<int> BellmanFord::findNegativeCycle(const Graph& graph, const
// std::vector<double>& dist) {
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
#include <algorithm> // for reverse
#include <chrono>
#include <cmath>
#include <iostream>
#include <limits>
#include <unordered_set>
using namespace std;

constexpr double EXCHANGE_FEE = 0.001;    // 0.1% per hop
constexpr long STALE_THRESHOLD_MS = 5000; // 5 seconds

BellmanFord::BellmanFord(int nodes) : numNodes(nodes), logger_ptr(nullptr) {}

void BellmanFord::setLogger(Logger *logger) { logger_ptr = logger; }

std::vector<int> BellmanFord::detectArbitrage(const Graph &graph) {
  std::vector<double> dist(numNodes, std::numeric_limits<double>::infinity());
  std::vector<int> parent(numNodes, -1);

  dist[0] = 0;
  int x = -1;

  // Pre-compute fee penalty:  -log(1 - fee)
  // Adding this to an edge's stored weight (-log(rate)) gives -log(rate * (1 -
  // fee))
  double fee_penalty = -std::log(1.0 - EXCHANGE_FEE);

  // Current time for staleness check
  long now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::system_clock::now().time_since_epoch())
                    .count();

  // Relax edges V-1 times
  for (int i = 0; i < numNodes - 1; i++) {
    auto edges_snapshot = graph.getEdgesSnapshot();
    for (const auto &edge : edges_snapshot) {
      // Skip stale edges (not updated within 5 seconds)
      if (now_ms - edge.timestamp > STALE_THRESHOLD_MS)
        continue;

      double adj_w = edge.weight + fee_penalty;
      if (dist[edge.from] != std::numeric_limits<double>::infinity() &&
          dist[edge.from] + adj_w < dist[edge.to]) {
        dist[edge.to] = dist[edge.from] + adj_w;
        parent[edge.to] = edge.from;
      }
    }
  }

  // Check for negative cycle (with fee-adjusted weights and staleness)
  auto edges_snapshot = graph.getEdgesSnapshot();
  for (const auto &edge : edges_snapshot) {
    if (now_ms - edge.timestamp > STALE_THRESHOLD_MS)
      continue;

    double adj_w = edge.weight + fee_penalty;
    if (dist[edge.from] != std::numeric_limits<double>::infinity() &&
        dist[edge.from] + adj_w < dist[edge.to]) {
      x = edge.to;
      std::vector<int> cycle = findNegativeCycle(parent, x);
      if (isValidCycle(cycle)) {
        if (logger_ptr) {
          logger_ptr->log("[Arbitrage] Negative cycle detected!");
        } else {
          std::cout << "[Arbitrage] Negative cycle detected!" << std::endl;
        }
        return cycle;
      } else {
        if (logger_ptr) {
          logger_ptr->log("[Arbitrage] Ignoring 2-node cycle candidate");
        }
      }
    }
  }

  return std::vector<int>(); // No arbitrage found
}

std::vector<int> BellmanFord::findNegativeCycle(const std::vector<int> &parent,
                                                int start_node) {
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

bool BellmanFord::isValidCycle(const std::vector<int> &cycle) const {
  if (cycle.size() < 4) { // expects start node repeated at end
    return false;
  }
  std::unordered_set<int> unique_nodes;
  for (size_t i = 0; i + 1 < cycle.size(); ++i) {
    unique_nodes.insert(cycle[i]);
  }
  return unique_nodes.size() >= 3;
}

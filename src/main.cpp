#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdlib> // for system()
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <signal.h>
#include <sstream>
#include <thread>
#include <unordered_set>
#include <vector>

#include "bellman_ford.h"
#include "graph.h"
#include "logger.h"
#include "shared_memory_graph.h"
#include "trade_executor.h"
#include "web_server.h"

using namespace std;

namespace {
constexpr bool kPrintArbitrageOpportunities =
    false; // Toggle to enable/disable arbitrage logging
}

std::atomic<bool> running(true);
Logger logger("arbitrage_detector.log");

// ── Dashboard state ──────────────────────────────────────────────────
struct DashboardState {
  // Exchange heartbeats (copied from snapshot)
  SharedMemoryGraph::ShmGraphData last_snapshot{};
  bool has_snapshot = false;

  // Best arbitrage
  std::string best_cycle_str = "(none)";
  double best_profit_pct = 0.0;
  bool has_arbitrage = false;

  // Latency tracking
  double latency_sum_us = 0.0;
  long latency_count = 0;
  double last_latency_us = 0.0;
};
static DashboardState dash;

void renderDashboard() {
  system("clear");

  std::cout << "\033[1;36m";
  std::cout
      << "╔══════════════════════════════════════════════════════════════╗"
      << std::endl;
  std::cout << "║           BELLMAN-FORD ARBITRAGE DETECTOR  v2.0             ║"
            << std::endl;
  std::cout
      << "╚══════════════════════════════════════════════════════════════╝"
      << std::endl;
  std::cout << "\033[0m" << std::endl;

  // ── Exchange Status ──
  std::cout << "\033[1;33m┌─ Exchange Status "
               "──────────────────────────────────────────┐\033[0m"
            << std::endl;
  if (dash.has_snapshot && dash.last_snapshot.num_heartbeats > 0) {
    long long now_ns =
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::high_resolution_clock::now().time_since_epoch())
            .count();

    for (std::size_t i = 0; i < dash.last_snapshot.num_heartbeats; ++i) {
      const auto &hb = dash.last_snapshot.heartbeats[i];
      std::string name(hb.exchange_name);
      double age_s = static_cast<double>(now_ns - hb.last_update_ns) / 1e9;

      std::string status;
      std::string color;
      if (age_s < 5.0) {
        status = "ONLINE";
        color = "\033[1;32m"; // green
      } else if (age_s < 10.0) {
        status = "STALE ";
        color = "\033[1;33m"; // yellow
      } else {
        status = "DOWN  ";
        color = "\033[1;31m"; // red
      }

      std::cout << "│  " << color << "● " << status << "\033[0m  " << std::left
                << std::setw(12) << name << "  (last seen " << std::fixed
                << std::setprecision(1) << age_s << "s ago)" << std::endl;
    }
  } else {
    std::cout << "│  Waiting for shared-memory data..." << std::endl;
  }
  std::cout << "\033[1;"
               "33m└───────────────────────────────────────────────────────────"
               "┘\033[0m"
            << std::endl;
  std::cout << std::endl;

  // ── Best Arbitrage Cycle ──
  std::cout << "\033[1;35m┌─ Best Arbitrage Cycle "
               "─────────────────────────────────────┐\033[0m"
            << std::endl;
  if (dash.has_arbitrage) {
    std::cout << "│  \033[1;32m" << dash.best_cycle_str << "\033[0m"
              << std::endl;
    std::cout << "│  Profit: \033[1;32m" << std::fixed << std::setprecision(4)
              << dash.best_profit_pct << "%\033[0m" << std::endl;
  } else {
    std::cout << "│  No profitable cycle detected" << std::endl;
  }
  std::cout << "\033[1;"
               "35m└───────────────────────────────────────────────────────────"
               "┘\033[0m"
            << std::endl;
  std::cout << std::endl;

  // ── Latency ──
  std::cout << "\033[1;34m┌─ System Latency "
               "───────────────────────────────────────────┐\033[0m"
            << std::endl;
  if (dash.latency_count > 0) {
    double avg_us =
        dash.latency_sum_us / static_cast<double>(dash.latency_count);
    std::cout << "│  Last Tick-to-Signal:  " << std::fixed
              << std::setprecision(2) << dash.last_latency_us << " \xC2\xB5s"
              << std::endl;
    std::cout << "│  Avg  Tick-to-Signal:  " << avg_us << " \xC2\xB5s"
              << "  (" << dash.latency_count << " samples)" << std::endl;
  } else {
    std::cout << "│  Awaiting first measurement..." << std::endl;
  }
  std::cout << "\033[1;"
               "34m└───────────────────────────────────────────────────────────"
               "┘\033[0m"
            << std::endl;
  std::cout << std::endl;

  // Graph stats
  if (dash.has_snapshot) {
    std::cout << "\033[2m  Graph: " << dash.last_snapshot.num_nodes
              << " currencies, " << dash.last_snapshot.num_edges
              << " edges\033[0m" << std::endl;
  }
  std::cout << "\033[2m  Press Ctrl+C to stop.\033[0m" << std::endl;
}

void signalHandler(int signum) {
  logger.log("Detector received signal " + std::to_string(signum) +
             ". Shutting down...");
  running = false;
}

int main() {
  logger.log("Arbitrage Detector starting...");
  logger.log("Logging to file: arbitrage_detector.log");

  std::ofstream file("detected_arbitrage.txt");
  std::ofstream time_file("time_taken.txt");

  // Set up signal handler for graceful shutdown
  signal(SIGINT, signalHandler);
  signal(SIGTERM, signalHandler);

  // Initialize Bellman-Ford algorithm
  BellmanFord bf(SharedMemoryGraph::MAX_NODES);
  bf.setLogger(&logger);

  // Initialize trade executor
  TradeExecutor executor;
  executor.setLogger(&logger);

  // Initialize and start web server
  Graph web_graph(SharedMemoryGraph::MAX_NODES);
  web_graph.setLogger(&logger);

  WebServer webServer(8080);
  webServer.setGraph(&web_graph);
  webServer.setBellmanFord(&bf);
  webServer.setLogger(&logger);
  webServer.start();
  logger.log("Web dashboard available at http://localhost:8080");

  logger.log("Starting arbitrage detection loop using shared-memory graph...");

  while (running) {
    SharedMemoryGraph::ShmGraphData snapshot{};
    if (!SharedMemoryGraph::readSnapshot(snapshot)) {
      std::this_thread::sleep_for(std::chrono::milliseconds(50));
      continue;
    }

    // Cache snapshot for dashboard
    dash.last_snapshot = snapshot;
    dash.has_snapshot = true;

    // Rebuild a fresh graph from the shared snapshot
    Graph g(SharedMemoryGraph::MAX_NODES);
    g.setLogger(&logger);
    SharedMemoryGraph::buildGraphFromSnapshot(snapshot, g);

    // Also update the web server's view
    {
      Graph web_copy(SharedMemoryGraph::MAX_NODES);
      web_copy.setLogger(&logger);
      SharedMemoryGraph::buildGraphFromSnapshot(snapshot, web_copy);
      webServer.setGraph(&web_copy);
    }

    try {
      logger.log("=== Snapshot received, checking for arbitrage ===");

      auto start = std::chrono::high_resolution_clock::now();

      std::vector<int> arbitrage_cycle = bf.detectArbitrage(g);

      auto end = std::chrono::high_resolution_clock::now();
      std::chrono::duration<double> duration = end - start;
      time_file << "Detection time: " << duration.count() << " seconds"
                << std::endl;

      if (!arbitrage_cycle.empty()) {
        std::unordered_set<int> unique_nodes;
        for (size_t i = 0; i + 1 < arbitrage_cycle.size(); ++i) {
          unique_nodes.insert(arbitrage_cycle[i]);
        }

        if (unique_nodes.size() < 3) {
          logger.log("Detected cycle ignored: fewer than 3 unique currencies");
          webServer.clearArbitrageOpportunity();
          continue;
        }

        double total_profit = 1.0;
        std::stringstream cycle_ss;
        cycle_ss << "Potential arbitrage cycle: ";

        constexpr double PER_HOP_FEE = 0.001; // 0.1% per hop
        auto edges_snapshot = g.getEdgesSnapshot();

        for (size_t i = 0; i + 1 < arbitrage_cycle.size(); ++i) {
          int current = arbitrage_cycle[i];
          int next = arbitrage_cycle[i + 1];

          std::string from_currency = g.getCurrency(current);
          std::string to_currency = g.getCurrency(next);

          if (i == 0) {
            cycle_ss << from_currency;
          }
          cycle_ss << " -> " << to_currency;

          for (const auto &edge : edges_snapshot) {
            if (edge.from == current && edge.to == next) {
              double rate = std::exp(-edge.weight);
              total_profit *= rate * (1.0 - PER_HOP_FEE);
              break;
            }
          }
        }

        // --- Tick-to-Signal latency ---
        auto signal_time = std::chrono::high_resolution_clock::now();
        long long signal_ns =
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                signal_time.time_since_epoch())
                .count();
        double latency_us =
            static_cast<double>(signal_ns - snapshot.write_timestamp_ns) /
            1000.0;
        dash.last_latency_us = latency_us;
        dash.latency_sum_us += latency_us;
        dash.latency_count++;
        {
          std::stringstream lat_ss;
          lat_ss << "[Latency] Tick-to-Signal: " << std::fixed
                 << std::setprecision(2) << latency_us << " \xC2\xB5s";
          logger.log(lat_ss.str());
        }

        // Profit threshold: only flag if > 0.05% net profit after fees
        const double MIN_PROFIT_MULTIPLIER = 1.0005;

        if (total_profit > MIN_PROFIT_MULTIPLIER) {
          double profit_percent = (total_profit - 1.0) * 100.0;

          if (kPrintArbitrageOpportunities) {
            logger.logArbitrage("ARBITRAGE OPPORTUNITY DETECTED!");
            file << "Detected arbitrage: " << std::endl;
            file << cycle_ss.str() << std::endl;
            logger.log(cycle_ss.str());

            std::stringstream profit_ss;
            profit_ss << "Total profit multiplier: " << total_profit << " ("
                      << std::fixed << std::setprecision(4) << profit_percent
                      << "%)";
            logger.log(profit_ss.str());
            file << profit_ss.str() << std::endl;
          }

          // --- Trade Simulation ---
          executor.simulateExecution(arbitrage_cycle, g, 1000.0);

          // Update dashboard
          dash.best_cycle_str = cycle_ss.str();
          dash.best_profit_pct = profit_percent;
          dash.has_arbitrage = true;

          ArbitrageOpportunity opp;
          opp.cycle = arbitrage_cycle;
          opp.profit_multiplier = total_profit;
          opp.profit_percent = profit_percent;
          opp.cycle_str = cycle_ss.str();
          opp.timestamp =
              std::chrono::duration_cast<std::chrono::milliseconds>(
                  std::chrono::system_clock::now().time_since_epoch())
                  .count();
          webServer.updateArbitrageOpportunity(opp);

        } else {
          std::stringstream info_ss;
          info_ss << "Cycle detected but not profitable: " << cycle_ss.str()
                  << " (multiplier: " << total_profit << ", needs > "
                  << MIN_PROFIT_MULTIPLIER << ")";
          logger.log(info_ss.str());
        }
      } else {
        logger.log("No arbitrage opportunities found.");
        dash.has_arbitrage = false;
        webServer.clearArbitrageOpportunity();
      }

      logger.log("==========================================");

    } catch (const std::exception &e) {
      logger.logError("Error in detector loop: " + std::string(e.what()));
      std::this_thread::sleep_for(std::chrono::seconds(1));
    }

    // Render CLI dashboard
    renderDashboard();

    // Run detection loop roughly every 100ms
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }

  logger.log("Detector shutting down...");
  webServer.stop();

  logger.log("Arbitrage Detector stopped.");
  return 0;
}

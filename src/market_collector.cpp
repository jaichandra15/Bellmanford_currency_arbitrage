#include <atomic>
#include <chrono>
#include <iostream>
#include <signal.h>
#include <thread>
#include <vector>

#include "coinbase_client.h" // Coinbase WebSocket client
#include "graph.h"
#include "logger.h"
#include "shared_memory_graph.h"
#include "websocket_handler.h" // Binance WebSocket client
#include <boost/interprocess/shared_memory_object.hpp>

using namespace std;

static std::atomic<bool> collector_running(true);
static Logger collector_logger("market_collector.log");

void collectorSignalHandler(int signum) {
  collector_logger.log("Collector received signal " + std::to_string(signum) +
                       ". Shutting down...");
  collector_running = false;
}

int main() {
  collector_logger.log("Market Collector starting...");

  // Set up signal handler for graceful shutdown
  signal(SIGINT, collectorSignalHandler);
  signal(SIGTERM, collectorSignalHandler);

  // Graceful recovery: do NOT remove existing shared memory on startup.
  // writeSnapshot uses open_or_create, so a restarting collector safely
  // re-attaches to the existing segment without corrupting it.

  // Initialize graph
  Graph g(SharedMemoryGraph::MAX_NODES);
  g.setLogger(&collector_logger);

  // Initialize Binance WebSocket client
  WebSocketHandler binance("wss://stream.binance.com:9443");
  binance.setLogger(&collector_logger);
  binance.setGraph(&g);

  // Initialize Coinbase WebSocket client
  CoinbaseClient coinbase;
  coinbase.setLogger(&collector_logger);
  coinbase.setGraph(&g);

  collector_logger.log("Connecting to Binance and Coinbase WebSockets...");
  binance.connect();
  coinbase.connect();
  std::this_thread::sleep_for(std::chrono::seconds(2));

  std::vector<std::string> symbols = {
      "BTCUSDT", "ETHUSDT",  "BNBUSDT", "ADAUSDT", "SOLUSDT",
      "DOTUSDT", "LINKUSDT", "LTCUSDT", "BCHUSDT", "XRPUSDT"};

  collector_logger.log("Subscribing Binance to " +
                       std::to_string(symbols.size()) + " trading pairs...");
  binance.subscribeMultiple(symbols);

  // Coinbase uses product_ids like "BTC-USD"
  std::vector<std::string> cb_products = {"BTC-USD", "ETH-USD", "LTC-USD"};
  collector_logger.log("Subscribing Coinbase to " +
                       std::to_string(cb_products.size()) + " products...");
  coinbase.subscribeMultiple(cb_products);

  collector_logger.log("Market Collector running; publishing graph snapshots "
                       "to shared memory...");

  // Periodically publish graph snapshot into shared memory
  while (collector_running) {
    SharedMemoryGraph::writeSnapshot(g);

    // Update heartbeats for each connected exchange
    SharedMemoryGraph::updateHeartbeat("binance");
    SharedMemoryGraph::updateHeartbeat("coinbase");

    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }

  collector_logger.log("Collector shutting down, disconnecting WebSockets...");
  binance.disconnect();
  coinbase.disconnect();
  // Clean up shared memory segment on graceful shutdown
  boost::interprocess::shared_memory_object::remove(
      SharedMemoryGraph::SEGMENT_NAME);
  collector_logger.log("Market Collector stopped.");
  return 0;
}

#include <iostream>
#include <vector>
#include <thread>
#include <chrono>
#include <signal.h>
#include <atomic>
#include <fstream>
#include <sstream>
#include <ctime>
#include <iomanip>
#include "websocket_handler.h"
#include "bellman_ford.h"
#include "graph.h"
#include "trade_executor.h"
#include "logger.h"

std::atomic<bool> running(true);
Logger logger("arbitrage_bot.log");

void signalHandler(int signum) {
    logger.log("Received signal " + std::to_string(signum) + ". Shutting down...");
    running = false;
}

void marketDataCallback(const MarketData& data) {
    std::stringstream ss;
    ss << "[Callback] Market data received for " << data.symbol 
       << " - Price: " << data.price;
    logger.log(ss.str());
}

int main() {
    
    logger.log("Currency Arbitrage Bot Starting...");
    logger.log("Logging to file: arbitrage_bot.log");
    std::ofstream file("detected_arbitrage.txt");
    std::ofstream time_file("time_taken.txt");
   
    // Set up signal handler for graceful shutdown
    signal(SIGINT, signalHandler);
    signal(SIGTERM, signalHandler);

    // 1. Initialize graph with support for multiple currencies
    Graph g(100);  // Support up to 100 currencies
    
    // Set logger for graph operations
    g.setLogger(&logger);
    
    // 2. Initialize Bellman-Ford algorithm
    BellmanFord bf(100);
    
    // Set logger for Bellman-Ford operations
    bf.setLogger(&logger);
    
    // 3. Setup WebSocket connection to Binance
    WebSocketHandler ws("wss://stream.binance.com:9443");
    
    // Set logger for WebSocket operations
    ws.setLogger(&logger);
    
    // Set the graph for automatic updates
    ws.setGraph(&g);
    
    // Set callback for market data
    ws.setMarketDataCallback(marketDataCallback);
    
    // 4. Connect to WebSocket
    logger.log("Connecting to Binance WebSocket...");
    ws.connect();
    
    // Wait a moment for connection to establish
    std::this_thread::sleep_for(std::chrono::seconds(2));
    
    // 5. Subscribe to popular cryptocurrency pairs
    std::vector<std::string> symbols = {
        "BTCUSDT", "ETHUSDT", "BNBUSDT", "ADAUSDT", "SOLUSDT",
        "DOTUSDT", "LINKUSDT", "LTCUSDT", "BCHUSDT", "XRPUSDT"
    };
    
    logger.log("Subscribing to " + std::to_string(symbols.size()) + " trading pairs...");
    ws.subscribeMultiple(symbols);
    
    // 6. Initialize trade executor
    TradeExecutor executor;
    
    // Set logger for trade operations
    executor.setLogger(&logger);
    
    // 7. Main loop for arbitrage detection
    logger.log("Starting arbitrage detection loop...");
    int arbitrage_check_counter = 0;
    
    while (running) {
        try {
            // Check for arbitrage opportunities every 5 seconds
            if (arbitrage_check_counter++ % 50 == 0) {  // Every 5 seconds (50 * 100ms)
                logger.log("=== Checking for arbitrage opportunities ===");
                
                // Print current graph state
                g.printGraph();  // This output is now automatically logged
                auto start = std::chrono::high_resolution_clock::now();

                // Run Bellman-Ford algorithm to detect arbitrage
                std::vector<int> arbitrage_cycle = bf.detectArbitrage(g);
                auto end = std::chrono::high_resolution_clock::now();
                std::chrono::duration<double> duration = end - start;
                time_file << "Time taken: " << duration.count() << " seconds" << std::endl;
                if (!arbitrage_cycle.empty()) {
                    // Calculate total profit multiplier for the cycle
                    double total_profit = 1.0;
                    std::stringstream cycle_ss;
                    cycle_ss << "Potential arbitrage cycle: ";
                    
                    for (size_t i = 0; i < arbitrage_cycle.size(); ++i) {
                        int current = arbitrage_cycle[i];
                        int next = arbitrage_cycle[(i + 1) % arbitrage_cycle.size()];
                        
                        std::string from_currency = g.getCurrency(current);
                        std::string to_currency = g.getCurrency(next);
                        
                        cycle_ss << from_currency;
                        if (i < arbitrage_cycle.size() - 1) {
                            cycle_ss << " -> ";
                        }
                        
                        // Calculate profit for this edge (convert from log weight back to rate)
                        for (const auto& edge : g.getEdges()) {
                            if (edge.from == current && edge.to == next) {
                                double rate = std::exp(-edge.weight);  // Convert log weight back to rate
                                total_profit *= rate;
                                break;
                            }
                        }
                    }
                    
                    // Only report arbitrage if profit multiplier is greater than 1
                    // In real trading, you'd want a threshold > 1.001 or 1.01 to account for fees
                    const double MIN_PROFIT_MULTIPLIER = 1.0001;  // 0.01% minimum profit
                    
                    if (total_profit > MIN_PROFIT_MULTIPLIER) {
                        double profit_percent = (total_profit - 1.0) * 100.0;
                        
                        logger.logArbitrage("ARBITRAGE OPPORTUNITY DETECTED!");
                        file << "Detected arbitrage: " << std::endl;
                        file << cycle_ss.str() << std::endl;
                        logger.log(cycle_ss.str());
                        
                        std::stringstream profit_ss;
                        profit_ss << "Total profit multiplier: " << total_profit 
                                   << " (" << std::fixed << std::setprecision(4) << profit_percent << "% profit)";
                        logger.log(profit_ss.str());
                        file << profit_ss.str() << std::endl;
                        
                        // Execute trades (in a real scenario, you'd add more validation)
                        logger.log("Executing arbitrage trades...");
                        file.close();
                        time_file.close();
                        // executor.executeArbitrage(arbitrage_cycle, g);
                    } else {
                        // Cycle detected but not profitable (profit <= 1 or below threshold)
                        std::stringstream info_ss;
                        info_ss << "Cycle detected but not profitable: " << cycle_ss.str() 
                                << " (multiplier: " << total_profit << ", needs > " << MIN_PROFIT_MULTIPLIER << ")";
                        logger.log(info_ss.str());
                    }
                } else {
                    logger.log("No arbitrage opportunities found.");
                }
                
                logger.log("==========================================");
            }
            
            // Sleep for 100ms
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            
        } catch (const std::exception& e) {
            logger.logError("Error in main loop: " + std::string(e.what()));
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }
    }
    
    // 8. Cleanup
    logger.log("Shutting down...");
    ws.disconnect();
    
    logger.log("Currency Arbitrage Bot stopped.");
    return 0;
}

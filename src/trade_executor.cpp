#include "trade_executor.h"
#include <cmath>
#include <iomanip>
#include <iostream>
#include <sstream>
using namespace std;

TradeExecutor::TradeExecutor() : logger_ptr(nullptr) {}

void TradeExecutor::setLogger(Logger *logger) { logger_ptr = logger; }

void TradeExecutor::placeOrder(const std::string &pair, const std::string &side,
                               double amount) {
  std::stringstream ss;
  ss << "[Trade] Placing " << side << " order for " << amount << " of " << pair;

  if (logger_ptr) {
    logger_ptr->log(ss.str());
  } else {
    std::cout << ss.str() << std::endl;
  }

  // TODO: Implement actual API call
}

void TradeExecutor::simulateExecution(const std::vector<int> &cycle,
                                      const Graph &graph,
                                      double initial_amount) {
  constexpr double FEE = 0.001; // 0.1% per hop

  auto log = [&](const std::string &msg) {
    if (logger_ptr) {
      logger_ptr->log(msg);
    } else {
      std::cout << msg << std::endl;
    }
  };

  log("[TradeSimulation] === Simulating execution for $" +
      std::to_string(initial_amount) + " USDT ===");

  double balance = initial_amount;
  auto edges = graph.getEdgesSnapshot();

  for (size_t i = 0; i + 1 < cycle.size(); ++i) {
    int from = cycle[i];
    int to = cycle[i + 1];
    std::string from_currency = graph.getCurrency(from);
    std::string to_currency = graph.getCurrency(to);

    bool found = false;
    for (const auto &e : edges) {
      if (e.from == from && e.to == to) {
        double rate = std::exp(-e.weight);
        double post_fee = balance * rate * (1.0 - FEE);

        std::stringstream ss;
        ss << "[TradeSimulation]   Hop " << (i + 1) << ": " << from_currency
           << " -> " << to_currency << "  rate=" << std::fixed
           << std::setprecision(8) << rate << "  fee=" << (FEE * 100.0) << "%"
           << "  " << std::setprecision(4) << balance << " -> " << post_fee;
        log(ss.str());

        balance = post_fee;
        found = true;
        break;
      }
    }

    if (!found) {
      log("[TradeSimulation]   WARNING: No edge found for " + from_currency +
          " -> " + to_currency + "; aborting simulation.");
      return;
    }
  }

  double profit = balance - initial_amount;
  double profit_pct = (profit / initial_amount) * 100.0;

  std::stringstream result;
  result << "[TradeSimulation] === Result: Start=$" << std::fixed
         << std::setprecision(4) << initial_amount << "  End=$" << balance
         << "  Profit=$" << profit << " (" << std::setprecision(4) << profit_pct
         << "%) ===";
  log(result.str());
}

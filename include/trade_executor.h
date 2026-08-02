#ifndef TRADE_EXECUTOR_H
#define TRADE_EXECUTOR_H

#include "graph.h"
#include "logger.h"
#include <string>
#include <vector>
using namespace std;

class TradeExecutor {
public:
  TradeExecutor();
  void placeOrder(const std::string &pair, const std::string &side,
                  double amount);
  void simulateExecution(const std::vector<int> &cycle, const Graph &graph,
                         double initial_amount = 1000.0);
  void setLogger(Logger *logger);

private:
  Logger *logger_ptr;
};

#endif

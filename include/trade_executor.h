#ifndef TRADE_EXECUTOR_H
#define TRADE_EXECUTOR_H

#include <string>
#include "logger.h"
using namespace std;

class TradeExecutor {
public:
    TradeExecutor();
    void placeOrder(const std::string& pair, const std::string& side, double amount);
    void setLogger(Logger* logger);

private:
    Logger* logger_ptr;
};

#endif

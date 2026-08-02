#include "trade_executor.h"
#include <iostream>
#include <sstream>
using namespace std;

TradeExecutor::TradeExecutor() : logger_ptr(nullptr) {}

void TradeExecutor::setLogger(Logger* logger) {
    logger_ptr = logger;
}

void TradeExecutor::placeOrder(const std::string& pair, const std::string& side, double amount) {
    std::stringstream ss;
    ss << "[Trade] Placing " << side << " order for " << amount << " of " << pair;
    
    if (logger_ptr) {
        logger_ptr->log(ss.str());
    } else {
        std::cout << ss.str() << std::endl;
    }
    
    // TODO: Implement actual API call
}

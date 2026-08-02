#ifndef EXCHANGE_CLIENT_H
#define EXCHANGE_CLIENT_H

#include <string>
#include <vector>

class Graph;
class Logger;

// Abstract exchange client interface for multi-exchange support.
class ExchangeClient {
public:
    virtual ~ExchangeClient() = default;

    virtual void connect() = 0;
    virtual void disconnect() = 0;

    virtual void subscribe(const std::string& symbol) = 0;
    virtual void subscribeMultiple(const std::vector<std::string>& symbols) = 0;

    virtual void setGraph(Graph* graph) = 0;
    virtual void setLogger(Logger* logger) = 0;
};

#endif


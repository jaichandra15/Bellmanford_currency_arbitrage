#ifndef BELLMAN_FORD_H
#define BELLMAN_FORD_H

#include "graph.h"
#include <vector>
#include "logger.h"
using namespace std;

class BellmanFord {
public:
    BellmanFord(int nodes);
    std::vector<int> detectArbitrage(const Graph& graph);
    void setLogger(Logger* logger);

private:
    int numNodes;
    Logger* logger_ptr;
    // std::vector<int> findNegativeCycle(const Graph& graph, const std::vector<double>& dist);
    std::vector<int> findNegativeCycle(const std::vector<int>& parent, const int start_node);
    bool isValidCycle(const std::vector<int>& cycle) const;

};

#endif

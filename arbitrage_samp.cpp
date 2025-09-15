#include <iostream>
#include <vector>
#include <unordered_map>
#include <cmath>
#include <limits>
#include <stack>
using namespace std;

struct Edge {
    int from;
    int to;
    double weight; // -log(rate)
};

void printCycle(vector<int>& parent, int start, int vertex, const unordered_map<int, string>& id_to_currency, const vector<vector<double>>& rate_graph) {
    vector<int> cycle;
    int current = vertex;

    // To detect the cycle start
    for (int i = 0; i < parent.size(); i++) current = parent[current];

    int cycle_start = current;
    cycle.push_back(cycle_start);
    current = parent[cycle_start];

    while (current != cycle_start) {
        cycle.push_back(current);
        current = parent[current];
    }
    cycle.push_back(cycle_start);
    reverse(cycle.begin(), cycle.end());

    cout << "Arbitrage Opportunity Found:\n";
    double product = 1.0;
    for (size_t i = 0; i < cycle.size() - 1; ++i) {
        string from = id_to_currency.at(cycle[i]);
        string to = id_to_currency.at(cycle[i+1]);
        double rate = rate_graph[cycle[i]][cycle[i+1]];
        cout << from << " -> ";
        product *= rate;
    }
    cout << id_to_currency.at(cycle.back()) << endl;

    double profit_percent = (product - 1.0) * 100.0;
    cout << "Profit: " << profit_percent << "%\n";
}

int main() {
    unordered_map<string, int> currency_to_id = {
        {"USD", 0}, {"EUR", 1}, {"JPY", 2}, {"GBP", 3}, {"INR", 4}
    };
    unordered_map<int, string> id_to_currency = {
        {0, "USD"}, {1, "EUR"}, {2, "JPY"}, {3, "GBP"}, {4, "INR"}
    };

    const int V = 5;
    vector<vector<double>> exchange_rates(V, vector<double>(V, -1));

    // Sample exchange rates
    exchange_rates[0][1] = 0.9;   // USD -> EUR
    exchange_rates[1][2] = 130;   // EUR -> JPY
    exchange_rates[2][0] = 0.0095; // JPY -> USD
    exchange_rates[0][3] = 0.75;  // USD -> GBP
    exchange_rates[3][4] = 100;   // GBP -> INR
    exchange_rates[4][0] = 0.012; // INR -> USD
    exchange_rates[1][4] = 88;    // EUR -> INR
    exchange_rates[2][4] = 0.65;  // JPY -> INR
    exchange_rates[4][2] = 1.4;   // INR -> JPY
    exchange_rates[3][1] = 1.1;   // GBP -> EUR

    vector<Edge> edges;
    for (int i = 0; i < V; ++i)
        for (int j = 0; j < V; ++j)
            if (exchange_rates[i][j] > 0)
                edges.push_back({i, j, -log(exchange_rates[i][j])});

    vector<double> dist(V, numeric_limits<double>::max());
    vector<int> parent(V, -1);
    dist[0] = 0;

    int x = -1;
    for (int i = 0; i < V; ++i) {
        x = -1;
        for (const auto& edge : edges) {
            if (dist[edge.from] + edge.weight < dist[edge.to]) {
                dist[edge.to] = dist[edge.from] + edge.weight;
                parent[edge.to] = edge.from;
                x = edge.to;
            }
        }
    }

    if (x == -1) {
        cout << "No arbitrage opportunity found.\n";
    } else {
        printCycle(parent, 0, x, id_to_currency, exchange_rates);
    }

    return 0;
}

#ifndef SHARED_MEMORY_GRAPH_H
#define SHARED_MEMORY_GRAPH_H

#include "graph.h"
#include <cstddef>
#include <string>

// Shared-memory representation of the currency graph for cross-process access.
// This uses Boost.Interprocess managed_shared_memory plus a named upgradable
// mutex to allow multiple readers and single-writer semantics.

namespace SharedMemoryGraph {

// Tunable limits for shared graph size
static const std::size_t MAX_NODES = 256;
static const std::size_t MAX_EDGES = 4096;
static const std::size_t MAX_CURRENCY_LEN = 16;
static const std::size_t MAX_PAIR_LEN = 24;
static const std::size_t MAX_EXCHANGE_LEN = 16;
static const std::size_t MAX_EXCHANGES = 8;
static constexpr std::size_t CACHE_LINE = 64;

// Names for shared-memory artifacts
extern const char *SEGMENT_NAME;
extern const char *GRAPH_OBJECT_NAME;
extern const char *MUTEX_NAME;

// Aligned to cache-line boundary so Bellman-Ford iterations avoid
// false-sharing. sizeof(ShmEdge) = 4+4+8+24+16+8 = 64 bytes — exactly one cache
// line.
struct alignas(CACHE_LINE) ShmEdge {
  int from;
  int to;
  double weight;
  char currency_pair[MAX_PAIR_LEN];
  char exchange[MAX_EXCHANGE_LEN];
  long timestamp;
};

struct ShmHeartbeat {
  char exchange_name[MAX_EXCHANGE_LEN];
  long long last_update_ns; // nanosecond epoch timestamp
};

struct alignas(CACHE_LINE) ShmGraphData {
  std::size_t num_nodes;
  std::size_t num_edges;
  long long write_timestamp_ns; // for Tick-to-Signal latency
  std::size_t num_heartbeats;
  ShmHeartbeat heartbeats[MAX_EXCHANGES]; // per-exchange heartbeats
  // Node index -> currency code
  char currencies[MAX_NODES][MAX_CURRENCY_LEN];
  ShmEdge edges[MAX_EDGES];
};

// Writer-side: export current in-process Graph into shared memory snapshot.
// Returns true on success, false on failure (e.g. Boost not available).
bool writeSnapshot(const Graph &g);

// Reader-side: import current shared-memory snapshot into plain struct.
// Returns true if snapshot was read successfully, false otherwise.
bool readSnapshot(ShmGraphData &out);

// Update heartbeat timestamp for a specific exchange.
bool updateHeartbeat(const std::string &exchange);

// Helper to rebuild an in-process Graph from a shared snapshot.
void buildGraphFromSnapshot(const ShmGraphData &snapshot, Graph &g);

} // namespace SharedMemoryGraph

#endif

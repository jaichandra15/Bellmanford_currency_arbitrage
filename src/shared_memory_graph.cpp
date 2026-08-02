#include "shared_memory_graph.h"

#include <chrono>
#include <cstring>
#include <iostream>

#include <boost/interprocess/managed_shared_memory.hpp>
#include <boost/interprocess/sync/interprocess_upgradable_mutex.hpp>
#include <boost/interprocess/sync/sharable_lock.hpp>

using namespace SharedMemoryGraph;
namespace bip = boost::interprocess;

namespace SharedMemoryGraph {

const char *SEGMENT_NAME = "ArbitrageGraph";
const char *GRAPH_OBJECT_NAME = "graph_data";
const char *MUTEX_NAME = "graph_rw_mutex";

namespace {

// Internal helper to safely copy C++ string into fixed-size C buffer
template <std::size_t N>
void copyStringToBuffer(const std::string &src, char (&dest)[N]) {
  std::memset(dest, 0, N);
  std::strncpy(dest, src.c_str(), N - 1);
}

// Lock profiling: measure time spent acquiring locks.
// Prints a warning if lock acquisition takes longer than 1ms.
inline void
profileLockWait(const char *caller,
                const std::chrono::high_resolution_clock::time_point &before,
                const std::chrono::high_resolution_clock::time_point &after) {
  auto wait_us =
      std::chrono::duration_cast<std::chrono::microseconds>(after - before)
          .count();
  if (wait_us > 1000) { // > 1ms
    std::cerr << "[LockProfile] " << caller << ": lock acquired in " << wait_us
              << " \xC2\xB5s (SLOW)" << std::endl;
  }
}

// -----------------------------------------------------------------------
// LOCK-FREE PROPOSAL (seqlock):
// If profiling reveals interprocess_upgradable_mutex contention, the
// segment can switch to a seqlock pattern:
//   1. Writer increments an atomic<uint64_t> seq counter (odd = writing).
//   2. Writer writes data, then increments seq again (even = stable).
//   3. Readers copy data, then verify seq is even and unchanged.
//      If not, spin-retry.  This eliminates lock acquisition on the
//      reader side entirely, reducing Tick-to-Signal latency.
// -----------------------------------------------------------------------

} // namespace

bool writeSnapshot(const Graph &g) {
  try {
    // Create or open the shared memory segment
    bip::managed_shared_memory segment(bip::open_or_create, SEGMENT_NAME,
                                       10 * 1024 * 1024); // 10MB

    // Create or find the shared graph data object
    ShmGraphData *data =
        segment.find_or_construct<ShmGraphData>(GRAPH_OBJECT_NAME)();

    // Create or find the upgradable mutex inside the segment
    bip::interprocess_upgradable_mutex *mutex =
        segment.find_or_construct<bip::interprocess_upgradable_mutex>(
            MUTEX_NAME)();

    auto lock_t0 = std::chrono::high_resolution_clock::now();
    bip::scoped_lock<bip::interprocess_upgradable_mutex> lock(*mutex);
    profileLockWait("writeSnapshot", lock_t0,
                    std::chrono::high_resolution_clock::now());

    // Populate snapshot from Graph
    std::size_t num_nodes = static_cast<std::size_t>(g.getNumNodes());
    if (num_nodes > MAX_NODES) {
      num_nodes = MAX_NODES;
    }

    data->num_nodes = num_nodes;

    // Node index -> currency code
    for (std::size_t i = 0; i < num_nodes; ++i) {
      std::string cur = g.getCurrency(static_cast<int>(i));
      copyStringToBuffer(cur, data->currencies[i]);
    }

    auto edges = g.getEdgesSnapshot();
    std::size_t num_edges = edges.size();
    if (num_edges > MAX_EDGES) {
      num_edges = MAX_EDGES;
    }
    data->num_edges = num_edges;

    // Stamp write timestamp for Tick-to-Signal latency measurement
    data->write_timestamp_ns =
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::high_resolution_clock::now().time_since_epoch())
            .count();

    for (std::size_t i = 0; i < num_edges; ++i) {
      const auto &e = edges[i];
      ShmEdge &se = data->edges[i];
      se.from = e.from;
      se.to = e.to;
      se.weight = e.weight;
      se.timestamp = e.timestamp;
      copyStringToBuffer(e.currency_pair, se.currency_pair);
      copyStringToBuffer(e.exchange, se.exchange);
    }

    return true;
  } catch (const std::exception &e) {
    std::cerr << "[SharedMemoryGraph] writeSnapshot error: " << e.what()
              << std::endl;
    return false;
  }
}

bool readSnapshot(ShmGraphData &out) {
  try {
    bip::managed_shared_memory segment(bip::open_only, SEGMENT_NAME);

    ShmGraphData *data = segment.find<ShmGraphData>(GRAPH_OBJECT_NAME).first;
    if (!data) {
      return false;
    }

    bip::interprocess_upgradable_mutex *mutex =
        segment.find_or_construct<bip::interprocess_upgradable_mutex>(
            MUTEX_NAME)();

    auto lock_t0 = std::chrono::high_resolution_clock::now();
    bip::sharable_lock<bip::interprocess_upgradable_mutex> lock(*mutex);
    profileLockWait("readSnapshot", lock_t0,
                    std::chrono::high_resolution_clock::now());

    // Copy out snapshot
    out = *data;
    return true;
  } catch (const std::exception &e) {
    std::cerr << "[SharedMemoryGraph] readSnapshot error: " << e.what()
              << std::endl;
    return false;
  }
}

void buildGraphFromSnapshot(const ShmGraphData &snapshot, Graph &g) {
  // Rebuild nodes
  for (std::size_t i = 0; i < snapshot.num_nodes; ++i) {
    std::string currency(snapshot.currencies[i]);
    if (!currency.empty()) {
      g.addCurrency(currency);
    }
  }

  // Rebuild edges using raw weights
  for (std::size_t i = 0; i < snapshot.num_edges; ++i) {
    const ShmEdge &se = snapshot.edges[i];
    // Graph::addEdge expects "weight" as a rate and internally converts to
    // log-weight, but in our model Graph stores negative-log(weight) already.
    // So here we pass exp(-stored_weight) so that the internal conversion
    // reproduces the same value.
    double rate = std::exp(-se.weight);
    g.addEdge(se.from, se.to, rate, std::string(se.currency_pair),
              std::string(se.exchange));
  }
}

bool updateHeartbeat(const std::string &exchange) {
  try {
    bip::managed_shared_memory segment(bip::open_only, SEGMENT_NAME);

    ShmGraphData *data = segment.find<ShmGraphData>(GRAPH_OBJECT_NAME).first;
    if (!data) {
      return false;
    }

    bip::interprocess_upgradable_mutex *mutex =
        segment.find_or_construct<bip::interprocess_upgradable_mutex>(
            MUTEX_NAME)();

    auto lock_t0 = std::chrono::high_resolution_clock::now();
    bip::scoped_lock<bip::interprocess_upgradable_mutex> lock(*mutex);
    profileLockWait("updateHeartbeat", lock_t0,
                    std::chrono::high_resolution_clock::now());

    long long now_ns =
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::high_resolution_clock::now().time_since_epoch())
            .count();

    // Find existing slot or use next empty one
    for (std::size_t i = 0; i < data->num_heartbeats; ++i) {
      if (std::strncmp(data->heartbeats[i].exchange_name, exchange.c_str(),
                       MAX_EXCHANGE_LEN) == 0) {
        data->heartbeats[i].last_update_ns = now_ns;
        return true;
      }
    }

    // New exchange — add if space remains
    if (data->num_heartbeats < MAX_EXCHANGES) {
      auto &hb = data->heartbeats[data->num_heartbeats];
      std::memset(hb.exchange_name, 0, MAX_EXCHANGE_LEN);
      std::strncpy(hb.exchange_name, exchange.c_str(), MAX_EXCHANGE_LEN - 1);
      hb.last_update_ns = now_ns;
      data->num_heartbeats++;
      return true;
    }

    return false; // no room
  } catch (const std::exception &e) {
    std::cerr << "[SharedMemoryGraph] updateHeartbeat error: " << e.what()
              << std::endl;
    return false;
  }
}

} // namespace SharedMemoryGraph

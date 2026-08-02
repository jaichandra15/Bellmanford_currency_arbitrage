#include <atomic>
#include <chrono>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <signal.h>
#include <sstream>
#include <thread>

#include "logger.h"
#include "shared_memory_graph.h"

using namespace std;

static std::atomic<bool> monitor_running(true);
static Logger monitor_logger("system_monitor.log");

// How often the watchdog checks heartbeats (seconds)
static constexpr int CHECK_INTERVAL_S = 1;

// If an exchange hasn't updated in this many seconds, it's considered dead
static constexpr long long CRITICAL_THRESHOLD_NS =
    10LL * 1'000'000'000LL; // 10 seconds

void monitorSignalHandler(int signum) {
  monitor_logger.log("Monitor received signal " + std::to_string(signum) +
                     ". Shutting down...");
  monitor_running = false;
}

int main() {
  monitor_logger.log("System Monitor (Watchdog) starting...");

  signal(SIGINT, monitorSignalHandler);
  signal(SIGTERM, monitorSignalHandler);

  monitor_logger.log("Watching shared-memory heartbeats every " +
                     std::to_string(CHECK_INTERVAL_S) +
                     "s.  "
                     "CRITICAL threshold: " +
                     std::to_string(CRITICAL_THRESHOLD_NS / 1'000'000'000LL) +
                     "s.");

  while (monitor_running) {
    SharedMemoryGraph::ShmGraphData snapshot{};
    if (!SharedMemoryGraph::readSnapshot(snapshot)) {
      monitor_logger.log(
          "[Watchdog] Shared memory not available yet; waiting...");
      std::this_thread::sleep_for(std::chrono::seconds(CHECK_INTERVAL_S));
      continue;
    }

    long long now_ns =
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::high_resolution_clock::now().time_since_epoch())
            .count();

    if (snapshot.num_heartbeats == 0) {
      monitor_logger.log("[Watchdog] No exchange heartbeats registered yet.");
    }

    for (std::size_t i = 0; i < snapshot.num_heartbeats; ++i) {
      const auto &hb = snapshot.heartbeats[i];
      std::string exchange(hb.exchange_name);
      long long age_ns = now_ns - hb.last_update_ns;
      double age_s = static_cast<double>(age_ns) / 1'000'000'000.0;

      if (age_ns > CRITICAL_THRESHOLD_NS) {
        std::stringstream ss;
        ss << "[Watchdog] CRITICAL: Exchange \"" << exchange
           << "\" has not sent data for " << std::fixed << std::setprecision(1)
           << age_s
           << "s (threshold: " << (CRITICAL_THRESHOLD_NS / 1'000'000'000LL)
           << "s)";
        monitor_logger.logError(ss.str());
      } else {
        std::stringstream ss;
        ss << "[Watchdog] OK: Exchange \"" << exchange << "\" last heartbeat "
           << std::fixed << std::setprecision(2) << age_s << "s ago";
        monitor_logger.log(ss.str());
      }
    }

    // Also report graph stats
    {
      std::stringstream ss;
      ss << "[Watchdog] Graph: " << snapshot.num_nodes << " nodes, "
         << snapshot.num_edges << " edges, " << snapshot.num_heartbeats
         << " exchanges";
      monitor_logger.log(ss.str());
    }

    std::this_thread::sleep_for(std::chrono::seconds(CHECK_INTERVAL_S));
  }

  monitor_logger.log("System Monitor stopped.");
  return 0;
}

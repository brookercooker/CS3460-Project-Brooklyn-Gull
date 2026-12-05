#pragma once

#include "CpuCounters.hpp"
#include "SystemSnapshot.hpp"

#include <optional>

// The one place CPU percentages get calculated. Compares two snapshots and
// fills in overall CPU % and each process's CPU %.
class MetricsCalculator
{
  public:
    // ticksPerSecond comes from sysconf(_SC_CLK_TCK) in the real program.
    // Throws std::invalid_argument if it isn't positive.
    explicit MetricsCalculator(long ticksPerSecond);

    // Fills in current.cpu_usage and every current.processes[i].cpu_usage.
    // Values that can't be calculated stay empty ("--" in the report).
    void apply(const SystemSnapshot& previous, SystemSnapshot& current) const;

    // Overall CPU % from two sets of /proc/stat counters, or an empty
    // optional when no time passed or the counters don't make sense.
    [[nodiscard]] static std::optional<double> overallCpu(const CpuCounters& a, const CpuCounters& b);

  private:
    long m_ticksPerSecond;
};

#include "MetricsCalculator.hpp"

#include <chrono>
#include <cstdint>
#include <stdexcept>
#include <unordered_map>

MetricsCalculator::MetricsCalculator(long ticksPerSecond) :
    m_ticksPerSecond(ticksPerSecond)
{
    if (m_ticksPerSecond <= 0)
    {
        throw std::invalid_argument("clock ticks per second must be greater than 0");
    }
}

std::optional<double> MetricsCalculator::overallCpu(const CpuCounters& a, const CpuCounters& b)
{
    // Only these eight fields count toward the total.
    const std::uint64_t total_a = a.user + a.nice + a.system + a.idle + a.iowait + a.irq + a.softirq + a.steal;
    const std::uint64_t total_b = b.user + b.nice + b.system + b.idle + b.iowait + b.irq + b.softirq + b.steal;

    // idle + iowait counts as non-busy time.
    const std::uint64_t idle_a = a.idle + a.iowait;
    const std::uint64_t idle_b = b.idle + b.iowait;

    // The counters are unsigned, so check they didn't go down before
    // subtracting (iowait in particular can decrease).
    if (total_b < total_a || idle_b < idle_a)
    {
        return std::nullopt;
    }

    const std::uint64_t delta_total = total_b - total_a;
    const std::uint64_t delta_idle = idle_b - idle_a;

    // No time passed, or the numbers don't make sense together.
    if (delta_total == 0 || delta_idle > delta_total)
    {
        return std::nullopt;
    }

    return 100.0 * static_cast<double>(delta_total - delta_idle) / static_cast<double>(delta_total);
}

void MetricsCalculator::apply(const SystemSnapshot& previous, SystemSnapshot& current) const
{
    current.cpu_usage = overallCpu(previous.cpu, current.cpu);

    // Use the real time between snapshots, not the requested interval.
    const double elapsed = std::chrono::duration<double>(current.time - previous.time).count();
    if (elapsed <= 0.0)
    {
        return; // every process keeps cpu_usage empty ("--")
    }

    // Look up previous records by PID so matching is fast.
    std::unordered_map<int, const ProcessInfo*> previousByPid;
    for (const ProcessInfo& p : previous.processes)
    {
        previousByPid[p.pid] = &p;
    }

    for (ProcessInfo& b : current.processes)
    {
        const auto found = previousByPid.find(b.pid);
        if (found == previousByPid.end())
        {
            continue; // new process: no earlier sample yet, so CPU stays "--"
        }

        const ProcessInfo& a = *found->second;

        // A different start time means the PID was reused by a new process,
        // so the old counters don't belong to this one.
        if (a.start_ticks != b.start_ticks || b.cpu_ticks < a.cpu_ticks)
        {
            continue;
        }

        const double cpu_seconds = static_cast<double>(b.cpu_ticks - a.cpu_ticks) /
                                   static_cast<double>(m_ticksPerSecond);

        // 100% means one fully busy core, so multithreaded processes can go above 100%.
        b.cpu_usage = 100.0 * cpu_seconds / elapsed;
    }
}

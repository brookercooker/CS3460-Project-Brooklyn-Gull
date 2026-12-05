// T7-T10: CPU percentage calculations. Snapshots are built by hand with
// exact counters and timestamps, so results don't depend on the real clock.

#include "TestHarness.hpp"

#include "MetricsCalculator.hpp"

#include <chrono>
#include <cmath>
#include <stdexcept>

namespace
{
    using test::check;
    using namespace std::chrono_literals;

    bool near(double a, double b)
    {
        return std::fabs(a - b) < 1e-9;
    }

    ProcessInfo process(int pid, std::uint64_t cpuTicks, std::uint64_t startTicks)
    {
        ProcessInfo p;
        p.pid = pid;
        p.name = "p" + std::to_string(pid);
        p.cpu_ticks = cpuTicks;
        p.start_ticks = startTicks;
        return p;
    }

    void overallCpu() // T7
    {
        CpuCounters a{};
        a.user = 200;
        a.idle = 800;
        CpuCounters b{};
        b.user = 250;
        b.idle = 850;

        const auto cpu = MetricsCalculator::overallCpu(a, b);
        check(cpu.has_value() && near(*cpu, 50.0), "100 ticks passed, 50 idle -> 50.0%");
    }

    void invalidCpuSamples() // T8
    {
        CpuCounters a{};
        a.user = 200;
        a.idle = 800;
        check(!MetricsCalculator::overallCpu(a, a).has_value(), "identical samples -> unavailable");

        CpuCounters fallA{};
        fallA.user = 200;
        fallA.idle = 800;
        fallA.iowait = 50;
        CpuCounters fallB{};
        fallB.user = 300;
        fallB.idle = 800;
        check(!MetricsCalculator::overallCpu(fallA, fallB).has_value(),
              "idle + iowait falling from 850 to 800 -> unavailable");

        CpuCounters growB{};
        growB.user = 100;
        growB.idle = 1000;
        check(!MetricsCalculator::overallCpu(a, growB).has_value(),
              "idle grows by 200 but total by only 100 -> unavailable");
    }

    void processCpu() // T9
    {
        const MetricsCalculator calc(100); // 100 ticks per second

        SystemSnapshot prev;
        prev.processes = { process(10, 100, 500) };
        SystemSnapshot cur;
        cur.time = prev.time + 2s;
        cur.processes = { process(10, 300, 500) };
        calc.apply(prev, cur);
        check(cur.processes[0].cpu_usage.has_value() && near(*cur.processes[0].cpu_usage, 100.0),
              "200 ticks in 2 s at 100 ticks/s -> 100.0%");

        cur.processes = { process(10, 500, 500) };
        calc.apply(prev, cur);
        check(cur.processes[0].cpu_usage.has_value() && near(*cur.processes[0].cpu_usage, 200.0),
              "400 ticks in 2 s -> 200.0% (multithreaded)");
    }

    void unmatchedProcesses() // T10
    {
        const MetricsCalculator calc(100);

        SystemSnapshot prev;
        prev.processes = { process(10, 100, 500) };

        SystemSnapshot cur;
        cur.time = prev.time + 2s;
        cur.processes = { process(10, 300, 900), process(11, 50, 950) };
        calc.apply(prev, cur);
        check(!cur.processes[0].cpu_usage.has_value(), "reused PID (start time changed) -> unavailable");
        check(!cur.processes[1].cpu_usage.has_value(), "new PID -> unavailable");

        SystemSnapshot same;
        same.time = prev.time; // zero elapsed time
        same.processes = { process(10, 300, 500) };
        calc.apply(prev, same);
        check(!same.processes[0].cpu_usage.has_value(), "zero elapsed time -> unavailable, no divide by zero");

        test::checkThrows<std::invalid_argument>([] { MetricsCalculator bad(0); },
                                                 "ticksPerSecond = 0 is rejected");
    }
} // namespace

void test::addMetricsTests(std::vector<TestCase>& tests)
{
    tests.push_back({ "T7", "Overall CPU (R3)", overallCpu });
    tests.push_back({ "T8", "Invalid CPU samples (R3)", invalidCpuSamples });
    tests.push_back({ "T9", "Process CPU (R4)", processCpu });
    tests.push_back({ "T10", "Unmatched processes (R4)", unmatchedProcesses });
}

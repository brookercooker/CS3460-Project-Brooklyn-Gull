// T1-T6 and T16: reading /proc (memory, processes, and missing files).

#include "TestHarness.hpp"

#include "MemoryCollector.hpp"
#include "ProcessCollector.hpp"
#include "SnapshotCollector.hpp"

#include <sstream>
#include <stdexcept>

namespace
{
    using test::check;

    void memorySummary() // T1
    {
        std::istringstream in("MemTotal:       16000000 kB\n"
                              "MemFree:         2000000 kB\n"
                              "MemAvailable:    6000000 kB\n");
        const MemoryInfo m = MemoryCollector::parse(in);
        check(m.total_kb == 16000000, "total = 16000000");
        check(m.available_kb == 6000000, "available = 6000000");
        check(m.used_kb == 10000000, "used = total - available = 10000000");
    }

    void memoryEdgeCases() // T2
    {
        test::checkThrows<std::runtime_error>(
            [] {
                std::istringstream in("MemTotal: 100 kB\n");
                (void)MemoryCollector::parse(in);
            },
            "missing MemAvailable throws std::runtime_error");

        std::istringstream in("MemTotal: 100 kB\nMemAvailable: 150 kB\n");
        const MemoryInfo m = MemoryCollector::parse(in);
        check(m.available_kb == 100, "available is capped at total (100)");
        check(m.used_kb == 0, "used = 0, never larger than total");
    }

    void processEnumeration() // T3
    {
        const auto processes = ProcessCollector(test::fixture("proc_basic")).collect();
        check(processes.size() == 2, "exactly 2 processes (self, sys, net and the file 123 are ignored)");
        if (processes.size() == 2)
        {
            check(processes[0].pid == 1 && processes[0].name == "init", "PID 1 is init");
            check(processes[1].pid == 42 && processes[1].name == "bash", "PID 42 is bash");
        }
    }

    void vanishedProcess() // T4
    {
        const auto processes = ProcessCollector(test::fixture("proc_vanished")).collect();
        check(processes.size() == 1, "PID 7 (no comm file) is skipped, the other process is kept");
        check(!processes.empty() && processes[0].pid == 1, "remaining process is PID 1");
    }

    void statParsing() // T5
    {
        ProcessInfo p;
        const bool ok = ProcessCollector::readProcessCpu(
            "123 (my (weird) app) S 1 1 1 0 -1 4194304 10 0 0 0 25 17 0 0 20 0 1 0 9999", p);
        check(ok, "a name with spaces and ')' parses");
        check(p.cpu_ticks == 42, "cpu_ticks = utime + stime = 25 + 17 = 42");
        check(p.start_ticks == 9999, "start_ticks = 9999");

        ProcessInfo q;
        check(!ProcessCollector::readProcessCpu("5 (x) S 1 2", q), "a truncated line returns false");
    }

    void residentMemory() // T6
    {
        const auto basic = ProcessCollector(test::fixture("proc_basic")).collect();
        check(basic.size() == 2 && basic[1].memory_kb == 2048u, "PID 42 has VmRSS 2048 kB");

        const auto kthread = ProcessCollector(test::fixture("proc_kthread")).collect();
        check(kthread.size() == 1, "the kernel thread is still listed");
        check(!kthread.empty() && !kthread[0].memory_kb.has_value(), "its memory_kb is empty, not 0");
    }

    void missingSystemFiles() // T16
    {
        test::checkThrows<std::runtime_error>(
            [] { (void)SnapshotCollector(test::fixture("does_not_exist")).collect(); },
            "a /proc folder that doesn't exist throws");
        test::checkThrows<std::runtime_error>(
            [] { (void)SnapshotCollector(test::fixture("proc_badstat")).collect(); },
            "a stat file that doesn't start with \"cpu\" throws");
    }
} // namespace

void test::addCollectorTests(std::vector<TestCase>& tests)
{
    tests.push_back({ "T1", "Memory summary (R1)", memorySummary });
    tests.push_back({ "T2", "Memory edge cases (R1, R10)", memoryEdgeCases });
    tests.push_back({ "T3", "Process enumeration (R2)", processEnumeration });
    tests.push_back({ "T4", "Vanished process (R2)", vanishedProcess });
    tests.push_back({ "T5", "Stat parsing (R4)", statParsing });
    tests.push_back({ "T6", "Resident memory (R5)", residentMemory });
    tests.push_back({ "T16", "Missing system files (R10)", missingSystemFiles });
}

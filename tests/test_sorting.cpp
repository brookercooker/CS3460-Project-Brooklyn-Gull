// T11-T12: sort strategies and top-N selection.

#include "TestHarness.hpp"

#include "ProcessSorter.hpp"
#include "SortStrategy.hpp"

#include <optional>
#include <vector>

namespace
{
    using test::check;

    ProcessInfo withCpu(int pid, std::optional<double> cpu)
    {
        ProcessInfo p;
        p.pid = pid;
        p.cpu_usage = cpu;
        return p;
    }

    ProcessInfo withMemory(int pid, std::optional<std::uint64_t> kb)
    {
        ProcessInfo p;
        p.pid = pid;
        p.memory_kb = kb;
        return p;
    }

    std::vector<int> pids(const std::vector<ProcessInfo>& rows)
    {
        std::vector<int> result;
        for (const auto& p : rows)
        {
            result.push_back(p.pid);
        }
        return result;
    }

    void sortOrder() // T11
    {
        const ProcessSorter byCpu(makeSortStrategy("cpu"));
        const std::vector<ProcessInfo> cpuRows = {
            withCpu(5, 5.0), withCpu(3, 5.0), withCpu(9, std::nullopt), withCpu(7, 90.0)
        };
        check(pids(byCpu.selectRows(cpuRows, 10)) == std::vector<int>{ 7, 3, 5, 9 },
              "CPU order is 7, 3, 5, 9");
        check(byCpu.label() == "CPU", "CPU strategy label is \"CPU\"");

        const ProcessSorter byMemory(makeSortStrategy("memory"));
        const std::vector<ProcessInfo> memRows = {
            withMemory(2, 100), withMemory(4, std::nullopt), withMemory(6, 500), withMemory(1, 100)
        };
        check(pids(byMemory.selectRows(memRows, 10)) == std::vector<int>{ 6, 1, 2, 4 },
              "memory order is 6, 1, 2, 4");
        check(byMemory.label() == "Memory", "memory strategy label is \"Memory\"");
    }

    void topN() // T12
    {
        const ProcessSorter sorter(makeSortStrategy("cpu"));
        const std::vector<ProcessInfo> five = {
            withCpu(1, 1.0), withCpu(2, 2.0), withCpu(3, 3.0), withCpu(4, 4.0), withCpu(5, 5.0)
        };
        const std::vector<int> before = pids(five);

        check(sorter.selectRows(five, 2).size() == 2, "N = 2 of 5 -> 2 rows");
        check(pids(five) == before, "the input list still has all 5 in their original order");

        const std::vector<ProcessInfo> three(five.begin(), five.begin() + 3);
        check(sorter.selectRows(three, 10).size() == 3, "N = 10 of 3 -> all 3 rows");
    }
} // namespace

void test::addSortingTests(std::vector<TestCase>& tests)
{
    tests.push_back({ "T11", "Sort order (R7)", sortOrder });
    tests.push_back({ "T12", "Top-N selection (R7)", topN });
}

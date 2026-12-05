#include "MonitorApp.hpp"

#include <unistd.h>

#include <stdexcept>
#include <thread>
#include <utility>
#include <vector>

namespace
{
    // Clock ticks per second, used to turn process CPU ticks into seconds.
    // MetricsCalculator's constructor throws if this isn't positive.
    long readTicksPerSecond()
    {
        return ::sysconf(_SC_CLK_TCK);
    }
} // namespace

MonitorApp::MonitorApp(Config config, SnapshotCollector collector, std::ostream& out) :
    m_config(std::move(config)),
    m_collector(std::move(collector)),
    m_calculator(readTicksPerSecond()),
    m_sorter(makeSortStrategy(m_config.sortName)),
    m_reporter(out),
    m_out(out)
{
}

void MonitorApp::run()
{
    // CPU % needs two samples, so take a baseline first.
    m_out << "Collecting baseline sample... first report in "
          << m_config.interval.count() << " ms\n"
          << std::flush;
    SystemSnapshot previous = m_collector.collect();

    for (long long report = 1; m_config.count == 0 || report <= m_config.count; ++report)
    {
        std::this_thread::sleep_for(m_config.interval);

        SystemSnapshot current = m_collector.collect();
        m_calculator.apply(previous, current);

        // A sorted, trimmed copy for display. The full list stays in
        // current so it can be the next baseline.
        const std::vector<ProcessInfo> rows = m_sorter.selectRows(current.processes, m_config.topN);

        m_out << "\n===== Report " << report << " =====\n";
        m_reporter.print(current, rows, m_sorter.label(), m_config.interval);
        m_out << std::flush;
        if (!m_out)
        {
            // For example the disk is full or the output was closed.
            throw std::runtime_error("could not write the report to the output");
        }

        previous = std::move(current);
    }
}

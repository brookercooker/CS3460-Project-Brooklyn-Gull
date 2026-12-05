#pragma once

#include "Config.hpp"
#include "MetricsCalculator.hpp"
#include "ProcessSorter.hpp"
#include "Reporter.hpp"
#include "SnapshotCollector.hpp"

#include <ostream>

// Manages the whole refresh loop: collect -> calculate -> sort -> print,
// then keep the full snapshot as the next baseline. It decides the order
// things happen in but doesn't collect, calculate, sort or format anything
// itself. All of its parts are owned by value (composition).
class MonitorApp
{
  public:
    // Reads sysconf(_SC_CLK_TCK) for the calculator and builds the sorter's
    // strategy from config.sortName. Throws if either is invalid.
    MonitorApp(Config config, SnapshotCollector collector, std::ostream& out);

    // Takes a baseline sample, then prints a report every interval until
    // config.count reports are done (or forever when count is 0).
    void run();

  private:
    Config m_config;
    SnapshotCollector m_collector;
    MetricsCalculator m_calculator;
    ProcessSorter m_sorter;
    Reporter m_reporter;
    std::ostream& m_out;
};

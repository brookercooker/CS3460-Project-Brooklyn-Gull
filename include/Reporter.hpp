#pragma once

#include "ProcessInfo.hpp"
#include "SystemSnapshot.hpp"

#include <chrono>
#include <ostream>
#include <string>
#include <vector>

// Formats completed data. Never reads /proc or calculates anything.
class Reporter
{
  public:
    explicit Reporter(std::ostream& out);

    // snapshot  - the full snapshot (used for overall CPU, memory and the
    //             total process count)
    // rows      - the already sorted and trimmed display copy
    // sortLabel - the sort order's name, from ProcessSorter::label()
    void print(const SystemSnapshot& snapshot,
               const std::vector<ProcessInfo>& rows,
               const std::string& sortLabel,
               std::chrono::milliseconds interval) const;

  private:
    std::ostream& m_out;
};

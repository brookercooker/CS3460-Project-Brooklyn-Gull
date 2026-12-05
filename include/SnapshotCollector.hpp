#pragma once

#include "CpuCollector.hpp"
#include "MemoryCollector.hpp"
#include "ProcessCollector.hpp"
#include "SystemSnapshot.hpp"

#include <filesystem>

// Builds one complete, timestamped SystemSnapshot by asking the three
// /proc readers. It only reads raw values; MetricsCalculator fills in the
// CPU percentages afterward.
class SnapshotCollector
{
  public:
    // procRoot is where /proc lives. Tests pass a small fake /proc folder.
    explicit SnapshotCollector(const std::filesystem::path& procRoot = "/proc");

    // Throws std::runtime_error if /proc/stat or /proc/meminfo can't be read.
    [[nodiscard]] SystemSnapshot collect() const;

  private:
    CpuCollector m_cpu;
    ProcessCollector m_processes;
    MemoryCollector m_memory;
};

#include "SnapshotCollector.hpp"

#include <chrono>

SnapshotCollector::SnapshotCollector(const std::filesystem::path& procRoot) :
    m_cpu(procRoot / "stat"),
    m_processes(procRoot),
    m_memory(procRoot / "meminfo")
{
}

SystemSnapshot SnapshotCollector::collect() const
{
    SystemSnapshot snapshot;

    // Take the timestamp right before reading /proc/stat so every snapshot
    // is timed at the same point in collection.
    snapshot.time = std::chrono::steady_clock::now();
    snapshot.cpu = m_cpu.collect();
    snapshot.processes = m_processes.collect();
    snapshot.memory = m_memory.collect();

    return snapshot;
}

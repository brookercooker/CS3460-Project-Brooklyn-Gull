#include "SortStrategy.hpp"

#include <stdexcept>

bool CpuSortStrategy::compare(const ProcessInfo& a, const ProcessInfo& b) const
{
    // Unavailable CPU becomes -1 so it sorts after every real value (>= 0).
    const double cpu_a = a.cpu_usage.value_or(-1.0);
    const double cpu_b = b.cpu_usage.value_or(-1.0);

    if (cpu_a == cpu_b)
    {
        return a.pid < b.pid; // Smaller PID first when CPU values tie.
    }
    return cpu_a > cpu_b; // Higher CPU usage first.
}

std::string CpuSortStrategy::label() const
{
    return "CPU";
}

bool MemorySortStrategy::compare(const ProcessInfo& a, const ProcessInfo& b) const
{
    // Can't use -1 for an unsigned value, so check availability directly.
    const bool has_a = a.memory_kb.has_value();
    const bool has_b = b.memory_kb.has_value();

    if (has_a != has_b)
    {
        return has_a; // The one with a value comes first.
    }
    if (!has_a || *a.memory_kb == *b.memory_kb)
    {
        return a.pid < b.pid; // Both missing, or a tie: smaller PID first.
    }
    return *a.memory_kb > *b.memory_kb; // More memory first.
}

std::string MemorySortStrategy::label() const
{
    return "Memory";
}

std::unique_ptr<SortStrategy> makeSortStrategy(const std::string& name)
{
    if (name == "cpu")
    {
        return std::make_unique<CpuSortStrategy>();
    }
    if (name == "memory" || name == "mem")
    {
        return std::make_unique<MemorySortStrategy>();
    }
    throw std::invalid_argument("--sort must be \"cpu\" or \"memory\", got \"" + name + "\"");
}

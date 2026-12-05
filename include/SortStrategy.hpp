#pragma once

#include "ProcessInfo.hpp"

#include <memory>
#include <string>

// Strategy pattern: each sort order is its own class. A strategy supplies
// both its comparison and the label shown in the report, so the two can't
// get out of sync.
class SortStrategy
{
  public:
    // Virtual destructor so a derived strategy is cleaned up correctly when
    // it's deleted through a SortStrategy pointer (e.g. by std::unique_ptr).
    virtual ~SortStrategy() = default;

    // True if a should be listed before b.
    [[nodiscard]] virtual bool compare(const ProcessInfo& a, const ProcessInfo& b) const = 0;

    // Name shown in the report, e.g. "CPU".
    [[nodiscard]] virtual std::string label() const = 0;
};

// Highest CPU % first, unavailable CPU last, smaller PID first on ties.
class CpuSortStrategy : public SortStrategy
{
  public:
    [[nodiscard]] bool compare(const ProcessInfo& a, const ProcessInfo& b) const override;
    [[nodiscard]] std::string label() const override;
};

// Most resident memory first, unavailable memory last, smaller PID first on ties.
class MemorySortStrategy : public SortStrategy
{
  public:
    [[nodiscard]] bool compare(const ProcessInfo& a, const ProcessInfo& b) const override;
    [[nodiscard]] std::string label() const override;
};

// Creates the strategy for a --sort value: "cpu", "memory" or "mem".
// This is the only place a name gets matched to a class.
// Throws std::invalid_argument for any other name.
[[nodiscard]] std::unique_ptr<SortStrategy> makeSortStrategy(const std::string& name);

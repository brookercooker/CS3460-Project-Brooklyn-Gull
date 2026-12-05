# System Observability Monitor

## Overview

This document describes how the System Observability Monitor was refactored and how it was tested. The monitor is a Linux command-line tool that reads `/proc`, works out CPU and memory usage, and prints a refreshing report of the busiest processes. After Milestones 1 and 2 the program worked, but most of its control flow was packed into `main.cpp` and a handful of free functions. The refactored version moves that work into classes that each do one job, so every piece can be explained and tested on its own. The design below matches the code in the repository, and the Evaluation Results section records what happened when the tests were run.

## 1. Requirements

At its core, the program keeps sampling the operating system, turns raw counters into percentages, and reports what it found. Each requirement below describes behavior you can observe, so a test can check it.

| ID | Requirement |
|---|---|
| R1 | Read `MemTotal` and `MemAvailable` from `/proc/meminfo` and report total, used, and available memory in kB, where used = total − available and never exceeds total. |
| R2 | Treat only numeric `/proc` directories as processes, read each PID and name from `comm`, and skip processes that exit during the scan. |
| R3 | Calculate overall CPU % from two samples of the `cpu` line in `/proc/stat`, counting idle + iowait as idle time. Report it as unavailable when no time passed or the counters are inconsistent. |
| R4 | Calculate each process's CPU % from `utime + stime` across two samples using the actual elapsed time. Match samples by PID and start time, so new and reused PIDs are reported as unavailable. |
| R5 | Report each process's resident memory (`VmRSS`) in kB. A process with no `VmRSS` stays in the list with memory reported as unavailable, not zero. |
| R6 | Take a baseline sample, then print a new report every configured interval until stopped, or after a configured number of reports. |
| R7 | Sort processes by CPU or memory in descending order, with unavailable values last and ties broken by smaller PID, then show the first N rows. Sorting must not change the full process list kept for the next sample. |
| R8 | Accept `--interval`, `--top`, `--sort`, `--count`, and `--help` options and reject invalid values (including an interval over one day) and unknown options with a clear error message. |
| R9 | Print a summary (CPU %, memory, processes collected, rows shown, sort mode, interval) and a table of PID, name, CPU %, and RSS (kB), showing `--` for unavailable values. |
| R10 | Report an error and exit with code 1, rather than crashing, when a required system file cannot be read or the report cannot be written. |

Here's an example command and the kind of report it prints. The numbers are just for illustration.

<table>
<tr><th>Example command</th><th>Example report</th></tr>
<tr><td><pre>./build/system_observability_monitor \
    --sort cpu --top 3 --interval 1000</pre></td>
<td><pre>CPU: 50.2%   Memory (kB): total=8222320 used=571556 available=7650764
Processes collected: 68 | Showing: 3 | Sort: CPU | Interval: 1000 ms
&nbsp;
    PID  NAME                CPU%    RSS (kB)
   2989  sh                  98.7        1852
      1  process_api          0.0        5820
      2  kthreadd             0.0          --</pre></td></tr>
</table>

## 2. System Design

The design is built around one class that manages everything, `MonitorApp`, plus four helpers that each handle one stage of a refresh. `SnapshotCollector` reads the system, `MetricsCalculator` works out the percentages, `ProcessSorter` picks which rows to show, and `Reporter` formats them. Before any of that starts, `CommandLineParser` turns the program arguments into a `Config`. The data types and `/proc` readers from Milestones 1 and 2 stay as they were underneath. Splitting the old `main()` up this way means each class has one job that can be explained and tested separately.

### 2.1 Class Structure and Relationships

![Figure 1. Class diagram](figures/fig1.png)

*Figure 1. Final classes and their relationships. A filled diamond marks ownership (composition), a hollow triangle marks inheritance, and a dashed arrow marks a class that creates or uses another.*

Most of the design is composition. `MonitorApp` owns its collector, calculator, sorter, reporter, and settings, and `SnapshotCollector` owns the three `/proc` readers, so every object has exactly one owner and gets destroyed along with it. That means there's no raw `new` or `delete` anywhere. Inheritance is only used where there really are interchangeable versions of the same behavior. `CpuSortStrategy` and `MemorySortStrategy` both implement `SortStrategy`, and `ProcessSorter` talks to them through the base class. `SystemSnapshot` holds a `MemoryInfo`, a `CpuCounters`, and a vector of `ProcessInfo` records. It's a plain value type that `SnapshotCollector` creates, `MetricsCalculator` fills in, and `Reporter` reads.

### 2.2 Responsibilities and Main Interfaces

`SnapshotCollector` builds one complete, timestamped `SystemSnapshot`. It gets the time, then has `CpuCollector`, `ProcessCollector`, and `MemoryCollector` read `/proc/stat`, the per-process folders, and `/proc/meminfo`. The collectors only read raw values and don't do any percentage math. The `/proc` location is passed into the constructor, so a test can point the collector at a small fake `/proc` folder instead of the real system.

```cpp
class SnapshotCollector {
public:
    explicit SnapshotCollector(const std::filesystem::path& procRoot = "/proc");
    [[nodiscard]] SystemSnapshot collect() const;   // CPU % fields are left empty

private:
    CpuCollector m_cpu;
    ProcessCollector m_processes;
    MemoryCollector m_memory;
};
```

`MetricsCalculator` is the one place CPU percentages get calculated. Given the previous and current snapshots, it works out overall CPU % from the change in the `/proc/stat` counters, and each process's CPU % from the change in its CPU ticks divided by the real elapsed time. It matches processes by PID and start time, so a process without a valid earlier sample just keeps an empty value. Throughout the design, an empty `std::optional` means "unavailable", which keeps it separate from a real zero (R3–R5). The clock tick rate is passed into the constructor, so tests can use a fixed number.

```cpp
class MetricsCalculator {
public:
    explicit MetricsCalculator(long ticksPerSecond);   // throws invalid_argument if <= 0
    void apply(const SystemSnapshot& previous, SystemSnapshot& current) const;
    static std::optional<double> overallCpu(const CpuCounters& a, const CpuCounters& b);

private:
    long m_ticksPerSecond;
};
```

`ProcessSorter` picks the rows to display. It sorts a copy of the process list with its `SortStrategy` and keeps the first N rows. Since it takes the list by `const` reference and returns a new vector, it physically can't change the full list that `MonitorApp` needs for the next CPU calculation. Giving it a null strategy throws, so a sorter can never exist without a way to sort.

```cpp
class ProcessSorter {
public:
    explicit ProcessSorter(std::unique_ptr<SortStrategy> strategy);   // throws if null
    std::vector<ProcessInfo> selectRows(const std::vector<ProcessInfo>& processes,
                                        std::size_t topN) const;
    std::string label() const;   // e.g. "CPU", shown in the report

private:
    std::unique_ptr<SortStrategy> m_strategy;
};
```

`CommandLineParser` turns the program arguments into a `Config` and throws `std::invalid_argument` with a readable message if something's wrong. `Reporter` formats a finished snapshot and its display rows into any `std::ostream`. It never reads `/proc` or calculates anything, so a test can capture its output in a string. `MonitorApp` ties it all together. It decides the order things happen in, but it doesn't do any collecting, calculating, sorting, or formatting itself.

```cpp
struct Config {
    std::chrono::milliseconds interval{1000};
    std::size_t topN = 10;
    std::string sortName = "cpu";
    long long count = 0;   // 0 = run until Ctrl+C
    bool showHelp = false;
};

class CommandLineParser {
public:
    static Config parse(int argc, const char* const argv[]);   // throws invalid_argument
    static std::string usage();
};

class MonitorApp {
public:
    MonitorApp(Config config, SnapshotCollector collector, std::ostream& out);
    void run();   // baseline, then repeated reports

private:
    Config m_config;
    SnapshotCollector m_collector;
    MetricsCalculator m_calculator;
    ProcessSorter m_sorter;
    Reporter m_reporter;
    std::ostream& m_out;
};
```

`main()` is now about 30 lines. It parses the options, builds a `MonitorApp`, calls `run()`, and turns any `std::exception` into an error message and exit code 1 (R10).

### 2.3 Interaction for One Refresh Cycle

![Figure 2. One refresh cycle](figures/fig2.png)

*Figure 2. Processing sequence for one refresh cycle, coordinated by MonitorApp.*

Before the loop starts, `MonitorApp` calls `SnapshotCollector::collect()` once to get a baseline, since CPU percentages need two samples. Each cycle then waits for the interval and collects a fresh snapshot that only has raw counters in it. `MonitorApp` hands the previous and current snapshots to `MetricsCalculator::apply()`, which fills in the overall and per-process CPU values using the actual time between the two timestamps. Next, `ProcessSorter::selectRows()` returns a sorted copy with at most N processes, and `Reporter::print()` writes out the summary and table. Last, `MonitorApp` moves the full current snapshot (not the trimmed display copy) into the baseline slot for the next round. A process that just started has nothing to match in the baseline, so it shows `--` until the next cycle.

### 2.4 Refactoring from the Original Code

The refactor mostly moved existing logic into new homes instead of rewriting it, so the program prints the same kind of report as in Milestone 2.

| Original code | Refactored design |
|---|---|
| `collect_snapshot()` | `SnapshotCollector::collect()` |
| `calculate_overall_cpu()`, `calculate_metrics()` | `MetricsCalculator::overallCpu()`, `MetricsCalculator::apply()` |
| `SortKey`, `compareByCpu()`, `compareByMemory()`, `sort_and_limit()` | `SortStrategy` subclasses and `ProcessSorter` |
| `Options`, `parseArgs()`, `printUsage()` in `main.cpp` | `Config` and `CommandLineParser` |
| Loop and setup in `main()` | `MonitorApp::run()` |
| `Monitor.hpp` / `Monitor.cpp` | Removed, since every job in it now has its own class |
| Collectors, data types, `Reporter` | Kept, and `Reporter` now receives the sort label and interval as arguments |

### 2.5 Design Changes from the Proposal

A few things changed once the code was actually written.

- **`StreamStateGuard` was added.** `Reporter` sets fixed-point precision and field widths on the output stream. Without cleanup, that would leak into whatever prints next. A small RAII class saves the stream's flags, fill, and precision when it's created and restores them in its destructor, so `Reporter::print()` leaves the stream exactly as it found it.
- **`CommandLineParser` reuses `makeSortStrategy()`.** The proposal had the parser check `--sort` on its own. Having it call `makeSortStrategy()` means the list of valid sort names lives in exactly one place, and `--sort size` fails with the same message whether it's caught at startup or somewhere else.
- **`MonitorApp` keeps a reference to the output stream.** It was originally going to print straight to `std::cout`. Holding a `std::ostream&` lets the end-to-end test capture a whole run in a string.
- **`Reporter::print()` takes the interval.** The report prints `Interval: N ms`, so the interval is passed in from `MonitorApp` instead of being stored in `Reporter`.
- **`ProcessSorter` rejects a null strategy.** The proposal didn't say what happens with a null pointer. The constructor now throws `std::invalid_argument`.

## 3. C++ Language Features

| Feature | Where it's used | Why |
|---|---|---|
| Classes and encapsulation | Every component class keeps its data in `private` members (`m_` prefix) and exposes a small public interface. | Callers can only use the class the way it was designed to be used. |
| Constructors and destructors | Constructors validate their input (`MetricsCalculator` rejects a tick rate of 0 or less, `ProcessSorter` rejects a null strategy). `SortStrategy` has a `virtual` destructor and `StreamStateGuard` restores the stream in its destructor. | An object is either valid or it doesn't exist, and cleanup happens automatically. |
| Composition | `MonitorApp` owns the collector, calculator, sorter, reporter, and config. `SnapshotCollector` owns the three `/proc` readers. | Every object has one owner, so lifetimes are simple. |
| Inheritance and polymorphism | `CpuSortStrategy` and `MemorySortStrategy` derive from `SortStrategy`, override `compare()` and `label()` with `override`, and are called through the base-class pointer. | The sort order can change at runtime without `ProcessSorter` knowing which one it has. |
| Smart pointers | `ProcessSorter` holds a `std::unique_ptr<SortStrategy>`, and `makeSortStrategy()` returns one. | Single ownership with automatic cleanup and no `new` or `delete` in the project. |
| Exceptions | `std::runtime_error` for unreadable or malformed system files and a failed output stream, `std::invalid_argument` for bad options, a bad tick rate, and a null strategy. `main()` catches `std::exception`. | Errors travel up to one place that prints a message and exits with code 1. |
| STL containers and algorithms | `std::vector`, `std::unordered_map` (PID lookup in `apply()`), `std::optional`, `std::sort` with a lambda, `std::all_of` (checking that a directory name is numeric). | Standard tools instead of hand-written loops. |
| RAII | `StreamStateGuard` and the `std::ifstream` objects in the collectors. | Resources get released on every path out of a function, including exceptions. |

## 4. Test Design

The tests are based on the requirements and the public interfaces above. Component tests each focus on one class, like parsing `/proc` text or calculating a percentage, and an integration test checks that the classes work together. The tests live in `tests/` and build into one `monitor_tests` executable that runs a single test when given its ID (for example `monitor_tests T9`). Each test is registered separately with CTest, so a failure names the exact test. A failed check prints a message and is counted, and the executable returns a non-zero exit code if any check failed, which is what CTest looks at.

```cpp
// tests/TestHarness.hpp (simplified)
void check(bool condition, const std::string& what);   // prints the failure and counts it

template <typename Expected, typename Fn>
void checkThrows(Func f, const std::string& what);     // passes only if f throws Expected
```

Several tests run against small fake `/proc` folders kept in `tests/fixtures/`. `proc_basic/` has `stat`, `meminfo`, process folders `1/` and `42/`, plus non-process entries `self/`, `sys/`, `net/`, and a plain file named `123`. `proc_kthread/` has a process with no `VmRSS` line, `proc_vanished/` has a process folder with no `comm` file, and `proc_badstat/` has a `stat` file that doesn't begin with `cpu`. Every test uses controlled input with a known answer and compares the result against that answer, instead of just checking that the program runs.

### 4.1 Test Files

| File | Tests |
|---|---|
| `tests/test_collectors.cpp` | T1–T6, T16 |
| `tests/test_metrics.cpp` | T7–T10 |
| `tests/test_sorting.cpp` | T11, T12 |
| `tests/test_cli.cpp` | T13, T14 |
| `tests/test_reporter.cpp` | T15 |
| `tests/test_app.cpp` | T17, T18 |

### 4.2 How to Run

```
./run_tests.sh
```

This builds the project with Clang and runs `ctest --output-on-failure`. The same thing can be done by hand with `./build.sh` followed by `ctest --test-dir build --output-on-failure`. A single test can be run with `./build/tests/monitor_tests T9`, and `./build/tests/monitor_tests --list` prints every test ID.

### 4.3 Test Cases

| Test | Target / setup | Expected result |
|---|---|---|
| T1 — Memory summary (R1) | Parse `MemTotal: 16000000 kB` and `MemAvailable: 6000000 kB` with `MemoryCollector::parse()`. | total = 16000000, available = 6000000, used = 10000000. |
| T2 — Memory edge cases (R1, R10) | Parse text missing `MemAvailable`, then parse MemTotal 100 with MemAvailable 150. | The first throws `std::runtime_error`. The second caps available at 100 and gives used = 0. |
| T3 — Process enumeration (R2) | Run `ProcessCollector::collect()` on `proc_basic/`. | Exactly PIDs 1 and 42 are returned with names from `comm`, and `self`, `sys`, `net`, and `123` are not. |
| T4 — Vanished process (R2) | Run `ProcessCollector::collect()` on `proc_vanished/`. | The process with no `comm` is skipped, no exception is thrown, and the other processes are returned. |
| T5 — Stat parsing (R4) | Parse `123 (my (weird) app) S 1 1 1 0 -1 4194304 10 0 0 0 25 17 0 0 20 0 1 0 9999` with `readProcessCpu()`, then parse the truncated line `5 (x) S 1 2`. | The first gives `cpu_ticks` = 42 and `start_ticks` = 9999. The second returns false. |
| T6 — Resident memory (R5) | Collect a process whose `status` has `VmRSS: 2048 kB`, then the process in `proc_kthread/`. | The first has `memory_kb` = 2048. The second is still listed with `memory_kb` empty. |
| T7 — Overall CPU (R3) | `overallCpu()` with sample A (user 200, idle 800) and sample B (user 250, idle 850). | 50.0, because 100 ticks passed and 50 of them were idle. |
| T8 — Invalid CPU samples (R3) | `overallCpu()` with identical samples, with idle + iowait falling from 850 to 800, and with idle growing by 200 while the total grows by 100. | An empty result in all three cases, and no unsigned subtraction wraps around. |
| T9 — Process CPU (R4) | `apply()` with 100 ticks per second, snapshots 2.0 s apart, and one process whose ticks rise from 100 to 300, then from 100 to 500. | `cpu_usage` = 100.0, then 200.0 (values above 100% are allowed for multithreaded processes). |
| T10 — Unmatched processes (R4) | `apply()` with a PID that is only in the current snapshot, a PID whose start time changed, two snapshots with the same timestamp, and a tick rate of 0. | `cpu_usage` stays empty in the first three cases and nothing is divided by zero. The constructor throws for the tick rate of 0. |
| T11 — Sort order (R7) | Sort CPU values {PID 5: 5.0, PID 3: 5.0, PID 9: empty, PID 7: 90.0}, then memory values {PID 2: 100, PID 4: empty, PID 6: 500, PID 1: 100}. | CPU order is 7, 3, 5, 9. Memory order is 6, 1, 2, 4. |
| T12 — Top-N selection (R7) | `selectRows()` with 5 processes and N = 2, then 3 processes and N = 10. | 2 rows, then 3 rows, and the input list keeps all of its processes in their original order. |
| T13 — Valid options (R8) | Parse no arguments, `-i 2000 -n 5 -s memory -c 3`, and `--help`. | Defaults (1000 ms, 10, cpu, 0), the given values, and `showHelp` = true. |
| T14 — Invalid options (R8) | Parse each of `-i 0`, `-n abc`, `-c -1`, `-i` with no value, `--bogus 1`, `--bogus` as the last argument, `-x`, `--interval=500`, `-i 99999999999`, and `--sort size`. | Each throws `std::invalid_argument` and the message names the problem (for example `unknown option --bogus`, not `missing value`). |
| T15 — Report formatting (R9) | Print a snapshot with 5 processes, CPU 18.44%, and 2 display rows into a `std::ostringstream`, then print one with all CPU and memory values empty and a 30-character process name. | The first shows `CPU: 18.4%` and `Processes collected: 5 \| Showing: 2`. The second shows `--` instead of `0` and cuts the name to 15 characters. The stream's formatting flags are unchanged afterward. |
| T16 — Missing system files (R10) | Collect from a folder that does not exist, then from a fixture whose `stat` does not begin with `cpu`. | `collect()` throws in both cases, which `main()` reports with exit code 1. |
| T17 — End-to-end (R1–R9) | Run `MonitorApp` on `proc_basic/` with a 10 ms interval and a count of 2, writing to a `std::ostringstream`. | The baseline message is printed, followed by exactly 2 complete reports. |
| T18 — Output failure (R10) | Run `MonitorApp` on `proc_basic/` with an output stream already in a failed state. | `run()` throws `std::runtime_error` instead of carrying on silently. |

T7–T10 are deterministic. The snapshots are built by hand with exact counters and timestamps, so the results don't depend on the real clock or on whatever happens to be running. T17 runs `MonitorApp`, `SnapshotCollector`, `MetricsCalculator`, `ProcessSorter`, and `Reporter` together on fixed fixture data, so the whole workflow gives the same result every time.

Three manual checks on a live system repeat the Milestone 2 acceptance criteria.

| Test | Procedure | Expected result |
|---|---|---|
| M1 — Busy loop (R3, R4) | Run the monitor, start `sh -c 'while :; do :; done'` in another terminal, then stop it. | Overall CPU rises and the loop shows near 100%, then both drop after it's stopped. |
| M2 — RSS accuracy (R5) | Compare the RSS shown for several processes with `VmRSS` in `/proc/<pid>/status`. | Values match, give or take small changes between reads. |
| M3 — Interval timing (R6) | Time three reports at `--interval 1000` and at `--interval 2000`. | About 3 s and about 6 s. |

### 4.4 Coverage

| Requirement | Supporting tests |
|---|---|
| R1 — Memory summary | T1, T2, T17 |
| R2 — Process enumeration | T3, T4, T17 |
| R3 — Overall CPU % | T7, T8, M1 |
| R4 — Per-process CPU % | T5, T9, T10, M1 |
| R5 — Resident memory | T6, M2 |
| R6 — Continuous monitoring | T17, M3 |
| R7 — Sorting and top N | T11, T12 |
| R8 — Command-line options | T13, T14 |
| R9 — Report output | T15, T17 |
| R10 — Error handling | T2, T16, T18 |

## 5. Evaluation Results

The unit and integration tests were run with `./run_tests.sh` using Clang 18 and a clean Debug build. The build produced no warnings with `-Wall -Wextra -Wpedantic`. CTest reported `100% tests passed, 0 tests failed out of 18`. The count is 18 because T14 was strengthened and T18 was added after the additional testing described in Section 5.1. The manual checks were run on a live 2-core Linux machine.

| Test | Expected result | Actual result | Status |
|---|---|---|---|
| T1 — Memory summary | total 16000000, available 6000000, used 10000000 | Same values | Pass |
| T2 — Memory edge cases | Missing `MemAvailable` throws, and available is capped at 100 with used = 0 | Threw `runtime_error` "meminfo is missing MemTotal or MemAvailable". Capped value gave available = 100 and used = 0. | Pass |
| T3 — Process enumeration | Only PIDs 1 and 42 | Only PIDs 1 and 42, with names from `comm`. `self`, `sys`, `net`, and file `123` were ignored. | Pass |
| T4 — Vanished process | Process without `comm` skipped, no exception | Skipped, with the other processes returned | Pass |
| T5 — Stat parsing | `cpu_ticks` 42, `start_ticks` 9999, truncated line returns false | Same values, and the truncated line returned false | Pass |
| T6 — Resident memory | 2048 kB, then empty for the kernel-thread fixture | `memory_kb` = 2048, then empty with the process still listed | Pass |
| T7 — Overall CPU | 50.0 | 50.0 | Pass |
| T8 — Invalid CPU samples | Empty in all three cases | Empty in all three cases | Pass |
| T9 — Process CPU | 100.0, then 200.0 | 100.0, then 200.0 | Pass |
| T10 — Unmatched processes | Empty for new PID, changed start time, and equal timestamps. Constructor rejects a tick rate of 0. | Empty in all three cases. Constructor threw "clock ticks per second must be greater than 0". | Pass |
| T11 — Sort order | CPU: 7, 3, 5, 9. Memory: 6, 1, 2, 4. | Same orders | Pass |
| T12 — Top-N selection | 2 rows, then 3 rows, input unchanged | 2 rows, then 3 rows, input list unchanged | Pass |
| T13 — Valid options | Defaults, given values, `showHelp` true | Same | Pass |
| T14 — Invalid options | Ten `invalid_argument` errors, each with the right message | All ten threw with the expected text, including "-i must be greater than 0", "-n needs a whole number, got "abc"", "-c can't be negative", "missing value after -i", "unknown option --bogus" (with and without a value), "-i can't be more than 86400000 (one day)", and "--sort must be "cpu" or "memory", got "size"" | Pass |
| T15 — Report formatting | `CPU: 18.4%`, `Showing: 2`, `--` for empty values, 15-character names, stream flags restored | Same | Pass |
| T16 — Missing system files | `collect()` throws for both cases | Threw "cannot read …/does_not_exist/stat" and "Invalid aggregate CPU counters" | Pass |
| T17 — End-to-end | Baseline message plus exactly 2 reports | Baseline message and 2 complete reports | Pass |
| T18 — Output failure | `run()` throws on a failed stream | Threw `runtime_error` | Pass |
| M1 — Busy loop | Overall CPU rises, the loop is near 100%, and both drop after stopping | Overall CPU was 51.0% and 50.3% on the 2-core machine (one core fully busy). The busy `sh` showed 99.6–99.7%. After it stopped, overall CPU was 0.0%. | Pass |
| M2 — RSS accuracy | Matches `VmRSS` | PIDs 143, 86, and 99 showed 179548, 28408, and 26280 kB, exactly matching `/proc/<pid>/status` | Pass |
| M3 — Interval timing | About 3 s and 6 s | 3 reports at 1000 ms took 3.017 s, and at 2000 ms took 6.016 s | Pass |

Two extra command-line checks were run by hand. `--sort size` and `-i 0` each printed an error message followed by `Run with --help to see the options.` and exited with code 1, and `--help` printed the usage text.

To check that the tests actually catch mistakes, two deliberate bugs were added one at a time and then reverted. Breaking the CPU sort comparison made T11 fail, and removing the PID-reuse check (the start-time comparison) made T10 fail, leaving 15 of 17 passing each time. After both were reverted, all 17 passed again.

### 5.1 Additional Testing and Bugs Found

After the first 17 tests passed, more testing was done to look for errors the planned tests missed. The test suite was rebuilt with GCC and AddressSanitizer plus UndefinedBehaviorSanitizer (Clang's sanitizer libraries aren't installed on the machine). All tests passed with no memory or undefined-behavior reports, and so did a live run of the monitor. About 20 unusual command lines were tried by hand, the monitor was run for 60 reports while about 900 short-lived processes started and exited, and Ctrl+C, a closed pipe, and a full disk were tried.

| Check | Result |
|---|---|
| Sanitizer build, all tests and a live run | No errors or warnings. |
| 60 reports at 50 ms during heavy process churn | Exit code 0, nothing on stderr, no `nan`, `inf`, or negative values in any report. |
| Ctrl+C and a closed pipe (`\| head`) | Stopped immediately with the normal signal exit codes (130 and 141). |
| Unknown option as the last argument (`-x`, `foo`, `--bogus`) | **Bug 1.** Reported `missing value after -x` instead of `unknown option -x`. |
| `-i 9223372036854775807` | **Bug 2.** The program hung, because it tried to sleep for about 292 million years. |
| Output sent to `/dev/full` | **Bug 3.** Exit code 0 even though nothing could be written. |
| `-i " 5"`, `-i +5`, `--interval=500`, uppercase `-s CPU` | Whitespace and `+` are accepted by the number parser, `--interval=500` is rejected as an unknown option, and `CPU` is rejected because sort names are lowercase. These are consistent, so they were left as they are. |

All three bugs were fixed. The parser now checks that an option is known before asking for its value, intervals above one day (86,400,000 ms) are rejected with a clear message, and `MonitorApp::run()` throws `std::runtime_error` when the output stream fails, which `main()` turns into an error message and exit code 1. T14 was changed to check the text of each error message and not just the exception type. That matters because the old T14 passed even with Bug 1, since the broken case never reached the test. Disabling the fix made the new T14 report 3 failed checks. T18 covers Bug 3, and one of the new T14 inputs covers Bug 2.

## 6. Discussion of Failures and Limitations

No planned test failed in the final run, though the additional testing above found three bugs the original test list had missed. Along the way, the first build failed because `<format>` isn't available in the older GCC on the development machine, so the code uses `<iomanip>` instead. A stale CMake cache also pointed at the old project name after the rename, which was fixed by deleting the `build/` folder. Neither of these was a design problem.

The design and tests still have limitations.

- **Manual tests depend on the live system.** M1–M3 give different numbers on every run, so the table records one run. They check ranges (near 100%, about 3 s) and not exact values. Only T1–T17 are fully repeatable.
- **Small test machine.** The busy-loop test ran on 2 cores, so one busy process shows about 50% overall CPU. On a machine with more cores the overall number would be lower for the same loop.
- **A new process shows `--` for one cycle.** Per-process CPU needs two samples, so a process that appears between reports has no value until the next report.
- **Percentages above 100.** A multithreaded process can use more than one core, so its CPU % can go over 100. This is allowed on purpose (T9), but it can look odd.
- **Short-lived processes can be missed.** A process that starts and exits between two samples is never seen, and one that exits during a scan is skipped (T4).
- **`-s mem` is accepted as an alias.** `--sort` takes `cpu`, `memory`, or `mem`. The tests only check `cpu` and `memory`, and `mem` is not tested directly.
- **Only two sort strategies.** The Strategy pattern makes more easy to add, but nothing beyond CPU and memory is implemented or tested.
- **The one-day interval cap is arbitrary.** It exists to stop overflow and endless sleeps. Nothing in the project needs a longer interval.
- **Sanitizers only ran with GCC.** The normal build and tests use Clang, which couldn't run the sanitizers on this machine.
- **Linux only, and no unit-test coverage of `main()`.** The program depends on `/proc`, and `main()` itself is only exercised by the manual error-handling checks.

## Optional Bonus — Design Pattern

The Strategy pattern is used for sorting. In the original code, the sort mode was scattered across three places: a `SortKey` enum, an `if/else` in `sort_and_limit()` that picked a comparison function, and a separate expression in `main()` that picked the label shown in the report. Adding a new sort mode, like by PID or by name, meant editing all three and keeping them in sync by hand. Missing one could cause the report to claim a different sort order than the one it actually used.

With Strategy, each sort order is its own class that implements `SortStrategy`, and each class provides both its comparison and its label, so the two can't drift apart. `ProcessSorter` plays the context role. It owns one strategy and hands it to `std::sort` without caring which order it is. A small creation function, `makeSortStrategy()`, is the only place a `--sort` name gets matched to a class.

```cpp
class SortStrategy {
public:
    virtual ~SortStrategy() = default;
    virtual bool compare(const ProcessInfo& a, const ProcessInfo& b) const = 0;
    virtual std::string label() const = 0;
};

class CpuSortStrategy : public SortStrategy { /* highest CPU first, "CPU" */ };
class MemorySortStrategy : public SortStrategy { /* highest RSS first, "Memory" */ };

std::unique_ptr<SortStrategy> makeSortStrategy(const std::string& name);

std::vector<ProcessInfo> ProcessSorter::selectRows(const std::vector<ProcessInfo>& processes,
                                                   std::size_t topN) const {
    std::vector<ProcessInfo> rows = processes;   // copy: input is never changed
    std::sort(rows.begin(), rows.end(),
              [this](const ProcessInfo& a, const ProcessInfo& b) { return m_strategy->compare(a, b); });
    if (rows.size() > topN) rows.resize(topN);
    return rows;
}
```

Compared with the basic design, adding a sort order now takes one new class and one line in `makeSortStrategy()`, and nothing in `ProcessSorter`, `Reporter`, `MonitorApp`, or `main()` has to change. Each strategy can also be tested on its own (T11), and the mutation check in Section 5 confirmed that T11 notices when a strategy's comparison is wrong.

# v10 changelog / evidence

## Implemented

1. Sparse two-frontier toppling alongside the v9 reference mode, with exact snapshot/measurement comparisons.
2. Compact vs detailed data layout, selected measurement export, configuration-level snapshots.
3. Relative thresholds and complete preflight validation.
4. CSV controlled starting lattices and ordered stress additions for batch runs.
5. Workload phase timings and throttled progress.
6. Safe cancellation polls in initialization and redistribution, with unfinished additions excluded from counts.
7. Conservative cell count and peak-memory estimation, counter/overflow checks.
8. New Qt/QML batch controls and JSON save/load of experiment parameters.
9. QtConcurrent asynchronous visual initialization and toppling rounds; GUI-thread-only publication of snapshot data.

## Verification performed in release container

- CMake/GCC C++17 build and three CTest suites: passed.
- Original v9 executable vs both v10 algorithms: exact five-frequency CSV parity for 6 geometries, 12 trials, 360 additions.
- Dense and sparse benchmark smoke checks; speed varies by workload.
- Compact relative-threshold sweep covering 6 configurations, 18 trials, 216 additions: passed.
- Selected-measurements export: only requested CSV files written.

## Not verified here

- Full Qt 6.12 GUI compilation / QML interaction on Windows (Qt SDK not installed in this container).
- A repeat of the user's 360,000-independent-trial workload and its throughput/robustness on Windows.
- Interruptions during Windows file-lock races or unusually large 3D workloads.

## Explicit tradeoffs

Compact mode loses the ability to reconstruct individual trial distributions from aggregate frequencies, but `summary.csv` and trial seeds remain. Worker computations improve GUI responsiveness, but file export and Qt paint operations are still handled on the GUI thread. Initialization uses synchronous mathematical toppling rounds; it is *not* physically realistic continuous-time motion.

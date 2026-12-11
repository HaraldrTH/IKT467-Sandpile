# SandpileCore v11.1 — live analytics and expanded visualization

This is a **source release** of SandpileCore v11, extended directly from the user-supplied v10 archive. It retains the six lattice geometries, strict `stress > threshold` rule, fully dissipative nominal-neighbor boundary transfers, synchronous toppling, randomized overloaded initialization and stabilization, five avalanche measurements, batch and 2D visual modes.

## v11 additions

- **Visual threshold parity:** manual 2D visualization and automatic visual sequences support geometry-relative thresholds (`neighbors + k`, offset >= 1).
- **Larger visual lattices:** 2D visualization up to 200 × 200 cells, with zoom, pan, click-to-inspect cell, and optionally drawn stress labels when each cell is large enough to read. Rendering 40,000 cells may be slow depending on machine and geometry; triangular circles are particularly costly.
- **Nonvisual live analytics:** opt in via GUI, select any subset of the five existing frequency distributions. Updates represent **accumulated frequencies per complete configuration** (geometry + side + effective threshold), not per-addition observations. Plot defaults to log-log axes, with linear and normalized views, automatic axes, selectable theoretical guide line, and reference CSV overlay.
- **Zero observations:** zero measurement values and zero-count bins remain in scientific counts; logarithmic plots exclude nonpositive coordinates while reporting no-avalanche count separately.
- **Distance:** exact stored frequency keys are `distance_squared_x4`; charts convert them into Euclidean distances (`sqrt(key) / 2`) for display.
- **Monitoring performance:** live analytics are optional and throttled (default 1,500 ms); plotted data is sampled when a metric has more than 1,200 distinct bins, without modifying CSV data.
- **Controlled CSV examples:** see `sample/controlled/v11/` and its README.
- **Regression:** `v11_controlled_live` checks controlled 5×5 inputs, streaming JSON snapshots, output-mode equality, and active/reference parity.

**Known scope limits:** Live graph aggregation happens within each parameter configuration in the *currently running batch*. Outputs from separate batch runs are not automatically merged; use imported reference CSV for visual comparison. The GUI Qt/QML build is not compiled in this Linux build environment and must be tested with Qt on Windows. Statistical power-law fitting and 1/f spectral analyses remain out of scope.

## Retained v10 functionality

- **Algorithms:** `active` (default) uses a two-frontier sparse synchronous toppling algorithm; `reference` retains v9-style full-lattice scanning. Exact parity tests compare them after each trial and individual round.
- **Output modes:** `compact` (default) writes consolidated frequency tables by configuration and periodic immutable checkpoints rather than one directory per trial. `detailed` retains per-trial frequency files plus combined output.
- **Progress:** time-based and trial-count throttling, while preserving both GUI progress bars.
- **Timings:** per-trial initialization, stabilization, avalanche and save timings in `timings.csv`; compact configuration metadata summarizes phase times.
- **Controlled inputs:** complete lattice CSV and fixed ordered addition CSV (both optional). All provided lattices are stabilized before measured additions.
- **Thresholds:** select `absolute` or `relative` (`threshold = geometry.degree + offset`). Invalid combinations reject the whole batch.
- **Measurement selection:** choose any nonempty subset of the original five outputs.
- **Cancellation:** cooperative cancellation during initialization and toppling; only fully completed stress additions are counted. A partial avalanche must not be recorded as a complete observation.
- **Memory:** checked lattice dimensions, cell count, estimated peak working memory budget and overflow guards.
- **Qt GUI:** new batch controls; save/load reusable JSON experiment configurations; visual initialization and step calculations dispatched to QtConcurrent workers.

## Build — Windows, Visual Studio 2026 + Qt 6.12.0

Open a PowerShell terminal in the extracted `SandpileCore_v11` directory:

```powershell
cmake -S . -B build-vs2026 -G "Visual Studio 18 2026" -A x64 `
  -DCMAKE_PREFIX_PATH="C:/Qt/6.12.0/msvc2022_64" -DSANDPILE_BUILD_GUI=ON
cmake --build build-vs2026 --config Release
ctest --test-dir build-vs2026 -C Release --output-on-failure
& "C:\Qt\6.12.0\msvc2022_64\bin\windeployqt.exe" `
  --qmldir .\ui .\build-vs2026\bin\Release\sandpile_gui.exe
.\build-vs2026\bin\Release\sandpile_gui.exe
```

The GUI executable and `sandpile_batch.exe` should be in the same `bin/Release` folder. Qt was not available in the development container used to build this release, so **the Windows Qt changes require validation on your machine**. The C++ CLI/tests were compiled and tested with GCC on Linux.

Build the headless engine without Qt:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DSANDPILE_BUILD_GUI=OFF
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

## Batch usage

**Compact sweep with relative thresholds and the optimized algorithm:**

```powershell
.\build-vs2026\bin\Release\sandpile_batch.exe `
 --geometries square4,square8,triangular6,cubic6,fcc12,cubic26 `
 --sizes 10:30:10 --threshold-mode relative --thresholds 1,5 `
 --trials 100 --additions 500 --seed 1234 `
 --initial-excess-min 1 --initial-excess-max 10 `
 --algorithm active --output-mode compact --save-every 500 `
 --progress-trials 250 --progress-ms 500 `
 --output results\compact_001
```

**Legacy-style detailed run:**

```powershell
.\build-vs2026\bin\Release\sandpile_batch.exe `
 --geometries square4 --sizes 20 --thresholds 9 `
 --trials 10 --additions 1000 --output-mode detailed --algorithm reference `
 --output results\reference_001
```

**Selected measurements:** `--metrics duration,topplings` exports just the two named frequency tables. Valid names: `duration`, `distance`, `topplings`, `toppled_cells`, `peak_topples`. Internally the distance histogram key is the exact integer `distance_squared_x4`.

### CSV controlled experiments

`--initial-csv PATH` expects a **complete, unique indexed lattice state**, with headers:

- 2D: `row,col,stress`
- 3D: `row,col,z,stress`

`--sequence-csv PATH` specifies exactly one addition per line, in order:

- 2D: `row,col,amount`
- 3D: `row,col,z,amount`

Supply `--additions` equal to the length of the sequence. Every trial reuses the same controlled initial lattice and sequence (but receives its own seed for any remaining random components). All coordinates must be in range for **every** selected geometry/size; a complete initial file must contain exactly one record for every cell in each selected size. The model always stabilizes initial states before measuring the additions. These modes are available in batch mode; a visual controlled-input editor is not yet provided.

### Storage, reproducibility and cancellation

`results/.../summary.csv` always contains one line per processed trial. `timings.csv` contains time breakdowns. Each configuration has a `combined_frequency/` folder, plus immutable compact `checkpoint_N/` folders if enabled. In detailed mode it also has `trial_N/final/` and optional per-trial snapshots. Existing output folders are never overwritten, and Windows directory-finalization errors are retried. Incomplete `.tmp` files are preserved for recovery.

The initial lattice is randomized from uniformly distributed integers `threshold + excess_min` through `threshold + excess_max`, inclusive, unless a controlled CSV is supplied. Trial seed is `splitmix64(base_seed + configuration_index*trials + trial_index)` with zero-based indices. Identical seed **and** generator algorithm, draw order and configuration are required for true replay. `summary.csv` logs every trial seed.

On cancellation during a round, that unfinished round/addition does **not** contribute to frequency counts. Previously completed additions are saved with an `interrupted` status. Full-state checkpoint resumption is not provided. Cancellation during the preflight CSV parse is not instantaneous.

### Important limits

- Geometry `square4`, `square8`, `triangular6`, `cubic6`, `fcc12`, `cubic26`.
- Side lengths: integers 3–10000, additionally constrained by `--max-cells` (default 2,000,000) and `--max-memory-mib` (default 1024).
- Threshold must be **strictly greater** than the nominal neighbor count, and no greater than 1,000,000,000 minus initial excess maximum.
- Stress is an integer; cells topple **once per synchronous round** when strictly above threshold.
- Each toppling removes the nominal neighbor count; unavailable boundary neighbors dissipate one unit each.
- The initial overloaded stabilization is not included in avalanche frequency tables.
- Default `--max-total-additions` is 50 million; `--save-every` positive.

## Testing and parity with v9

`tests/test_v10.cpp` checks every geometry, multiple sizes, synchronized round parity, complete lattice equality, boundary stress accounting, cancellation and measurement selection. The original v9 unit tests are retained. A separate end-to-end replay using the actual v9 batch executable compared all five exported distributions exactly across **six geometries, 12 trials and 360 measured additions**, matching both v10 algorithms.

A single illustrative sparse-lattice benchmark (10 trials × 1000 controlled additions, 100×100) took approximately **0.37 s** with the reference algorithm and **0.017 s** with active cells. A different workload (two 40×40 geometries, repeated randomized initialization, 300 additions × 10 trials) showed **no overall speedup**: active processing took approximately 0.48 s versus 0.41 s reference in a single run. Neither number should be taken as a general speed guarantee. The performance gain depends on the density of unstable cells, initialization overhead and file output.

## Architectural documentation

- `docs/ARCHITECTURE.md` — model architecture and thread boundaries.
- `docs/V10_CHANGELOG.md` — implementation details and test status.
- `docs/TODO.md` — remaining functionality and unverified features.
- `docs/DECISIONS.md` — scientific assumptions inherited from v9.

**Not implemented:** parsing the proposed SEL custom textual language, generic in-GUI lattice editing, power-law/1/f fitting, full-state resume, user-configurable neighbor geometry, and distributed execution.


## Live analytics CLI switches

By default no live snapshots are emitted. Use `--live-analytics 1 --analytics-ms 1500` with `sandpile_batch` to emit throttled `SP_ANALYTICS { ... }` records to standard error for the GUI. When disabled (`--live-analytics 0`), the computational engine behaves like v10. Each live snapshot is cumulative within the current configuration, and the frequency CSVs remain authoritative. Use the GUI **Enable live graphs** checkbox for the simplest setup.

The theoretical power-law curve is anchored to the first positive observed point for illustration and **is not a statistical fit**. Imported reference CSVs have the same two-column layout as exported `*_frequency.csv` files and should be compared only with compatible model rules and configurations. Normalization is `count / total stress additions` and includes zero-avalanche additions in the denominator.


## v11.1 updates

See [docs/V11_1_CHANGELOG.md](docs/V11_1_CHANGELOG.md). During dense stabilization the GUI status reports elapsed seconds, completed toppling rounds, and topplings; the addition progress bar remains at zero until initialization finishes. Qt Quick Controls Basic is selected programmatically for high-contrast dark inputs.

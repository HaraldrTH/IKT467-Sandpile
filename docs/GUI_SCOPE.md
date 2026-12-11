# GUI scope (v10)

## Batch mode

- Researcher-oriented Qt/QML screen launches the standalone C++ `sandpile_batch` executable.
- Six 2D/3D geometry choices, absolute or neighbor-relative thresholds, side-length ranges, independent trials and additions per trial.
- Compact or detailed saving, active or reference algorithm, configurable measurement subset, controlled CSV input paths, seeds, snapshots, timed/trial-count progress notifications and stop/save.
- GUI JSON configuration Save/Load provides reusable experiment setup; the CLI does not parse SEL textual experiment descriptions.
- GUI displays both overall and current-trial completed additions, not estimates of remaining avalanche time.

## Visual mode

- Square4, square8 and triangular6 only; 3D visualization excluded by original scope.
- Manual step-by-step playback and automatic visual experiment sequences, with color-coded cells and physical triangular staggering.
- Heavy visual initialization and per-round toppling calculations are dispatched to QtConcurrent workers; completed immutable snapshots are published on the GUI thread.
- GUI-thread disk exports and Canvas rendering remain; these could still affect responsiveness in very large visual sequences.

## Validation notes

Qt libraries are not present in the build environment for this artifact. Windows/MSVC2026/Qt6.12 compilation and interactive testing are necessary, including tests of worker cancellation, automatic visual trials, and JSON import/export.

# SandpileCore v11 changelog

## Added
- Relative thresholds in both 2D visual modes, using nominal degree + selected offset.
- Visual 2D side up to 200, zoom/drag pan/scroll wheel, optional stress labels, click-to-inspect.
- Opt-in accumulated live histogram snapshots from headless batches.
- QML Canvas frequency plots for five existing avalanche measurements, with default log-log axes, dynamic bounds, raw/relative counts, power-law guide and CSV reference overlay.
- Controlled input CSV examples and integration test.

## Preserved
- Six geometries, strict threshold inequality, open boundaries, synchronous toppling, independent and evolving trials, compact/detailed exports, algorithms active/reference, cancellation and JSON configuration.

## Validated
- Linux/GCC CLI builds; existing 3 C++ test suites and new v11 controlled-input + live histogram integration tests all pass.
- Active/reference frequencies equal, and turning live analytics on/off does not change scientific output for the controlled test.

## Not yet verified
- Windows Qt 6.12 GUI compile and runtime behavior (Qt unavailable here).
- Visual 200×200 frame rate and GPU/CPU characteristics on user hardware.
- Cross-experiment automatic historical frequency merging, reference statistical fitting, and spectral 1/f noise analysis.

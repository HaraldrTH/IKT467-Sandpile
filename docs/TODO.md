# SandpileCore v11 — remaining and unverified tasks

## Validate on the Windows Qt 6.12 development setup
- Compile GUI with Qt Quick/Controls/Concurrent.
- Test automatic/manual relative thresholds for square4, square8 and triangular6.
- Test large square and triangular lattices at 80, 100, 150 and 200, noting frame rate and interaction responsiveness.
- Test zoom/pan/cell inspection/numerical stress labels at several grid sizes.
- Test live histogram updates, metric selection, log-log/linear toggle, reference CSV import, and theory curve overlay.
- Test GUI-controlled batch cancellation while live graph updates are emitted.

## Potential future improvements
- Persistently merge same-configuration frequency distributions across **different** batch executions with provenance and explicit sampling-policy controls.
- Optional high-performance texture/image rasterizer for 200×200 triangular visual rendering.
- Power-law fitting with uncertainty/model comparison; 1/f spectral analysis needs time-series output.
- Controlled initial states and ordered addition sequences in visual mode (only batch supports them currently).
- Optionally allow explicit reference plot axis locks for across-configuration comparison.

All scientific v10 rules, six geometries, active/reference algorithms and export modes remain preserved.

## v11.1 outstanding verification and performance
- Compile and manually verify new high-contrast Qt Quick Controls on Windows Qt 6.12; verify ComboBox popup, SpinBox keyboard editing and keyboard focus, TextArea backgrounds, analytics selectors.
- Verify cubic-26 initialization heartbeat and responsive cancellation at side 80+ on Windows.
- Benchmark a possible hybrid/dense-specific toppling algorithm with exact reference parity before adoption. v11.1 does not introduce such an algorithm.

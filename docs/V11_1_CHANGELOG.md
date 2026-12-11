# SandpileCore v11.1 — Diagnostics and interface maintenance

## Changes
- Introduced `SP_PHASE` stabilization heartbeat events with configuration/trial, elapsed milliseconds, completed synchronous rounds, and total initialization topplings. Progress bars continue to count **completed additions**, not estimates of stabilization progress. There is no invented percentage or ETA.
- Instrumented `Lattice::settle` and `settle_3d` with an optional per-round callback. It does not modify the model, results, toppling order, random inputs, or CSV formats.
- Added UI interpretation of phase events and a warning when cubic-26 sweeps request side lengths >=60.
- Selected Qt Quick Controls **Basic** style and consistent dark controls with bright text for text fields, combo boxes (including popup items), spin boxes, and text areas. Fixed reference metric ComboBox `id` collision that produced `undefined` to `QString` warnings.
- Preserved compact and detailed CSV modes, reference and active toppling methods, six geometries, existing analytics, visual grids up to 200, and controlled inputs.

## Performance finding
The slowdown for large cubic-26 grids occurs primarily in the **initial overloaded-state stabilization**. Large 3D lattices contain hundreds of thousands or millions of cells; all initially overloaded cells can cause many synchronous rounds with 26-neighbor redistribution. The v11.1 maintenance release improves diagnostic visibility; it does **not** claim a new dense-toppling acceleration or a reduction in computational complexity.

## Verification
- `ctest` covers core simulation, 3D geometry, algorithm parity, v11 controlled inputs and live analytics, and v11.1 callback and phase-event tests.
- Exact avalanche-frequency CSV and scientific summary parity between v11 and v11.1 was checked using identical inputs for all six geometries. Timing CSV values are expected to differ because they measure elapsed runtime. Toppling and geometry rules remain unchanged. Cancellation during cubic-26 initialization was also verified.
- GUI compiled or runtime-tested on Windows/Qt: **not verified in the Linux tool environment**. Build with the user's Qt 6.12 MSVC kit and check styles, ComboBox behavior, spinbox editing, progress status, graphs, and cancel.

# SandpileCore v9 — changes from v8

1. Removed `GeometryKind::Cubic14` and `cubic14` CLI/UI support. Historical `cubic14` outputs remain historically distinct and must never be relabeled.
2. Added `GeometryKind::FCC12` and the `fcc12` option to the headless batch engine and Qt experiment-mode form.
3. Added ABC-stacked close-packed spherical-center coordinates, using unit contact distances and vertical separation `sqrt(2/3)` between layers. Storage is still an N×N×N indexed box, with a staggered physical boundary.
4. Implemented 12 reciprocal unit-distance neighbor links per interior FCC cell: six in-plane, three above, three below.
5. Extended the exact squared physical-distance frequency measure to FCC, retaining the existing `4×d²` CSV encoding.
6. Updated GUI validation so FCC counts as 3D, and the strict FCC threshold minimum is 13.
7. Added exhaustive per-parity/per-layer FCC neighbor tests, Euclidean-distance tests, topology tests, initial stabilization/boundary conservation, reproducible seeded additions, and a rejection test for obsolete `cubic14`.
8. Updated architecture, requirements, TODO and example commands. The visual GUI remains 2D only.

**Verification:** C++ tests pass with GCC on Linux. 3D smoke batch with cubic6,fcc12,cubic26, two trials each, eight additions per trial successfully produced 48 observations. Qt QML GUI source was updated but cannot be compiled in this environment; Windows validation remains necessary.

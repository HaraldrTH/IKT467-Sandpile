# Confirmed scientific choices and open questions (v10)

## Confirmed and implemented
- Implemented 2D: square4 (cardinal), square8 (cardinal+diagonal), triangular6 (staggered equilateral packing).
- Implemented 3D: cubic6, fcc12 (six in a triangular layer, three above, three below, ABC stacking), cubic26. All 3D experiments use N×N×N index storage; FCC physical positions are staggered.
- Finite region is N rows × N columns, with an odd-row shift RIGHT by 0.5 cell in triangular6.
- Center spacing of four cardinal square links = 1; square diagonal length = sqrt(2); all six triangular nearest-neighbor links = 1.
- Toppling requires `stress > threshold` and threshold MUST be strictly greater than nominal neighbor degree.
- Every toppling loses one grain per nominal direction; out-of-bounds transfer dissipates.
- Every unstable cell topples once in a synchronous round; decisions use the beginning-of-round stress state.
- Initial stressed lattice is randomized uniformly above threshold, then stabilized with its toppling events excluded from frequency measurements.
- Randomly chosen single-grain additions follow one another on the evolving stabilized lattice; controlled CSV sequences are also supported.
- Five marginal frequency tables, with compact aggregation or detailed per-trial export, plus reproducibility metadata.
- Independent trial count selected before the sweep in CLI or GUI; distinct seeded initializations.
- Periodic partial **result snapshots** without full-state recovery.

## Questions for later
1. Is **square-indexed** sufficient for the triangular lattice? Its outer physical boundary is staggered, not a perfect geometrical square. If the physical outline must be square, edge trimming or another boundary convention is needed.
2. Should the initial excess stress range be part of the sweep, rather than fixed across all parameter combinations?
3. Relative thresholds are now available using `neighbors + delta`, where delta >= 1.
4. Additional future parameter axes: initial stress range, stressor strength (currently always 1), neighborhood-specific physics and optional burn-in.
5. Progress notifications are throttled; visual initialization and toppling computations are now on worker threads (Windows Qt verification remains pending).
6. Performance guardrail and use of parallel trials need profiling first, especially on 3D lattices.

## Current Qt/QML interface (v10, Windows verification pending)
- Experiment GUI controls all six 2D/3D geometries through the separate headless `sandpile_batch` program, including FCC12.
- Visual mode and automatic visual sequences are intentionally restricted to 2D.
- Batch progress reports completed additions; a unique stop flag supports cooperative cancellation.
- FCC uses 12 nearest unit-distance connections per interior cell, and `stress > threshold` requires an FCC threshold of at least 13.
- FCC **ABC** layer stacking is distinct from HCP **AB** stacking. No `cubic14` alias is accepted.

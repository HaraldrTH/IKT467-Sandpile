# v10 architecture

```mermaid
flowchart TB
    GUI[Qt/QML batch and visual screens] --> BC[BatchController - QProcess]
    GUI --> VS[VisualSequenceController - QTimer]
    GUI --> VC[VisualController - QtConcurrent]
    BC --> B[standalone C++ batch executable]
    B --> CFG[Preflight: sweep + threshold + CSV + memory]
    CFG --> ENG[Lattice - C++17]
    VS --> VC
    VC --> ENG
    ENG --> GEO[Geometry: six arrangements]
    ENG --> REF[Reference full scan]
    ENG --> ACT[Active two-frontier]
    B --> F[Frequency accumulator]
    F --> C[Compact checkpoint writer]
    F --> D[Detailed per-trial writer]
    B --> MET[Timings / progress / summary]
```

## Model invariants

- An unstable cell (`stress > threshold`) topples once in a synchronous step.
- No newly destabilized cell topples in that same step.
- Full nominal degree is removed, including lost stress at boundaries.
- Each step conserves stress except for recorded boundary loss.
- Reference and active algorithms produce identical states, toppling indices and measured outcomes for the same input states and additions.
- Both algorithms work with 2D square-4, square-8, triangular-6 and 3D cubic-6, FCC-12, cubic-26.

## Worker ownership

The GUI thread owns the VisualController QObject, publishes the lattice snapshot and updates QML. QtConcurrent worker tasks create/settle a new lattice or execute a single toppling round on the existing engine. A single worker operation is in flight at a time; the QFutureWatcher signal causes a safe GUI-thread state publication. Cancellation is carried by an atomic token. The separate batch executable remains independently cancellable through a stop flag or Ctrl+C.

## Data provenance

The controller records the exact geometry and effective threshold (including relative mode), random seed, selected measurements, and completed additions. Compact exports aggregate within each full configuration, preserving trials via summary rows. Detailed mode maintains separate trial frequency tables.

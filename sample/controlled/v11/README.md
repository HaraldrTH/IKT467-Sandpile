# v11 controlled-input sample datasets

Each CSV uses **zero-based** coordinates, not 1-based grid locations.

- `initial_full_3x3.csv`: all 9 cells, initial center stress = 5. Use `--geometries square4 --sizes 3 --thresholds 5`.
- `ordered_additions_3x3.csv`: 2 ordered additions at `(1,1)`, amount 1 each. Set `--additions 2`.
- `initial_full_5x5.csv`: all 25 cells, with center and its four cardinal neighbors at stress 5. This starts stable under strict `stress > 5`.
- `ordered_additions_5x5.csv`: 6 ordered additions, including a strength-2 addition. Set `--additions 6`.

**IMPORTANT:** The program always stabilizes the imported lattice before it starts measured additions. For the given examples, initial configurations are already stable. CSV values must contain one and only one entry per cell; the sequence length must exactly match the configured additions per trial. Choose **one size per controlled batch**, because a full initial lattice must match every configuration in the sweep.

## Windows CLI example, from the project root

```powershell
.\build-vs2026\bin\Release\sandpile_batch.exe `
  --geometries square4 --sizes 5 --thresholds 5 `
  --trials 3 --additions 6 --seed 12345 `
  --initial-csv sample/controlled/v11/initial_full_5x5.csv `
  --sequence-csv sample/controlled/v11/ordered_additions_5x5.csv `
  --output results/controlled_v11_5x5
```

Note: in the GUI you can paste the same relative CSV paths into the two controlled-input text boxes in experiment mode.

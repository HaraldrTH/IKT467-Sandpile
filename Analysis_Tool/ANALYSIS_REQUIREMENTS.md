# SandpileCore research analysis — requirements specification

## A. Data ingestion and repeatability

**R1.** Accept one or more *complete* SandpileCore v11/v11.1 batch output directories (`summary.csv` and `configuration_NNNN/combined_frequency/*.csv`). Never combine the saved `checkpoint_N` files or per-trial files with the already-combined final frequencies.

**R2.** Identify a lattice configuration by `(geometry, side length, effective numerical threshold)`. Neighbor count is derived from geometry. The default analysis combines separate trials and separate batch folders sharing those values. Record source folders, seed/procedure context where available, and completed-addition counts. Provide a stricter alternate grouping that preserves initialization type, excess range, ordered-addition procedure, and additions per trial.

**R3.** Read all selected existing distributions: duration, total topplings, distinct toppled cells, propagation distance, and peak simultaneous topplings. Convert encoded `distance_squared_x4` to `sqrt(key)/2`, *without* modifying source CSVs. Treat all completed additions, including no-avalanche events, as observations.

**R4.** Verify every present frequency table sums to the actual completed additions in `summary.csv`; report inconsistencies. Do not mistake missing unselected measurements for zeros.

## B. Scientific visual comparisons

**R5.** Produce a separate, multi-configuration **log-log** overlay for each available measurement (positive x and y only). Use normalized frequencies by default for comparisons with different numbers of additions; also offer raw counts.

**R6.** Show exactly how zeros are handled: a zero-valued measurement is a real observation retained in totals and summaries, but cannot be drawn at x=0 on logarithmic axes. A zero-frequency bin is kept in source data but not drawn at y=0.

**R7.** Produce cross-metric comparisons of **aggregate mean statistics by configuration**. The five separate marginal histograms cannot reconstruct per-event correlations or per-avalanche scatter plots; those require additional raw paired data.

**R8.** Allow plots to scale to measured maxima; do not assume predefined maximum avalanche duration, size, or distance.

## C. Power-law hypothesis testing

**R9.** Fit discrete upper-tail distributions for integer-valued measurements using a properly normalized zeta-family probability `p(x|alpha,xmin)=x^(-alpha)/zeta(alpha,xmin)`, alpha > 1. Choose candidate xmin via minimum Kolmogorov–Smirnov (KS) distance subject to a minimum number of tail observations. Show estimated alpha, xmin, tail observations and fraction, and KS.

**R10.** Include a cautious bootstrap goodness-of-fit diagnostic and compare against a discrete exponential (geometric) tail on the same support using likelihood ratios. The initial implementation uses **conditional fixed-xmin parametric resampling**, not the full semi-parametric cutoff-reselection procedure of Clauset et al. Therefore the supplied p-values are screening diagnostics, not calibrated definitive tests of the complete distribution.

**R11.** For the distance metric, provide exploratory continuous Pareto-tail diagnostics, clearly labeled approximate because geometry-dependent allowed distances are irregular and discrete. Do not overlay the fitted density on point probabilities as if their units were equivalent.

**R12.** Provide a fixed common-cutoff comparison table for like-for-like inspection. Report that equal cutoff does not correct finite-size effects, protocol differences, or model misspecification. Do not silently rank one geometry as scientifically more SOC-like from a single number.

**R13.** Treat comparisons to the 1987 BTW paper as **reference comparisons**, not exact exponent expectations. The paper's affected-site cluster size is closest to SandpileCore's `toppled_cells`, *not* its `topplings` statistic; threshold and initialization assumptions differ.

## D. Actual 1/f noise tests

**R14.** Never equate a power law in avalanche sizes with `1/f` noise. A temporal spectrum requires an **ordered, evenly spaced** time series of a specified dynamic variable (e.g. number of topplings per synchronous global clock tick, with inter-event conventions defined). The five present histograms cannot reconstruct temporal order.

**R15.** If such a series is provided separately, estimate Welch power spectral density `S(f)`, fit `S(f) ~ f^(-beta)` across an explicitly specified frequency range, report beta, distance `|beta-1|`, and a descriptive log-slope goodness-of-fit. These are preliminary diagnostics, not an automatic proof of `1/f` noise or SOC.

## E. Scientific cautions and deliverables

**R16.** Save plots, `fit_results.csv`, `fixed_cutoff_comparison.csv`, `configuration_sources.csv`, a human-readable interpretation report, and optional spectral results. Never overwrite or modify experimental source data.

**R17.** Preserve definitions and caveats: nonstationary initialization, burn-in, correlated sequential stress additions, insufficient sample size, finite-size cutoffs, different effective geometry/physical dimensionality, and sensitivity to xmin can all change conclusions.

**R18 (future).** For publication-level inference, implement/full-validate semi-parametric bootstrap with cutoff reselection; compare additional models (lognormal, truncated power law); include confidence intervals via block/trial bootstrap, holdout tests, burn-in/steady-state diagnostics, and finite-size scaling. Do not label these implemented.

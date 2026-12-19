# Phase 3 — Shake Detection Algorithm

## 1. 4 ms Micro-Binning

Raw Input report intervals vary widely across devices (~7 ms nominal at 140 Hz, bursts down to 0.132 ms, gaming mice at 1000–8000 Hz). `MicroBinBuffer` aggregates consecutive packets arriving within `4 ms` of the active bin start into a single `MicroBin` accumulating `sumDx`, `sumDy`, `sumDistance`, `eventCount`, `startTimestampNs`, and `endTimestampNs`. Nothing is discarded.

## 2. Rotation-Invariant Principal Axis

Over all active bins inside the rolling window (`650 ms`), compute the 2×2 displacement scatter matrix:

$$S_{xx} = \sum dx_i^2, \quad S_{yy} = \sum dy_i^2, \quad S_{xy} = \sum dx_i dy_i$$

The principal eigenvector angle normalized to $[0, \pi)$ is:

$$\theta = \frac{1}{2} \operatorname{atan2}(2 S_{xy}, S_{xx} - S_{yy})$$

with eigenvalues $\lambda_1 \ge \lambda_2 \ge 0$ and axis consistency:

$$c_{\text{axis}} = \frac{\lambda_1 - \lambda_2}{\lambda_1 + \lambda_2} \in [0, 1]$$

Linear back-and-forth shaking at **any angle** yields $c_{\text{axis}} \approx 1.0$; circular wandering yields much lower consistency.

## 3. Stroke Segmentation & Dead-Zone

Each bin delta is projected onto the unit principal axis $\mathbf{u} = (\cos\theta, \sin\theta)$. Consecutive same-sign projections form a stroke. Opposite-sign projections do **not** split the stroke until accumulated counter-displacement reaches `deadZoneCounts` (`8.0` device counts), eliminating ±1/±2 optical sensor jitter.

A stroke qualifies when:
- $|D_k| \ge 45.0$ counts (`minimumStrokeAmplitude`)
- $V_k = |D_k| / \max(\Delta t_k, 0.25\text{ ms}) \ge 550.0$ counts/s (`minimumVelocity`)

## 4. Balanced Direction Reversals

Adjacent qualified strokes with opposite signs count as a reversal only when:
- Inter-stroke gap $\le 240\text{ ms}$ (`maxInterStrokeGapNs`)
- Amplitude balance $\min(|D_{k-1}|, |D_k|) / \max(|D_{k-1}|, |D_k|) \ge 0.35$ (`minimumReversalStrength`)

## 5. Composite Confidence Scoring

Weights sum to `1.0`:

| Signal | Weight | Rationale |
|---|---|---|
| `reversalScore` | `0.30` | Primary indicator of deliberate back-and-forth oscillation (`reversals / 3`). |
| `velocityScore` | `0.20` | Separates rapid shakes from slow wandering/drawing. |
| `amplitudeScore` | `0.15` | Ensures intentional displacement beyond micro-corrections. |
| `axisConsistencyScore` | `0.15` | Distinguishes linear shaking from aimless circular motion. |
| `pathEfficiencyScore` | `0.10` | `1 - (netDisp / totalPath)`: high for back-and-forth, ~0 for straight swipes. |
| `temporalScore` | `0.10` | Rewards compact bursts inside the rolling window. |

Hard minimums additionally require `qualifiedStrokes >= 3`, `qualifiedReversals >= 2`, and `confidence >= 0.72` (`activationThreshold`).

## 6. False-Positive Philosophy

A slightly conservative detector is preferable to unexpected cursor enlargement during work. Drag/paint/text-selection protection (`ignoreWhileMouseButtonDown = true`) clears active tracking while any mouse button is held down.

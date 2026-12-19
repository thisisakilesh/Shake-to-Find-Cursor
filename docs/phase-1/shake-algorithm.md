# Phase 1 — Original Shake Detection Algorithm & Animation Design

---

## 1. Design Goals

The original algorithm improves on naive path-to-bounding-box ratios by requiring **intentional, rhythmic back-and-forth energy** while remaining independent of screen resolution, mixed DPI, and mouse edge clipping.

Requirements:
- Detect intentional rapid shaking along **any angle** (horizontal, vertical, diagonal).
- Ignore normal linear movement, fast dual-monitor swipes, slow drawing/sculpting circles, and single accidental bumps.
- Avoid false positives in **windowed/borderless games** and **drag/paint operations**.
- Operate consistently across different mouse DPI/sensitivity levels and multi-monitor scaling setups.
- Zero heap allocations in the hot input path.

---

## 2. Detection Pipeline

```text
Raw Input Packet (WM_INPUT / GetRawInputData)
   │
   ▼
Pre-processing
   • Extract relative delta (dx, dy); normalize MOUSE_MOVE_ABSOLUTE
   • Discard zero-delta events (clicks, wheel)
   • Record monotonic timestamp t (QPC seconds, double)
   • Coalesce very close packets (Δt < 4 ms) into micro-bins
   │
   ▼
Movement History (fixed-size Ring Buffer, rolling window W = 450 ms)
   • Stores { t, dx, dy, speed, cumulativeDist }
   • Evicts entries older than (t_now - W)
   │
   ▼
Direction & Stroke Analysis
   • Estimate dominant shake axis using recent squared-delta covariance (or EMA)
   • Project each delta onto the dominant axis → signed displacement s_i
   • Segment consecutive same-sign projections into strokes
   • Qualify a stroke only if:
       - |strokeDisplacement| >= minStrokeDistance
       - strokeMeanSpeed      >= minStrokeSpeed
       - strokeDuration       <= maxStrokeDuration
   │
   ▼
Composite Shake Score
   • reversalScore    (qualified sign flips within window)
   • efficiencyScore  (totalPath / max(netDisplacement, eps))
   • velocityScore    (normalized median qualified stroke speed)
   • consistencyScore (regularity of stroke amplitudes & intervals)
   │
   ▼
Hysteresis Threshold
   • Idle   → Active when score >= activateThreshold (1.0)
   • Active → Idle   when score <  sustainThreshold  (0.55)
   │
   ▼
Context Guards (cursor visible, not suppressed, not fullscreen, optional button-up)
   │
   ▼
Activation / Extension / Cooldown (cooldown = 350 ms after returning to NORMAL)
```

---

## 3. Mathematical & Logic Model

### 3.1 Pre-processing & Units

Each raw input packet produces a delta vector $\mathbf{d}_i = (dx_i, dy_i)$ in **device counts** (raw mouse units) at monotonic timestamp $t_i$ (seconds).

> **Note on DPI/sensitivity invariance:** Device counts scale with mouse hardware DPI, *not* with Windows display scaling (100% vs. 200%) or monitor resolution. To further accommodate users with 400 DPI vs. 3200 DPI mice, a single user-facing **sensitivity multiplier** $\alpha \in [0.25, 4.0]$ (default `1.0`) scales the displacement/speed thresholds uniformly.

Micro-binning merges packets arriving within `minBinSeconds = 0.004` (4 ms) by summing $(dx, dy)$ and keeping the bin timestamp so 4000–8000 Hz gaming mice behave identically to 125–1000 Hz office mice.

### 3.2 Dominant Axis Estimation

Over the active rolling window $W$ (default `0.45 s`), compute the 2×2 scatter matrix of binned displacements:

$$S_{xx} = \sum dx_i^2, \quad S_{yy} = \sum dy_i^2, \quad S_{xy} = \sum dx_i \, dy_i$$

The principal eigenvector direction $\mathbf{u} = (\cos\theta, \sin\theta)$ satisfies:

$$\theta = \frac{1}{2} \operatorname{atan2}\bigl(2 S_{xy},\; S_{xx} - S_{yy}\bigr)$$

Using the principal eigenvector makes detection **fully rotation-invariant** (horizontal, vertical, or 45° shaking produce identical scores) at negligible cost (~10 floating-point ops per bin).

### 3.3 Stroke Segmentation & Qualification

Project each binned displacement onto $\mathbf{u}$:

$$p_i = dx_i \cos\theta + dy_i \sin\theta$$

Group consecutive projections with the same sign into a **stroke** $k$, tracking:
- Signed displacement $D_k = \sum p_i$
- Duration $T_k$
- Mean projected speed $V_k = |D_k| / \max(T_k, \epsilon)$

Ignore tiny sign flips whose magnitude falls below a noise floor $d_{\text{noise}}$ (e.g., `8 counts × α`) so optical sensor jitter never splits a real stroke.

A stroke $k$ is **qualified** if:
1. $|D_k| \ge d_{\text{min}}$ (default `45 counts × α`)
2. $V_k \ge v_{\text{min}}$ (default `600 counts/s × α`)
3. $T_k \le T_{\text{max}}$ (default `0.22 s`)

A **qualified reversal** occurs each time two consecutive qualified strokes have opposite signs.

### 3.4 Composite Shake Score

Let:
- $R$ = count of qualified reversals in the active window $W$.
- $L = \sum \|\mathbf{d}_i\|$ = total Euclidean path length in $W$.
- $N = \bigl\|\sum \mathbf{d}_i\bigr\|$ = net start-to-end displacement in $W$.
- $\tilde{V}$ = median speed of qualified strokes in $W$.
- $c_A = 1 - \min(1,\, \sigma(|D|) / \mu(|D|))$ = amplitude consistency across qualified strokes in $[0, 1]$.

Define normalized terms (each clamped to $[0, 1.5]$):

$$\text{revNorm} = \frac{R}{R_{\text{req}}}, \quad R_{\text{req}} = 3$$

$$\text{effNorm} = \frac{\min(L / \max(N, 1.0),\; 6.0)}{3.0}$$

$$\text{velNorm} = \frac{\tilde{V}}{v_{\text{ref}}}, \quad v_{\text{ref}} = 1400 \cdot \alpha$$

Combined score:

$$\text{score} = \text{revNorm} \cdot \Bigl(0.45 \cdot \text{effNorm} + 0.35 \cdot \text{velNorm} + 0.20 \cdot c_A\Bigr)$$

### 3.5 Decision Rules, Hysteresis & Cooldown

- **Activation gate (hard minimums):** Require $R \ge 2$ AND `score >= activateThreshold` (default `1.0`).
- **Sustain gate (hysteresis):** Once active, shaking is considered ongoing while `score >= sustainThreshold` (default `0.55`).
- **Cooldown:** After transitioning from `DEACTIVATING` → `NORMAL`, suppress new activations for `cooldownMs = 350 ms` (configurable) to prevent accidental double-triggers from trailing deceleration.
- **Pause/Button guards:**
  - Reset window immediately on session lock, display change, or cursor hide.
  - Optional `ignoreWhileMouseButtonDown` (default `false` or configurable; recommended `true` for drawing/CAD users) skips reversal counting while primary/secondary button is held.

### 3.6 Pseudocode

```text
function processDelta(t, dx, dy):
    if isZero(dx, dy) or t < lastTime:
        return NO_CHANGE

    if inCooldown(t):
        return NO_CHANGE

    bin = history.appendOrMerge(t, dx, dy, config.minBinSec)
    history.evictOlderThan(t - config.windowSec)

    if history.count() < 4:
        return NO_CHANGE

    axis = computePrincipalAxis(history)
    strokes = segmentStrokes(history, axis, config.noiseFloor * alpha)
    qualified = filterQualified(strokes,
                                minDist = config.minStrokeDist * alpha,
                                minSpeed = config.minStrokeSpeed * alpha,
                                maxDur = config.maxStrokeDurSec)

    reversals = countOppositeSignTransitions(qualified)
    if reversals < config.minReversals:
        return evaluateSustain(0.0)

    totalPath = history.totalPathLength()
    netDisp = history.netDisplacementMagnitude()
    efficiency = clamp(totalPath / max(netDisp, 1.0), 0.0, 6.0) / 3.0
    velNorm = clamp(medianSpeed(qualified) / (config.refSpeed * alpha), 0.0, 1.5)
    consistency = amplitudeConsistency(qualified)

    score = (reversals / config.targetReversals) *
            (0.45 * efficiency + 0.35 * velNorm + 0.20 * consistency)

    if !isActive and score >= config.activateThreshold:
        return SHAKE_TRIGGERED
    if isActive and score >= config.sustainThreshold:
        return SHAKE_CONTINUED
    return evaluateSustain(score)
```

---

## 4. False-Positive Rejection Matrix

| Scenario | Why Our Algorithm Rejects It |
|---|---|
| Fast straight swipe across two monitors | `reversals == 0` and `efficiency ≈ 0.33`. Fails immediately. |
| Slow tight circle while reading/drawing | Fails `minStrokeSpeed` and `maxStrokeDurSec`. |
| High-DPI sensor resting jitter | Below `noiseFloor` and `minStrokeDist`. |
| Single overshoot + quick correction | Only 1 reversal (`< minReversals`). |
| Erratic accidental bump | Low `consistency` and insufficient reversals. |
| Fullscreen / D3D game | Suppressed by `SHQueryUserNotificationState` and cursor visibility guard. |
| Windowed game / dragging / painting | Optional `ignoreWhileMouseButtonDown` suppresses firing/dragging shakes. |

---

## 5. Cursor Animation State Machine

```text
NORMAL
   │  (SHAKE_TRIGGERED & context guards pass)
   ▼
ACTIVATING  ─────── (progress >= 1.0) ──────►  ACTIVE_LARGE
   ▲                                                │
   │ (SHAKE_TRIGGERED / SHAKE_CONTINUED             │ (no shake for holdMs)
   │  during DEACTIVATING)                          ▼
   └────────────────────────────────────────── DEACTIVATING
                                                    │ (progress >= 1.0)
                                                    ▼
                                                 NORMAL  (+ cooldownMs)
```

### 5.1 Parameters (All Internally Configurable)

| Parameter | Default | Range | Description |
|---|---|---|---|
| `maxScale` | `3.5` | `1.5 – 8.0` | Target scale factor relative to the cursor's normal DPI-scaled size. |
| `activateDurationMs` | `140` | `0 – 1000` | Duration for `1.0 → maxScale` transition (`0` = instant). |
| `deactivateDurationMs` | `220` | `0 – 1000` | Duration for `maxScale → 1.0` transition (`0` = instant). |
| `holdTimeoutMs` | `450` | `0 – 5000` | Time cursor stays enlarged after shaking stops before shrinking. |
| `cooldownMs` | `350` | `0 – 2000` | Re-arm delay after returning to `NORMAL`. |
| `activateEasing` | `EaseOutCubic` | Enum | Options: `Linear`, `EaseOutCubic`, `EaseOutBack` (subtle macOS pop). |
| `deactivateEasing` | `EaseInOutCubic` | Enum | Smooth shrink back to normal. |
| `haloEnabled` | `false` | Bool | Optional subtle highlight ring around enlarged cursor (future Phase UI). |

### 5.2 Easing Functions

- **EaseOutCubic:** $f(t) = 1 - (1 - t)^3$
- **EaseInOutCubic:** $f(t) = \begin{cases} 4t^3 & t < 0.5 \\ 1 - \frac{(-2t + 2)^3}{2} & t \ge 0.5 \end{cases}$
- **EaseOutBack (optional):** $f(t) = 1 + c_3 (t - 1)^3 + c_1 (t - 1)^2$, where $c_1 = 1.70158,\; c_3 = c_1 + 1$.

### 5.3 Interruption & Continuous-Shake Behavior

- **Re-shake during `DEACTIVATING`:** Transition immediately to `ACTIVATING` starting from the *current interpolated scale* $s_{\text{cur}}$. Duration is scaled proportionally:
  $$D = D_{\text{act}} \cdot \frac{|s_{\text{target}} - s_{\text{cur}}|}{\max(s_{\text{target}} - 1.0,\; \epsilon)}$$
- **Continued shaking during `ACTIVE_LARGE`:** Reset the `holdTimeoutMs` deadline without visual stutter.
- **Cursor shape change while active:** If `GetCursorInfo` returns a different `HCURSOR` (e.g., arrow → I-beam), re-capture the texture lazily and keep the current scale and hotspot alignment.
- **Timer behavior:** When `NORMAL`, no animation timer runs at all (**zero wakeups**). During `ACTIVATING`, `ACTIVE_LARGE`, and `DEACTIVATING`, a high-resolution waitable timer (`CREATE_WAITABLE_TIMER_HIGH_RESOLUTION`) paced to the active monitor's refresh rate (clamped 30–360 Hz) drives frames.

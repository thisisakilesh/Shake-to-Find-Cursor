# Configuration & Atomic Persistence

## File Location

```text
%LOCALAPPDATA%\ShakeToFindCursor\config.json
```

Per-user, local, offline, writable without administrator privileges.

## Schema & Canonical Defaults

| Field | Default | Valid Range |
|---|---|---|
| `enabled` | `true` | bool |
| `launch_at_startup` | `false` | bool |
| `activation_threshold` | `0.72` | `0.10 – 1.00` (must be `> deactivation_threshold`) |
| `deactivation_threshold` | `0.40` | `0.00 – 0.99` |
| `cooldown_ms` | `350.0` | `50 – 5000` |
| `micro_bin_ms` | `4.0` | `1 – 20` |
| `ignore_while_mouse_button_down` | `true` | bool |
| `target_scale` | `3.2` | `1.5 – 8.0` |
| `appear_duration_ms` | `150.0` | `0 – 2000` |
| `hold_duration_ms` | `900.0` | `0 – 10000` |
| `disappear_duration_ms` | `200.0` | `0 – 2000` |
| `preferred_visibility_backend` | `"magnification"` | `"magnification"` or `"none"` |
| `allow_visibility_fallback` | `true` | bool |

## Parser & Atomic Save

- Zero external dependencies: strict self-contained flat-object JSON parser/serializer in `src/core/UserSettings.cpp`.
- Hard 64 KB size cap, rejects NaN/Infinity/malformed syntax, safely ignores unknown keys with warning logs, never crashes.
- **Atomic save:** writes `config.json.tmp`, calls `FlushFileBuffers`, then `MoveFileExW(..., MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)`. Existing valid config is preserved on failure.

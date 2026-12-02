# Rust migration plan: desktop_hub (Python)

1 package, 31 source files (3797 lines), 13 test files, 0 UI files, grouped into 8 units.

| Ready | Caution | Blocked | Keep in source language |
| ---: | ---: | ---: | ---: |
| 4 | 3 | 1 | 0 |

## Start here

Best first ports: safe to port (readiness) and worth porting (loops and string work, tests, size).

| # | Unit | Lines | Priority | Readiness | Tests | Bridge | Main risks |
| ---: | --- | ---: | ---: | ---: | ---: | --- | --- |
| 1 | `cli/` | 455 | 73 | 80 | 1 | PyO3 | String offsets and slicing (3); Hash iteration order (1); Dynamic typing (1) |
| 2 | `tools/` | 152 | 70 | 87 | 0 | PyO3 | String offsets and slicing (3); Dynamic typing (1); Number semantics (8) |
| 3 | `ui/widgets/` | 560 | 57 | 54 | 1 | PyO3 | String offsets and slicing (2); Hash iteration order (2); Dynamic typing (10) |

### `cli/`

455 lines in 4 files, wave 2, priority 73, readiness 80, bridge **PyO3**.

- Imports `config.py`, `core/`: port them first, or port them together.
- 1 test file imports it directly.
- String offsets and slicing x3: `cli/car.py:63`, `cli/car.py:100`, `cli/car.py:192`
- Hash iteration order x1: `cli/car.py:113`
- Dynamic typing x1: `cli/hub_cli.py:124`
- Exceptions x8: `cli/car.py:40`, `cli/car.py:143`, `cli/car.py:148`
- Number semantics x5: `cli/car.py:37`, `cli/car.py:63`, `cli/car.py:77`

### `tools/`

152 lines in 4 files, wave 0, priority 70, readiness 87, bridge **PyO3**.

- Leaf: imports no other unit.
- String offsets and slicing x3: `tools/stlink_live_monitor.py:26`, `tools/stlink_live_monitor.py:31`, `tools/stlink_live_monitor.py:37`
- Dynamic typing x1: `tools/watch_gpio.py:5`
- Number semantics x8: `tools/live_button_monitor.py:21`, `tools/watch_gpio.py:20`, `tools/watch_gpio.py:21`
- Exceptions x2: `tools/live_button_monitor.py:18`, `tools/stlink_live_monitor.py:21`

### `ui/widgets/`

560 lines in 6 files, wave 2, priority 57, readiness 54, bridge **PyO3**.

- 3 PyPI dependencies not in the crate table: check them by hand.
- Imports `config.py`, `core/`: port them first, or port them together.
- 1 test file imports it directly.
- String offsets and slicing x2: `ui/widgets/arena_view.py:136`, `ui/widgets/arena_view.py:204`
- Hash iteration order x2: `ui/widgets/virtual_controls.py:28`, `ui/widgets/virtual_controls.py:48`
- Dynamic typing x10: `ui/widgets/arena_view.py:69`, `ui/widgets/virtual_controls.py:30`, `ui/widgets/virtual_controls.py:35`
- Class inheritance x5: `ui/widgets/arena_view.py:38`, `ui/widgets/telemetry_plot.py:18`, `ui/widgets/tuning_panel.py:43`
- Number semantics x9: `ui/widgets/arena_view.py:39`, `ui/widgets/arena_view.py:43`, `ui/widgets/arena_view.py:208`

## Order by package

Packages come after the workspace packages they use. Inside a package, port by wave: a unit's imports are in earlier waves.

### 1. desktop_hub (`.`, portable, 13 test files)

| Wave | Unit | Status | Lines | Readiness | Bridge | Main risks |
| ---: | --- | --- | ---: | ---: | --- | --- |
| 0 | `config.py` | ready | 24 | 94 | PyO3 | - |
| 0 | `tools/` | ready | 152 | 87 | PyO3 | String offsets and slicing (3); Dynamic typing (1) |
| 1 | `core/` | caution | 1992 | 0 | PyO3 | String offsets and slicing (31); Regex features the `regex` crate lacks (3) |
| 2 | `cli/` | ready | 455 | 80 | PyO3 | String offsets and slicing (3); Hash iteration order (1) |
| 2 | `ui/widgets/` | ready | 560 | 54 | PyO3 | String offsets and slicing (2); Hash iteration order (2) |
| 2 | `server.py` | blocked | 345 | 49 | PyO3 | Regex features the `regex` crate lacks (2); Async and promises (24) |
| 3 | `ui/` | caution | 209 | 85 | PyO3 | Dynamic typing (3); Class inheritance (1) |
| 4 | `main.py` | caution | 60 | 97 | PyO3 | Exceptions (2) |

## PyPI dependencies

| Package | Units | Rust | Fit | Note |
| --- | ---: | --- | --- | --- |
| `fastapi` | 1 | - | none | Web framework: keep the app in Python. |
| `uvicorn` | 1 | axum | none | a server is an application rewrite, not a port |
| `pyqt6` | 3 | ? | unknown |  |
| `sim` | 2 | ? | unknown |  |
| `bleak` | 1 | ? | unknown |  |
| `pygame` | 1 | ? | unknown |  |
| `pyqtgraph` | 1 | ? | unknown |  |
| `matplotlib` | 1 | plotters | partial |  |
| `websockets` | 1 | tokio-tungstenite | good |  |

## Blocked

- `server.py`: `fastapi` has no Rust equivalent.

## Risk guide

- **String offsets and slicing** (High): Rust slices strings at UTF-8 byte offsets that fall on character boundaries. Convert offsets from the source's indexing units as needed and test with non-ASCII text.
- **Regex features the `regex` crate lacks** (High): Lookaround, backreferences and the `y` flag are not in the `regex` crate. Use `fancy-regex` for those patterns, or rewrite them, and test them on non-ASCII text: `\w`, `\b` and case-insensitive matching differ between engines even where a pattern compiles. JS `/i` without `u` never matches a non-ASCII letter to an ASCII one, Rust `(?i)` does (`ſ` matches `s`, the Kelvin sign `K` matches `k`): write `(?i-u)` or compare with `eq_ignore_ascii_case`.
- **Dynamic typing** (Medium): Values whose shape is checked at runtime need an explicit Rust enum or `serde_json::Value`.
- **Exceptions** (Low): Represent source exceptions with `Result`. Preserve the original exception type and message when errors cross the bridge.
- **Async and promises** (Medium): Promises become futures. Bridge with napi-rs `async fn` or `wasm-bindgen-futures`, or keep the async shell in JS and port the sync core.
- **Class inheritance** (Medium): Class hierarchies become traits plus composition; `instanceof` checks become enums.
- **Number semantics** (Low): JS numbers are f64; bitwise ops truncate to i32; parseInt is lenient. Pick Rust integer types deliberately. Printing differs: `${n}` gives `1e+21`, `1e-7` and `0` for -0 where Rust's `{}` does not, so use `js::number_to_string`. `Math.round` rounds halves up (-2.5 gives -2), Rust's `round` away from zero: use `js::math_round`. `toFixed` rounds exact halves up ((2.5).toFixed(0) is "3"), Rust's `{:.0}` to even.
- **Integer width and overflow** (Medium): Python ints never overflow; C, Go and Java ints wrap or are undefined on overflow. Pick i64, i128 or a bignum crate deliberately, and use wrapping_* where the source wraps.
- **Division and modulo** (Medium): Python `//` and `%` floor toward negative infinity (the remainder takes the sign of the divisor); Rust `/` and `%` truncate. `div_euclid` and `rem_euclid` equal the floor forms only for a positive divisor (`7.div_euclid(-2)` is -3, Python's `7 // -2` is -4): write `q = a / b; if a % b != 0 && (a < 0) != (b < 0) { q - 1 }` and `r = a % b; if r != 0 && (r < 0) != (b < 0) { r + b }`, and record negative divisors. C division by zero is undefined.
- **Hash iteration order** (High): Set and map iteration order comes from the source language's hash function. A port cannot reproduce it: sort before output, or make the order part of the contract.
- **Concurrency** (Medium): Threads, goroutines and locks need a design in Rust (channels, Send/Sync), not a line-by-line translation; keep concurrency in the caller where possible.
- **Clock and random numbers** (Low): Results that depend on the time or on random numbers differ on every run, so a plain recording cannot pin them down. Record with `record --pin-clock` (TS/JS with the napi bridge, Python): `Date.now()`, `new Date()` and `Math.random` (`time.time`, `datetime.now` and `random`) then return fixed values during record, diff and gate, and the port reads the same ones from `src/port/pinned.rs` (`now_ms()`, `random()`, a documented mulberry32). Or pass the time and the seed in as parameters.
- **State outside the arguments (globals, environment)** (Medium): A function that reads or changes a module, package or global variable, or reads the environment, does not depend on its arguments alone: a port owns a second copy of the variable (other code of the source module no longer sees its changes) and a recording holds this machine's value. `bridge` keeps such an export in the source language; port it together with the state, or pass the state in as a parameter.

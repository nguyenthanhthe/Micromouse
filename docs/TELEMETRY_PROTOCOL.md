# Ground-station link protocol (HM-10, USART1)

Firmware: `firmware/xe/bluetooth.c` (framing/parser, binary Hub protocol), `firmware/xe/may_trang_thai.c` (sentences, command table `k_bang_lenh`).
PC side: Desktop Hub (`desktop_hub/`), Android app (`android_hub/`), Rust CLI (`tools/mm_rs/`).

## Framing

9600 8N1, ASCII, one item per line (`\n`):

| Line | Meaning |
|---|---|
| `$<TAG>,<f1>,...*<CS>` | sentence. `CS` = XOR of every byte between `$` and `*`, two hex digits (NMEA style). |
| `# ...` | free text for humans (events, warnings). No checksum. |
| single byte | manual-drive key (`W A S D Q E Z C`, space, `1`–`9`, `X`, `M`) or `?` status. Unchanged from before. |

The robot drops any sentence with a bad checksum. Commands sent to the robot follow the same framing.
`$STOP` is the only exception: the robot obeys it even with a missing or wrong checksum, because stopping is always the safe way to read a garbled line.
A `$` line that isn't finished within 1 s is dropped, so a stray `$` can't block the drive keys.

Example: `SET,KP,0.05` → `$SET,KP,0.05*42`.

## Downlink sentences

### `$T` — state stream (default 50 Hz, `$TLM` 0–100)

`$T,t_ms,state,x_mm,y_mm,th_cdeg,tl_mms,tr_mms,vl_mms,vr_mms,s_mm,xte_mm,tof0,tof1,tof2,tof3,line_l,line_r,guard`

| Field | Unit | Notes |
|---|---|---|
| `t_ms` | ms | robot uptime (`HAL_GetTick`) |
| `state` | – | 0 ARMED, 1 START_DELAY, 2 RUN, 3 RECOVERY, 4 FINISHED, 5 MANUAL, 6 CALIBRATE |
| `x_mm y_mm th_cdeg` | mm, 0.01° | odometry pose, origin = where the run/mapping started |
| `tl_mms tr_mms` | mm/s | wheel speed **targets** (after `$SET` gains: compare with measured) |
| `vl_mms vr_mms` | mm/s | wheel speeds **measured** from the encoders (200 Hz loop, filtered) |
| `s_mm xte_mm` | mm | path progress and cross-track error (RUN only, else 0) |
| `tof0..3` | mm | Diag-L, Front-L, Front-R, Diag-R; `65535` = no target |
| `line_l line_r` | ADC | raw ITR1502 readings (white floor high) |
| `guard` | – | 0 CLEAR, 1 LINE_PENDING, 2 LINE_BRAKE, 3 LINE_BACKOFF, 4 LINE_PIVOT, 5 TOF_HALT, 6 TOF_BACKOFF, 7 TOF_GAVE_UP |

A frame is about 100 bytes. At 50 Hz that is about 45% of the link. At 100 Hz it is about 85%, so text events may be dropped (watch `tx_drop`).

### `$L` — loop health (1 Hz while telemetry is on)

`$L,t_ms,max_us,avg_us,over_budget,overruns,bus_pm,tof_hz,i2c_err,vbat_mv,tx_drop,tlm_hz`

- `max_us` / `avg_us`: execution time of the 1 kHz control tick (TIM10 ISR) over the last second, measured with the DWT cycle counter. The budget is `LOOP_BUDGET_US` = 350 µs.
- `over_budget` / `overruns`: ticks longer than the budget, and ticks still running when the next one was due. Both count since boot and should stay at 0.
- `bus_pm`: share of the last second the main loop spent inside I2C transfers, in per mille (412 = 41.2%).
- `tof_hz`: fresh ToF samples per second, all sensors together (about 4 × 50 = 200 at a 20 ms budget).
- `i2c_err`, `tx_drop`: I2C failures and UART bytes dropped on a full TX ring, both since boot.

### `$O` — obstacle hit (manual mapping)

`$O,sensor,x_mm,y_mm`: a ToF return under 60 cm, projected into the odometry frame.

### Replies

`$P,<NAME>,<value>` gives a parameter value. `$ACK,<CMD>[,info]` means success. `$NAK,<CMD>,<reason>` means rejection, where the reason is one of:
`CSUM` (bad or missing checksum), `STATE` (not allowed in this state), `LOCKED` (needs bench mode), `UNKNOWN`, `NAME`, `VALUE`, `RANGE`, `ARG`, `FLOOR` (line calibration rejected), `FORMAT` (empty or over-long line).

## Uplink commands

| Command | When | Effect / reply |
|---|---|---|
| `$PING` | always | `$ACK,PING,<t_ms>` |
| `$STOP` | always, no checksum needed | RUN/START_DELAY → RECOVERY (coast). MANUAL → stop wheels. `$ACK,STOP` |
| `$GET[,NAME]` | always | `$P` line(s) then `$ACK,GET,<n>` |
| `$TLM[,hz]` | always | set/read the `$T` rate, 0 = off. `$ACK,TLM,<hz>` |
| `$STAT` | always | `# state=...` line + `$L` + `$ACK,STAT` |
| `$MAN` | ARMED | enter manual mapping (Run 1), same as `M` |
| `$ARM` | not running | back to ARMED |
| `$SET,NAME,value` | not running, **bench** | `$P,NAME,<new>` + `$ACK,SET`, or `$NAK,SET,RANGE` |
| `$DEF` | not running, **bench** | every parameter back to its default in `firmware/xe/cau_hinh.h` |
| `$SAVE` | ARMED, **bench** | keep the current parameters in Flash (sector 6) across power-off |
| `$CAL,LINE` | ARMED, **bench** | commit the floor calibration now: `$ACK,CAL,LINE,<threshold>` |
| `$CAL,GYRO` | ARMED, **bench** | restart gyro-bias learning (keep the car still) |
| `$CAL,TOF,k,mm` | ARMED, **bench** | flat target square to ToF `k` at `mm` from its face: sets `TOF_BUk` |
| `$CAL,ODO,0` / `$CAL,ODO,N` | ARMED, **bench** | zero the wheel counts, push the car straight N cm, then set `ODO_K` |
| `$RUN` | ARMED, **bench** | start Run 2 as if START had been pressed (300 ms settle) |
| `$TEST,<part>` | ARMED (any idle state in bench mode) | hardware check: `$TEST,TOF`, `LINE`, `BTN`, `IMU` read sensors; `$TEST,MOTOR` drives raw PWM (stops 1.5 s after the last command) |
| `$REF` / `$REF,0` | not running | report / clear the Run-1 ToF reference (kept in Flash sector 7) |
| `$SCAN` / `$SCAN,0` / `$SCAN,1` | not running | ask / turn off / turn on the scan at the start |
| `$CUBE,x,y` / `$CUBE,0` / `$CUBE` | not running | random cube placed on the Hub map (arena cm) / clear / ask |
| `$REC,START` `STOP` `INFO` `CLEAR` `DUMP` | not running | teach-and-repeat backup: record, store, report, drop, stream the taught path |

"Not running" means any state except RUN and START_DELAY. **Bench** commands need `CHE_DO_BAN_THU 1` in `firmware/xe/cau_hinh.h`, and the robot prints a `# BENCH MODE` banner at boot when it is on.
Rule 8.2 allows Bluetooth only for map scanning and telemetry. **The competition build (`nap_xe.ps1 -Thi`) sets `CHE_DO_BAN_THU 0`.**

### Tunable parameters (`$GET` / `$SET`, `$SAVE` keeps them in Flash)

All 34 names with their defaults and ranges are the table `k_bang_tham_so` in `firmware/xe/dieu_khien_banh_xe.c`. The Hub dashboard shows the same list (`desktop_hub/core/params_meta.py`), checked by `desktop_hub/tests/test_params_meta.py`.

Values are written as plain decimals (`0.05`, `-1.5`, `28`). Exponents are rejected.

## Tools

```
cd desktop_hub; python server.py          # web Hub at http://localhost:8080 (BLE to the HM-10)
cd desktop_hub; python server.py --mock   # virtual car in the sim/ arena, no hardware
```

Host tests of the framing on both sides: `python firmware/xe/kiem_thu/chay_test.py test_link test_binlink` and `python -m pytest desktop_hub/tests/test_framing.py`.

# Ground-station link protocol (HM-10, USART1)

Firmware: `firmware/xe/bluetooth.c` (framing/parser), `firmware/xe/may_trang_thai.c` (sentences, commands).
PC side: `firmware/tools/mm_link.py`, used by every tool and by the `stm32` MCP server.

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
| `state` | – | 0 ARMED, 1 START_DELAY, 2 RUN, 3 RECOVERY, 4 FINISHED, 5 MANUAL |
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

- `max_us` / `trung_binh_us`: execution time of the 1 kHz control tick (TIM10 ISR) over the last second, measured with the DWT cycle counter. The budget is `VONG_LAP_NGAN_SACH_US` = 350 µs.
- `qua_ngan_sach` / `overruns`: ticks longer than the budget, and ticks still running when the next one was due. Both count since boot and should stay at 0.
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
| `$DEF` | not running, **bench** | every parameter back to `cau_hinh.h` |
| `$CAL,LINE` | ARMED, **bench** | commit the floor calibration now: `$ACK,CAL,LINE,<threshold>` |
| `$CAL,GYRO` | ARMED, **bench** | restart gyro-bias learning (keep the car still) |
| `$RUN` | ARMED, **bench** | start Run 2 as if START had been pressed (300 ms settle) |

"Not running" means any state except RUN and START_DELAY. **Bench** commands need `CHE_DO_BAN_THU 1` in `cau_hinh.h`, and the robot prints a `# BENCH MODE` banner at boot when it is on.
Rule 8.2 allows Bluetooth only for map scanning and telemetry. **Set `CHE_DO_BAN_THU 0` for competition.**

### Tunable parameters (`$GET` / `$SET`, RAM only: a reset restores the defaults)

| Name | Default from | Range |
|---|---|---|
| `KV` `KS` `KP` `KI` | `PID_KV_V_MOI_CMS` `PID_KS_V` `PID_KP_V_MOI_CMS` `PID_KI_V_MOI_CM` | 0–0.5, 0–3, 0–1, 0–10 |
| `SLEW` | `DONG_CO_TOC_DO_DOI_XUNG_MAX` | 0.01–2 |
| `CRUISE` `ACCEL` `DECEL` | `TOC_DO_CHAY_CMS` `GIA_TOC_TANG_CMS2` `GIA_TOC_GIAM_CMS2` | 0–80, 1–500, 1–500 |
| `LA_MIN` `LA_MAX` `LA_KV` | `NHIN_TRUOC_TOI_THIEU_CM` `NHIN_TRUOC_TOI_DA_CM` `NHIN_TRUOC_KV_S` | 2–30, 2–30, 0–2 |
| `OMEGA_MAX` | `OMEGA_TOI_DA_RADS` | 0.1–10 |
| `MAN_V` `MAN_W` | `LAI_TAY_TOC_DO_CMS` `LAI_TAY_QUAY_RADS` | 0–80, 0–10 |

Values are written as plain decimals (`0.05`, `-1.5`, `28`). Exponents are rejected.

## Tools

```
python -X utf8 firmware/tools/live_telemetry.py --port COM5          # log + console + type commands
python -X utf8 firmware/tools/link_selftest.py --port COM5           # automated link / loop-budget check
python -X utf8 firmware/tools/link_selftest.py --offline             # protocol check, no robot
```

The `stm32` MCP server adds `link_command` (framed command, waits for `$ACK`/`$NAK`) and `link_snapshot` (latest decoded `$T` + `$L`, events, obstacles), next to the raw `serial_read`/`serial_write`.

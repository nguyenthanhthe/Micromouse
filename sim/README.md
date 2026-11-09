# sim/ — Map solver & simulator (luật 12/10/2026)

Mô phỏng sân chữ U 180 × 120 cm theo [`../docs/Luat thi Nhung.pdf`](../docs/Luat%20thi%20Nhung.pdf):
**17 vật tĩnh** đúng toạ độ sơ đồ chính thức, **1 vật ngẫu nhiên** bốc 1 trong 4 vị trí,
chấm điểm theo **vạch chia phần** (ô thẳng 6 phần, ô góc 3 phần). Xe là mô hình vi sai với
giới hạn động cơ **N20 6 V 1:30 (500 rpm)**, vị trí trục bánh và cảm biến lấy từ PCB thật.

## Chạy

```bash
python -m sim.main            # golden path + 4 lượt bốc thăm + quét tốc độ + Monte-Carlo (~1 phút)
python -m sim.main --quick    # chỉ golden path + 4 lượt bốc thăm (~4 s)
python -m sim.main --scan     # thêm: thử vật ngẫu nhiên ở mọi điểm lưới 5 cm của ô 4-5
python -m sim.arena           # self-check hình học + vạch chia phần
python -m sim.params          # in thông số phần cứng suy ra từ bảng N20 (KV, KS, xung/cm)
```

Tuỳ chọn: `--speed` (cm/s, mặc định 28), `--mc` (số lượt Monte-Carlo), `--layout`, `--out`, `--seed`.

Kết quả ở `sim/out/`: `golden_path.png`, `run2_case1..4.png`, `scan_random.png`,
`summary.json`, và `golden_path.json` (waypoint cách nhau 1 cm, đơn vị cm).

## Việc phải làm trước khi tin kết quả

| Việc | Ở đâu |
|---|---|
| Đo **4 vị trí bốc thăm** trên sàn (PDF không cho toạ độ) | `layouts/official_2026-10-12.json` → `random_candidates`, đặt `random_candidates_measured: true` |
| Quay tay bánh xe 10 vòng, đếm phải ra **8400 xung** (bảng N20: 6 V / 500 rpm = hộp số 1:30) | `params.py` → `GEAR_RATIO` |
| Đo bề rộng băng dính, bi đỡ, phần HM-10 thò ra sau, cửa sổ VL53L0X so với hàng chân | `params.py` → các dòng `# MEASURE:` |
| Xác nhận vạch chia ô góc (giả định chia đều: 2 tia 30° và 60° từ góc trong chữ U) | `arena.py` → `progress()` |

Đã lấy từ PCB (không còn là giả định): trục bánh ở x = 130,7 mm trên board (giữa hai khoét bánh
và giữa 4 lỗ bắt giá N20), pose 4 ToF = tâm và góc hàng chân J3–J6, 2 ITR1502SR40A = tâm pad SENS1/SENS2.

## Module

| File | Vai trò |
|---|---|
| `params.py` | Luật + phần cứng thật: thân xe, bảng thông số N20, pose 4 ToF và 2 ITR1502 trên PCB |
| `arena.py` | Hình học làn chữ U, băng dính, `progress()` = toạ độ "phần" dọc đường đua, `Layout` |
| `grid.py` | Occupancy grid, nở khối theo bán kính **tròn**, lề riêng cho băng dính |
| `planner.py` | Floodfill (Dijkstra) đa đích, string-pull, bo góc, `plan_max_clearance()` |
| `robot.py` | Động học vi sai, bão hoà động cơ, Pure Pursuit; tách pose **thật** và pose **ước lượng** |
| `sensors.py` | ToF hình nón (chỉ thấy khối xốp — băng dính không phải tường), ITR1502 |
| `rules.py` | Trọng tài: chấm điểm đúng Điều 3–5 |
| `solver.py` | Vòng lặp lượt 2: bỏ phiếu ToF tìm vật ngẫu nhiên, floodfill lại, line guard, Monte-Carlo |
| `plot.py` / `main.py` | Vẽ và CLI |
| `env.py`, `rl_baseline.py`, `rl_train.py` | Môi trường RL (đã chuyển sang map + cách chấm mới, quan sát 15 chiều) |

## Cách giải map

1. **Golden path** — map tĩnh đã công bố nên tính trước được. Chọn bán kính né khối lớn nhất
   mà đường không dài quá 10 % so với đường ngắn nhất; điểm đặt xe trên vạch xuất phát cũng
   được tối ưu.
2. **Lượt 2** — chạy golden path; mỗi mẫu ToF được so với 4 giả thuyết vị trí: khớp ⇒ *hit*,
   nhìn xuyên qua ⇒ *miss*. Đủ 6 hit thì chốt và floodfill lại nếu khối chắn đường; đủ 6 miss
   thì loại. Gặp vị trí chưa phân biệt được ngay trước mũi thì bò chậm rồi dừng chờ.
3. **Chiến lược `robust`** — thử lập đường né cả 4 vị trí cùng lúc; nếu có thì không cần ToF.

Firmware chỉ nạp **golden path** (bước 1) qua `firmware/tools/gen_golden_path.py`, đã tịnh tiến về
hệ toạ độ xuất phát: (0,0) = tâm trục bánh lúc bấm START. Bước 2 (floodfill lại trên xe) chưa có
trong firmware — gặp vật ngẫu nhiên xe dừng bằng ToF chứ chưa tự vòng qua.

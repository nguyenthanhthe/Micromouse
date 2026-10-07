# sim/ — Simulator sa bàn & path planning (UET Micromouse)

Mô phỏng sa bàn **chữ U 180 × 120 cm** (biên băng dính đen, khối giữa "cấm đi tắt"),
vật cản xốp 10×10 cm, robot vi sai bám quỹ đạo bằng Pure Pursuit. Dùng để tính
**Golden Path** và thử thuật toán né vật cản trước khi nạp xuống STM32.

Kế hoạch đầy đủ: [`../docs/PATH_PLANNING_PLAN.md`](../docs/PATH_PLANNING_PLAN.md)

## Chạy

```bash
python -m sim.arena                                  # self-check hình học
python -m sim.main                                   # chạy 3 kịch bản, xuất sim/out/*.png
python -m sim.main --method astar --robot-radius 5   # tùy chọn
```

Tham số: `--layout`, `--out`, `--res` (cm/ô, mặc định 2), `--robot-radius`
(mặc định 6), `--method {floodfill,astar}`, `--seed`.

## Module

| File | Vai trò |
|---|---|
| `arena.py` | Hình học sa bàn, vùng cấm, vạch băng dính, nạp/lưu layout JSON |
| `grid.py` | Occupancy grid + inflation theo bán kính robot |
| `planner.py` | floodfill (Dijkstra), A*, string-pull, Chaikin, độ dài |
| `robot.py` | Động học vi sai + Pure Pursuit |
| `sensors.py` | 4 ToF chevron + line sensor dò vạch |
| `params.py` | **Thông số phần cứng thật** (PCB, động cơ/encoder, cảm biến, nguồn) |
| `env.py` | **Môi trường RL (gymnasium)**: quan sát 18 chiều, hàm thưởng theo luật, 3 stage |
| `rl_baseline.py` | Baseline cổ điển (planner + Pure Pursuit) làm mốc so sánh |
| `rl_train.py` | Huấn luyện PPO (Stable-Baselines3) |
| `plot.py` | Vẽ sa bàn / lưới / quỹ đạo |
| `main.py` | 3 kịch bản: run1 (golden path), run2-offline, run2-online |

## Reinforcement Learning

```bash
python -m sim.params          # in thông số phần cứng
python -m sim.env             # smoke test 3 stage
python -m sim.rl_baseline     # baseline cổ điển (mốc: 85.9 / 140.7 / 191.4)
python -m sim.rl_train --stage 0 --steps 200000   # PPO, log ở sim/rl_out/
```

Thiết kế hàm thưởng + chiến lược RL: [`../docs/ML_REWARD_DESIGN.md`](../docs/ML_REWARD_DESIGN.md).
Đây là **thí nghiệm offline** — không đụng board/firmware.

## Layout

`layouts/demo.json` là **vị trí minh hoạ**, không phải layout thi thật. Khi có bản
layout chính thức, chỉ sửa JSON — simulator tính lại toàn bộ.

**Quy tắc thiết kế layout:** khối xốp phải chừa khe **≥ 20 cm** hai bên (xe rộng
10 cm + dự phòng). Khối đặt sát tường sẽ bịt kín hành lang và planner sẽ báo
"start and goal are not connected".

## Yêu cầu

`numpy`, `matplotlib` (đã có sẵn trong môi trường dự án).

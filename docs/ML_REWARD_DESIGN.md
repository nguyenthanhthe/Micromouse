# THIẾT KẾ HỌC TĂNG CƯỜNG (RL) & HÀM THƯỞNG — UET MICROMOUSE

> Đi kèm: [`PATH_PLANNING_PLAN.md`](PATH_PLANNING_PLAN.md) (mô hình sa bàn + luật),
> [`LINE_SENSOR_INTEGRATION.md`](LINE_SENSOR_INTEGRATION.md) (cảm biến dò vạch).
> Mã nguồn: [`sim/env.py`](../sim/env.py), [`sim/params.py`](../sim/params.py),
> [`sim/rl_baseline.py`](../sim/rl_baseline.py), [`sim/rl_train.py`](../sim/rl_train.py).

---

## 0. TRẢ LỜI NGẮN

1. **OUT1/OUT5 là gì?** Là **hai chân tín hiệu ngoài cùng** của module dò line 5 kênh
   (xem §6). Module có 5 mắt, đánh số OUT1…OUT5; OUT1 = mắt **trái nhất**, OUT5 =
   mắt **phải nhất**. Vì J9 chỉ cho 2 GPIO, ta đấu đúng 2 mắt ngoài này.
2. **Hướng ML là hợp lý, nhưng có điều kiện.** RL **không thay** được
   planner + line sensor; nó là **tầng tinh chỉnh** điều khiển (và có thể thay
   Pure Pursuit). Bắt buộc có **baseline cổ điển** để (a) so sánh, (b) làm lưới an
   toàn. Xem §2.
3. **Hàm thưởng đã viết xong và chạy được**, chép thẳng từ bảng điểm luật (§3).
4. **3 stage như bạn đề xuất là đúng và đã hiện thực** (§4): `empty → sparse → full`.
5. **Baseline cổ điển cho điểm 85.9 / 140.7 / 191.4** ở 3 stage — mốc để policy học
   phải vượt (§5).

---

## 1. ĐỐI TƯỢNG MÔI TRƯỜNG (import thông số thật)

`sim/params.py` gom mọi hằng số vật lý, **mỗi giá trị có nguồn** trong repo:

| Nhóm | Giá trị | Nguồn |
|---|---|---|
| Sa bàn | 180 × 120 cm, vật cản 10×10×10 cm, vùng cấm (60,0)-(120,60) | Luật 04/10/2026 |
| PCB | 90.0 × 81.5 mm (Edge.Cuts) | `PLAN.md` |
| Thân xe | giới hạn 15 × 10 cm, khối lượng **120 g** | Luật / `COMPONENT_PLACEMENT…` |
| Bánh | R = 1.6 cm (Ø32 mm), cơ sở bánh L = 7.2 cm | `PLAN`/COG doc |
| Động cơ | N20 + encoder từ, driver DRV8833 (1.2 A/kênh, đỉnh 1.5 A) | `BOM.md` |
| PWM | TIM2 CH1–4 @ 20 kHz | `GPIO_MAP.md` |
| Encoder | **cần đo** `counts_per_wheel_rev`; mặc định 28×50 = 1400 (≈139 counts/cm) | `params.py` `MEASURE` |
| Nguồn | LiPo 2S 6.0–8.4 V; +5V0 = 5.0 V; +3V3 = 3.3 V | `POWER.md` |
| Cảm biến | 4× VL53L0X (I2C1 @400 kHz, địa chỉ 0x30–0x33, fan ±15°/±45°), MPU6050 (INT→PC13) | `GPIO_MAP.md` |
| Dò vạch | 5 kênh TCRT5000+LM393, bước mắt ≈ 22 mm, offsets ±4.4 cm | `LINE_SENSOR_INTEGRATION.md` |
| Giới hạn điều khiển | v ≤ 45 cm/s, ω ≤ 4 rad/s, a ≤ 150 cm/s² | `PATH_PLANNING_PLAN.md` |

> ⚠️ **Hai chỗ phải đo trước khi tin sim:** (1) `counts_per_wheel_rev` của N20
> (quay tay 1 vòng bánh, đọc TIM3/TIM4); (2) `v_max/a_max` thực tế (thử trên sa bàn).
> Hiện là giá trị thiết kế, chưa đo.

---

## 2. RL CÓ THAY ĐƯỢC PLANNER + DÒ VẠCH KHÔNG?

**Không.** Ba lý do, và cách đặt RL cho đúng chỗ:

| Thành phần | Nên làm bằng | Vì sao |
|---|---|---|
| Định vị (biết đang ở đâu) | **Encoder + IMU (dead reckoning)** | RL không tạo ra thông tin; đây là bài toán tích phân |
| An toàn biên (không ra ngoài) | **Line sensor + luật cứng** | Ra khỏi map = **0 điểm**; không được để policy "học dần" điều này |
| Đường đi tổng thể | **Planner cổ điển** (floodfill/A*) hoặc policy | Đường U gần như cố định; planner giải xong trong 1 lần |
| **Điều khiển bám đường + né vật cản động** | **RL (PPO) — đây là chỗ RL toả sáng** | Phản xạ liên tục, né khối ngẫu nhiên, tối ưu tốc độ/thời gian |

**Kiến trúc đề xuất (RL làm tầng điều khiển, có giám sát):**

```
   ┌──────────────┐   ┌────────────────────┐   ┌──────────────────┐
   │ Planner      │──▶│ Policy RL (PPO)     │──▶│ Motor PWM        │
   │ (floodfill)  │   │ obs 18 → action(v,w)│   │ (TIM2)           │
   └──────────────┘   └─────────┬──────────┘   └──────────────────┘
                                │
              ┌─────────────────┴───────────────────┐
              │ LƯỚI AN TOÀN (ngoài policy):         │
              │  • line sensor chớm vạch → phanh/bẻ  │
              │  • vào vùng cấm → cấm cứng           │
              │  • hết khe → dừng an toàn            │
              └─────────────────────────────────────┘
```

Nói cách khác: **policy đề xuất, luật cứng quyết định**. Đây cũng là cách duy nhất
để đưa RL ra thi đấu an toàn.

**Ba mức dùng RL, tăng dần tham vọng:**
1. **Tinh chỉnh tham số** (an toàn nhất): RL chỉ tune `lookahead`, `v_max` theo góc
   cua. Không cần triển khai mạng nơ-ron trên xe.
2. **Policy thay Pure Pursuit**: mạng nhỏ (~vài nghìn tham số) chạy trên STM32, ăn
   obs 18 chiều → (v, ω). Khả thi với F401 (84 MHz, FPU).
3. **End-to-end từ cảm biến thô**: bỏ planner, policy tự lái từ ToF + line. Rủi ro
   cao, khó đảm bảo an toàn — **không khuyến nghị cho cuộc thi này**.

---

## 3. HÀM THƯỞNG — CHÉP TỪ LUẬT

`sim/env.py::RewardWeights` giữ **đúng** hệ số luật, tách khỏi phần shaping:

| Sự kiện | Thưởng | Ghi chú |
|---|---:|---|
| Vượt 1 vật tĩnh | **+10** | Cần **cả xe** qua vạch vượt (đuôi qua mép xa) |
| Vượt 1 vật ngẫu nhiên | **+15** | Vật còn đúng dấu mới tính |
| Về đích | **+40** | Cả thân qua vạch đích |
| Tốc độ | **(240 − t)/6** | t = giây; t≥240 → 0 |
| Chạy sạch | **+10** | 0 lỗi vạch, 0 lần chỉnh xe |
| 1 bánh ra hẳn ngoài vạch | **−5** | Chỉ khi **hẳn** ra ngoài |
| Xô/lệch vật cản | **−5** | Mất luôn điểm vật đó |
| Chỉnh xe (nhấc/đặt lại) | **−10** | |
| Ra khỏi map / đi vào vùng cấm | **−50 (terminal)** | Luật: "không công nhận kết quả" |

**Phần shaping (không thuộc luật, để policy có gradient trước khi về đích):**

| Thành phần | Hệ số | Vì sao hợp lệ |
|---|---:|---|
| Potential-based `Φ = −d_goal/diag`, `r = γΦ' − Φ` | ×5 | **Ng et al. 1999**: không đổi policy tối ưu |
| Phạt mỗi bước | −0.02 | Nudge chạy nhanh (tốc độ đã có thưởng, đây chỉ giúp sớm) |
| Phạt đổi lệnh (jerk) | −0.01 | Mượt, đỡ trượt bánh → giữ odometry |
| Chạm khối không xô | −1.0 | Giữ "chạm nhẹ vẫn tính điểm" nhưng không khuyến khích |
| Vào vùng cấm | −20 | (đã terminal −50 nếu coi là ra map) |

> **Điểm mấu chốt kỹ thuật:** thưởng "vượt vật cản" phải dùng **toạ độ tiến dọc hành
> lang** (`_centerline_s`), không phải toạ độ thô. Nếu dùng toạ độ thô, xe chạy ở
> **dải trên** (y≈90) sẽ tính là "đã vượt" mọi khối nằm dưới nhánh — sai hoàn toàn.
> Đây là bug đã gặp và sửa trong quá trình dựng env.

---

## 4. 3 STAGE (đúng như bạn đề xuất)

`sim/env.py::CURRICULUM`:

| Stage | Tên | Vật tĩnh | Ngẫu nhiên | Mục tiêu học |
|:-:|---|---:|---:|---|
| 0 | `empty` | 0 | 0 | Động học + hình chữ U + về đích |
| 1 | `sparse` | 4 | 1 | Phát hiện & né vật cản |
| 2 | `full` | 8 | 2 | **Đúng luật thi** |

Stage 2 giữ nguyên bốc thăm **Hộp A/B, 6 vị trí/hộp** (xem `PATH_PLANNING_PLAN.md` §5.4),
nên policy học được phân bố đúng như thi thật.

**Cách dùng:** huấn luyện tuần tự 0 → 1 → 2, **nạp tiếp trọng số** (không train lại
từ đầu). Có thể tăng độ khó ngẫu nhiên (randomize vị trí xuất phát, thêm nhiễu cảm
biến) khi chuyển stage.

---

## 5. BASELINE CỔ ĐIỂN — MỐC ĐỂ SO SÁNH

`sim/rl_baseline.py` = planner floodfill + Pure Pursuit, chạy qua chính env:

```
python -m sim.rl_baseline
```

Kết quả (5 episode/stage, layout minh hoạ):

| Stage | Return | Thời gian | Số vật vượt |
|---|---:|---:|---:|
| 0 `empty` | **85.9** | 5.70 s | 0 |
| 1 `sparse` | **140.7** | 5.81 s | 5.0 |
| 2 `full` | **191.4** | 6.04 s | 9.8 |

> Stage 2 ≈ 191 **sát ví dụ 187 trong luật** (nhóm "chậm mà chắc") → thang điểm
> reward khớp thực tế, không bị lệch.

**Đây là mốc:** policy RL chỉ có giá trị nếu **vượt 191** ở stage 2 (nhanh hơn và/hoặc
sạch hơn). Nếu không vượt, giữ baseline cổ điển — đó là kết luận hợp lệ.

---

## 6. OUT1 / OUT5 — CHÂN TÍN HIỆU MODULE DÒ LINE

Module 5 kênh (ảnh: 95 × 20 mm, 5 mắt) có 7 chân: **OUT1…OUT5, 5V, GND**.

```
   ┌──────────────────────────────────────────────────────┐
   │  ●     ●       ●       ●     ●                        │  ← 5 mắt TCRT5000
   │ OUT1  OUT2   OUT3    OUT4  OUT5                       │     bước ≈ 22 mm
   │  │     │      │       │     │                         │
   │  └─ trái nhất   giữa   phải nhất ─┘                   │
   │        [OUT1 OUT2 OUT3 OUT4 OUT5 5V GND]              │  ← header 7 chân
   └──────────────────────────────────────────────────────┘
     95 mm, hai mắt ngoài cách nhau ≈ 88 mm (tâm-tâm)
```

- **OUT1** = mắt **ngoài cùng bên TRÁI** → cảnh báo mép trái.
- **OUT5** = mắt **ngoài cùng bên PHẢI** → cảnh báo mép phải.
- Vì **J9 chỉ cho PC14 + PC15** → chỉ đấu **OUT1 + OUT5** (2 mắt ngoài). OUT2/3/4 để trống.
- Muốn dùng đủ 5 kênh → bắt buộc **PCF8574 qua I2C** (xem `LINE_SENSOR_INTEGRATION.md` §5).

**Lợi thế cơ khí:** hai mắt ngoài cách nhau ≈ 88 mm ≈ **bề rộng thân xe (100 mm)** →
khi mắt ngoài thấy vạch thì bánh đã gần vạch, báo **sớm**, còn kịp bẻ. Đây là lý do
module 5 kênh hợp lý hơn 3 kênh (dàn hẹp hơn → báo trễ hơn).

---

## 7. CÁCH CHẠY

```bash
# môi trường RL (không cần GPU, không đụng board)
python -m sim.params          # in thông số phần cứng
python -m sim.env             # smoke test 3 stage
python -m sim.rl_baseline     # baseline cổ điển (mốc so sánh)

# huấn luyện (Stable-Baselines3 PPO)
python -m sim.rl_train --stage 0 --steps 200000
python -m sim.rl_train --stage 1 --steps 300000
python -m sim.rl_train --stage 2 --steps 1000000
# log TensorBoard: sim/rl_out/tb ; checkpoint: sim/rl_out/*.zip
```

> **Đây là thí nghiệm offline.** Không sửa board, không sửa firmware. Chỉ khi policy
> chứng minh vượt baseline mới bàn tới việc triển khai (distill lên STM32).

---

## 8. RỦI RO & GIỚI HẠN

| Rủi ro | Giảm thiểu |
|---|---|
| **Sim-to-real gap**: mô hình bánh/sa bàn lý tưởng | Thêm nhiễu encoder/IMU, trễ ToF, trượt bánh; hiệu chỉnh `counts_per_cm` bằng đo thật |
| Policy học "lách luật" (exploit reward) | Giữ luật cứng ngoài policy; kiểm tra trace trước khi tin |
| **An toàn**: policy đi ra ngoài map | Line sensor là lưới cứng, không phụ thuộc policy |
| Mạng quá lớn cho STM32F401 | Giới hạn ~vài nghìn tham số, INT8; hoặc chỉ dùng RL để tune |
| Vật cản ngẫu nhiên chưa có layout thật | Toạ độ ở `demo.json` là minh hoạ; khi có bản thật chỉ sửa JSON |
| Overfit layout minh hoạ | Randomize vị trí khối + vị trí xuất phát mỗi episode |

---

## 9. VIỆC CẦN LÀM

- [ ] **Đo `counts_per_wheel_rev`** thật của N20 → cập nhật `params.py`.
- [ ] **Đo `v_max`, `a_max`, `ω_max`** thực tế → cập nhật `params.py`.
- [ ] Thêm **mô hình nhiễu** (encoder drift, trễ ToF, trượt bánh) vào `env.py`.
- [ ] Huấn luyện PPO tuần tự 0→1→2; so với baseline 191.
- [ ] Nếu thắng baseline: **distill policy** sang mạng nhỏ cho STM32.
- [ ] Cập nhật layout thật khi thầy chốt toạ độ 8 khối tĩnh + 6+6 vị trí ngẫu nhiên.

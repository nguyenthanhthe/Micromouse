# KẾ HOẠCH TRIỂN KHAI SƠ ĐỒ NGUYÊN LÝ KICAD 10 (MICROMOUSE STM32F401RCT6)

> Tài liệu kỹ thuật: `D:\Project\Mircomouse\docs\SCHEMATIC_PLAN.md`  
> Vi điều khiển: STM32F401RCT6 Type-C Development Kit (Black Pill form factor, Socket 2×20)  
> Ngày lập: 2026-09-30  
> Quy chuẩn áp dụng: `micromouse-kicad-hardware` Skill

---

## 1. MỤC TIÊU VÀ ĐẶC TẢ THIẾT KẾ

Thiết kế hoàn chỉnh sơ đồ nguyên lý (Schematic) trên KiCad 10 cho bo mạch mang (Carrier Board) của robot Micromouse:
1. **Nguồn điện:**
   * Pin LiPo 2S ($6.0\text{V} - 8.4\text{V}$) kết nối qua pad hàn SMD `J11` và công tắc trượt SPDT `SW1`.
   * Module Buck Mini 5V Type-C `J12` (pad SMD $16.5 \times 8.4\text{ mm}$) hạ áp xuống `+5V0` 3A.
   * LDO AMS1117-3.3 onboard trên kit MCU hạ từ `+5V0` xuống `+3V3`.
   * Cầu phân áp đo dung lượng pin: $R_1 = 100\text{k}\Omega, R_2 = 33\text{k}\Omega, C_{14} = 100\text{nF} \rightarrow \text{PA4}$ (`ADC1_IN4`), điện áp cực đại $2.084\text{V} < 3.3\text{V}$.
2. **Khối công suất & Động cơ:**
   * Module DRV8833 `J2` cắm socket 2×6 (hàng cách 15.24mm).
   * 4 chân điều khiển PWM: `PA0..PA3` (trên cùng phần cứng `TIM2_CH1..4` độc lập).
   * Chân `EEP/nSLEEP` có điện trở đệm $R_3 = 2.2\text{k}\Omega$ bảo vệ chống xung áp từ $VM$.
   * Chân `FLT/nFAULT` có điện trở kéo lên $R_4 = 10\text{k}\Omega$ lên $+3.3\text{V}$ vào `PB2`.
   * 2 Động cơ N20 kèm Encoder cắm qua 2 header 1×6 `J7`, `J8`:
     * Encoder Motor Trái: `PA6` (`TIM3_CH1`), `PA7` (`TIM3_CH2`).
     * Encoder Motor Phải: `PB6` (`TIM4_CH1`), `PB7` (`TIM4_CH2`).
3. **Cụm 4 Cảm biến khoảng cách Laser ToF (VL53L0X):**
   * 4 Header 1×6 `J3`, `J4`, `J5`, `J6` (Thứ tự chân: `1=VCC(3V3), 2=GND, 3=SCL, 4=SDA, 5=XSHUT, 6=GPIO/NC`).
   * Dùng chung bus phần cứng `I2C1`: `PB8` (`SCL`) và `PB9` (`SDA`) với trở kéo $R_5, R_6 = 4.7\text{k}\Omega$.
   * 4 đường chọn địa chỉ độc lập: `PB12` (`XSHUT_1`), `PB13` (`XSHUT_2`), `PB14` (`XSHUT_3`), `PB15` (`XSHUT_4`) kèm trở kéo $10\text{k}\Omega$ ($R_{13}..R_{16}$).
4. **Giao diện & Cấu hình:**
   * 4 LED SMD 0805:
     * `LED1` (Xanh lá - Nguồn): Anode nối `+3V3`, Cathode nối qua $R_7 = 470\Omega$ xuống GND.
     * `LED2` (Trắng - Status 1): Anode nối `+5V0` qua $R_{17} = 390\Omega$, Cathode nối `PB0` (`TIM3_CH3`).
     * `LED3` (Trắng - Status 2): Anode nối `+5V0` qua $R_{18} = 390\Omega$, Cathode nối `PB1` (`TIM3_CH4`).
     * `LED4` (Trắng - Status 3): Anode nối `+5V0` qua $R_{19} = 390\Omega$, Cathode nối `PB10`.
   * 2 Nút nhấn SMD:
     * `SW3` (`BTN_MODE`): Nối `PB5`, trở kéo $R_8 = 10\text{k}\Omega$, tụ lọc chống rung $C_{12} = 100\text{nF}$.
     * `SW4` (`BTN_START`): Nối `PA15`, trở kéo $R_9 = 10\text{k}\Omega$, tụ lọc chống rung $C_{13} = 100\text{nF}$.
   * DIP Switch 3 vị trí `SW2`:
     * Cần 1: Chân 1 nối `PA8` (kéo trở $R_{10} = 10\text{k}\Omega$ lên 3.3V), chân 6 nối GND.
     * Cần 2: Chân 2 nối `PB3` (kéo trở $R_{11} = 10\text{k}\Omega$ lên 3.3V), chân 5 nối GND.
     * Cần 3: Chân 3 nối `PB4` (kéo trở $R_{12} = 10\text{k}\Omega$ lên 3.3V), chân 4 nối GND.
   * **Header J9 (4 Jumper đực cấu hình/đo kiểm):**
     * Pin 1: `+3V3`
     * Pin 2: `PC14` (nối chân 5 Socket MCU)
     * Pin 3: `PC15` (nối chân 7 Socket MCU)
     * Pin 4: `GND`
   * Header Debug `J10` (2×3 Pin):
     * Pin 1: `+3V3`, Pin 2: `GND`
     * Pin 3: `PA9` (`USART1_TX`), Pin 4: `PA10` (`USART1_RX`)
     * Pin 5: `PB8` (`I2C1_SCL`), Pin 6: `PB9` (`I2C1_SDA`)

---

## 2. KIẾN TRÚC PHÂN TẦNG SCHEMATIC (5 HIERARCHICAL SHEETS)

```
Mircomouse.kicad_sch (Trang tổng)
  ├── 01_Power.kicad_sch          (Nguồn Pin, Công tắc, Buck 5V, Phân áp đo pin)
  ├── 02_MCU_Socket.kicad_sch     (Socket 2×20 cho Kit STM32F401RCT6, Tụ bypass)
  ├── 03_Motor_Drive.kicad_sch    (Socket DRV8833, 2x N20 Motor/Encoder headers)
  ├── 04_Sensors_ToF.kicad_sch    (4x VL53L0X headers, bus I2C1, XSHUT logic)
  └── 05_User_Interface.kicad_sch (4 LED, 2 Nút nhấn RC, DIP-3, Header J9, Header J10)
```

---

## 3. DANH SÁCH LINH KIỆN & FOOTPRINT BINDING

Tất cả linh kiện đã được liên kết trực tiếp vào thư viện cục bộ:
* **Kit MCU:** `Mircomouse:STM32F401RCT6_Kit` $\rightarrow$ `Socket_2x20_P2.54mm_Mircomouse`
* **Driver:** `Mircomouse:DRV8833_Module` $\rightarrow$ `Socket_2x06_P2.54mm_Mircomouse`
* **Cảm biến:** `Mircomouse:VL53L0X_ToF_Module` $\rightarrow$ `PinHeader_1x06_P2.54mm_Mircomouse`
* **Động cơ:** `Mircomouse:N20_Motor_Encoder` $\rightarrow$ `PinHeader_1x06_P2.54mm_Mircomouse`
* **Nguồn Buck:** `Mircomouse:Buck_Module_17.5x12mm` $\rightarrow$ `Buck_Module_17.5x12mm_Mircomouse`
* **Pin LiPo:** `Mircomouse:LiPo_Conn_2P` $\rightarrow$ `Connector_J11_LiPo_2pad_Mircomouse`
* **Công tắc gạt:** `Mircomouse:SW_SPDT_Slide` $\rightarrow$ `SW_SPDT_Slide_Mircomouse`
* **DIP Switch:** `Mircomouse:DIP_Switch_x03` $\rightarrow$ `SW_DIP_x03_Mircomouse`
* **Nút bấm:** `Mircomouse:SW_Push_SMD` $\rightarrow$ `SW_Push_SMD_Mircomouse`
* **Header J9:** `Mircomouse:PinHeader_1x04` $\rightarrow$ `PinHeader_1x04_P2.54mm_Mircomouse`
* **Header J10:** `Mircomouse:PinHeader_2x03` $\rightarrow$ `PinHeader_2x03_P2.54mm_Mircomouse`
* **Điện trở:** `Mircomouse:R_0805` $\rightarrow$ `R_0805_2012Metric_Mircomouse`
* **Tụ điện:** `Mircomouse:C_0805`, `C_0603`, `CP_Tantalum`
* **LED:** `Mircomouse:LED_0805` $\rightarrow$ `LED_0805_2012Metric_Mircomouse`

---

## 4. TIÊU CHÍ NGHIỆM THU (GATE V2)
* 100% linh kiện trên sơ đồ có Reference, Value và Footprint chuẩn.
* Kiểm tra Electrical Rules Check (ERC) sạch lỗi.
* Gán đầy đủ các cờ `PWR_FLAG` cho các đường nguồn `+BATT`, `+5V0`, `+3V3`, `GND`.
* Toàn bộ mã nguồn sơ đồ nguyên lý được commit vào Git repo.

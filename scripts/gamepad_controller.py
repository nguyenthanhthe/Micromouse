"""
=============================================================================
CHƯƠNG TRÌNH ĐIỀU KHIỂN CHUYÊN BIỆT CHO TAY CẦM XBOX 360 (BLUETOOTH BLE)
=============================================================================
Được tối ưu hóa 100% phần cứng cho tay cầm Microsoft Xbox 360 Controller:
- Cần Analog Trái (Left Stick) & Cụm D-pad: Đánh lái Tiến/Lùi/Trái/Phải
- Cò RT (Phải): Nhấn ga Tiến (F) | Cò LT (Trái): Nhấn lùi/phanh (B)
- Nút B (Đỏ): Phanh khẩn cấp (X)
- Nút A (Xanh lá): Chế độ Turbo tăng tốc (T)
- Nút X (Xanh dương): Hiệu chuẩn/Đọc cảm biến MPU-6050 (C)
- Nút Y (Vàng): Quay đầu 180 độ (U)
- Nút LB / RB (Vai): Quay 90 độ Trái (Q) / Phải (E)
- Nút Start: Bắt đầu chạy (1)
- Hiển thị phản hồi Telemetry MPU-6050 theo thời gian thực.
"""

import sys
import time
import queue
import threading
import asyncio
import pygame
from bleak import BleakClient

BLE_MAC = "D9:B1:C3:D6:3F:DA"
UUID_UART_CHAR = "0000ffe1-0000-1000-8000-00805f9b34fb"

cmd_queue = queue.Queue()
stop_event = threading.Event()
shared_state = {
    "connected": False,
    "telemetry": "Chờ dữ liệu từ MPU-6050...",
    "status_msg": "Đang tìm xe..."
}

def ble_worker():
    """Luồng phụ xử lý kết nối vô tuyến BLE (Background Thread)"""
    async def ble_main():
        while not stop_event.is_set():
            shared_state["status_msg"] = f"Đang kết nối tới xe ({BLE_MAC})..."
            shared_state["connected"] = False
            try:
                async with BleakClient(BLE_MAC, timeout=10.0) as client:
                    shared_state["connected"] = True
                    shared_state["status_msg"] = "ĐÃ KẾT NỐI KHÔNG DÂY VỚI XE!"
                    print(f"\n[OK] KẾT NỐI BLUETOOTH BLE THÀNH CÔNG TỚI XE ({BLE_MAC})!")

                    def on_rx(sender, data):
                        try:
                            msg = data.decode('utf-8', errors='ignore').strip()
                            if msg:
                                shared_state["telemetry"] = msg
                                print(f"\r[ESP32 -> Laptop]: {msg}")
                                print("Lệnh gửi: ", end="", flush=True)
                        except Exception:
                            pass

                    # Bật nhận thông tin cảm biến từ ESP32
                    await client.start_notify(UUID_UART_CHAR, on_rx)

                    # Vòng lặp gửi lệnh điều khiển
                    while client.is_connected and not stop_event.is_set():
                        try:
                            cmd = cmd_queue.get_nowait()
                            await client.write_gatt_char(UUID_UART_CHAR, cmd.encode('utf-8'))
                        except queue.Empty:
                            pass
                        await asyncio.sleep(0.02)

                    # Gửi lệnh Dừng xe an toàn trước khi ngắt kết nối
                    try:
                        await client.write_gatt_char(UUID_UART_CHAR, b'S')
                        await client.stop_notify(UUID_UART_CHAR)
                    except Exception:
                        pass

            except Exception as e:
                shared_state["connected"] = False
                shared_state["status_msg"] = f"Mất kết nối ({e}). Đang tự động kết nối lại..."
                if not stop_event.is_set():
                    await asyncio.sleep(2.0)

    asyncio.run(ble_main())

def main():
    print("=" * 70)
    print("   HỆ THỐNG ĐIỀU KHIỂN TAY CẦM XBOX 360 CHO XE MICROMOUSE   ")
    print("=" * 70)

    # Khởi động luồng Bluetooth ngầm
    ble_thread = threading.Thread(target=ble_worker, daemon=True)
    ble_thread.start()

    # Khởi động Pygame trên Luồng chính
    pygame.init()
    pygame.joystick.init()
    screen = pygame.display.set_mode((560, 310))
    pygame.display.set_caption("Xbox 360 Controller - Micromouse Remote Control")
    font = pygame.font.SysFont("Arial", 15)
    font_bold = pygame.font.SysFont("Arial", 17, bold=True)
    font_large = pygame.font.SysFont("Arial", 22, bold=True)

    if pygame.joystick.get_count() == 0:
        print("[!] Không tìm thấy tay cầm Xbox 360. Vui lòng cắm tay cầm vào laptop!")
        sys.exit(1)

    joystick = pygame.joystick.Joystick(0)
    print(f"[OK] ĐÃ KẾT NỐI TAY CẦM: {joystick.get_name()}")
    print("=" * 70)
    print("SƠ ĐỒ NÚT XBOX 360:")
    print("  - Cần gạt Trái (Left Stick) / D-Pad: Lái Tiến / Lùi / Trái / Phải")
    print("  - Cò Phải (RT): Ga Tiến (F) | Cò Trái (LT): Ga Lùi (B)")
    print("  - Nút B (Đỏ): Phanh khẩn cấp (X)")
    print("  - Nút A (Xanh lá): Turbo tăng tốc (T)")
    print("  - Nút X (Xanh dương): Đọc cảm biến MPU-6050 (C)")
    print("  - Nút Y (Vàng): Quay đầu 180° (U)")
    print("  - Nút Vai LB / RB: Quay 90° Trái (Q) / Phải (E)")
    print("  - Nút Start: Bắt đầu xuất phát (1)")
    print("  - Nhả cần gạt: Tự động Dừng (S)")
    print("=" * 70)

    clock = pygame.time.Clock()
    last_cmd = 'S'
    last_action_desc = "Dừng (S)"
    running = True

    while running:
        clock.tick(30) # 30 FPS

        for event in pygame.event.get():
            if event.type == pygame.QUIT:
                running = False

        current_cmd = 'S'
        action_desc = "Dừng xe (S)"

        # 1. Đọc cần gạt Analog Trái (Axes 0, 1)
        axis_x = joystick.get_axis(0) # Trục ngang: -1 (Trái) đến +1 (Phải)
        axis_y = joystick.get_axis(1) # Trục dọc: -1 (Lên/Tiến) đến +1 (Xuống/Lùi)

        # 2. Đọc cụm D-Pad chữ thập (Hat 0)
        hat_x, hat_y = (0, 0)
        if joystick.get_numhats() > 0:
            hat_x, hat_y = joystick.get_hat(0)

        # 3. Đọc cò RT và LT (Cò ga đua xe)
        # Trên Xbox 360: LT = Axis 2 (hoặc 4), RT = Axis 5 (hoặc 2/5).
        # Ta quét trục cò:
        trigger_rt = False
        trigger_lt = False
        if joystick.get_numaxes() >= 6:
            # RT là Axis 5 (> 0.2 là bóp cò)
            if joystick.get_axis(5) > 0.2:
                trigger_rt = True
            # LT là Axis 4 (hoặc 2)
            if joystick.get_axis(4) > 0.2 or joystick.get_axis(2) > 0.2:
                trigger_lt = True

        # Đọc các nút bấm chính
        btn_A = joystick.get_button(0) # Nút A (xanh lá)
        btn_B = joystick.get_button(1) # Nút B (đỏ)
        btn_X = joystick.get_button(2) # Nút X (xanh dương)
        btn_Y = joystick.get_button(3) # Nút Y (vàng)
        btn_LB = joystick.get_button(4) # Nút vai trái
        btn_RB = joystick.get_button(5) # Nút vai phải
        btn_Start = joystick.get_button(7) # Nút Start

        # --- XỬ LÝ LỆNH THEO ĐỘ ƯU TIÊN ---
        DEADZONE = 0.35

        # Ưu tiên 1: Phanh khẩn cấp
        if btn_B:
            current_cmd = 'X'
            action_desc = "PHANH KHẨN CẤP [Nút B]"
        # Ưu tiên 2: Các nút hành động đặc biệt
        elif btn_A:
            current_cmd = 'T'
            action_desc = "TURBO TĂNG TỐC [Nút A]"
        elif btn_X:
            current_cmd = 'C'
            action_desc = "ĐỌC MPU-6050 [Nút X]"
        elif btn_Y:
            current_cmd = 'U'
            action_desc = "QUAY ĐẦU 180° [Nút Y]"
        elif btn_LB:
            current_cmd = 'Q'
            action_desc = "QUAY 90° TRÁI [Nút LB]"
        elif btn_RB:
            current_cmd = 'E'
            action_desc = "QUAY 90° PHẢI [Nút RB]"
        elif btn_Start:
            current_cmd = '1'
            action_desc = "XUẤT PHÁT AUTO [Nút Start]"
        # Ưu tiên 3: Lái bằng Cần gạt Analog Trái hoặc Cụm D-pad
        elif axis_y < -DEADZONE or hat_y == 1 or trigger_rt:
            current_cmd = 'F'
            action_desc = "TIẾN THẲNG (F)"
        elif axis_y > DEADZONE or hat_y == -1 or trigger_lt:
            current_cmd = 'B'
            action_desc = "LÙI LẠI (B)"
        elif axis_x < -DEADZONE or hat_x == -1:
            current_cmd = 'L'
            action_desc = "RẼ TRÁI (L)"
        elif axis_x > DEADZONE or hat_x == 1:
            current_cmd = 'R'
            action_desc = "RẼ PHẢI (R)"
        else:
            current_cmd = 'S'
            action_desc = "DỪNG XE (S)"

        # Khi lệnh thay đổi: gửi ngay qua sóng BLE
        if current_cmd != last_cmd:
            last_cmd = current_cmd
            last_action_desc = action_desc
            cmd_queue.put(current_cmd)
            print(f"\r>> [XBOX 360]: Lệnh [{current_cmd}] -> {action_desc}         ", end="", flush=True)

        # --- VẼ GIAO DIỆN CỬA SỔ XBOX 360 ---
        screen.fill((22, 24, 30))

        # Tiêu đề
        title = font_large.render("XBOX 360 CONTROLLER -> MICROMOUSE", True, (0, 255, 200))
        screen.blit(title, (20, 15))

        # Trạng thái kết nối xe
        conn_color = (0, 255, 120) if shared_state["connected"] else (255, 80, 80)
        status_txt = font_bold.render(f"Trạng thái: {shared_state['status_msg']}", True, conn_color)
        screen.blit(status_txt, (20, 50))

        # Bảng thông tin điều khiển
        pygame.draw.rect(screen, (32, 35, 45), (20, 80, 520, 150), border_radius=8)

        cmd_display = font_large.render(f"Lệnh gửi: [ {last_cmd} ] - {last_action_desc}", True, (255, 220, 0))
        screen.blit(cmd_display, (35, 95))

        tele_display = font.render(f"Dữ liệu ESP32: {shared_state['telemetry']}", True, (150, 220, 255))
        screen.blit(tele_display, (35, 135))

        # Hướng dẫn nhanh
        help1 = font.render("Cần trái / D-pad / RT: Tiến | LT: Lùi | Bẻ lái Trái/Phải", True, (200, 200, 200))
        help2 = font.render("Nút B: Phanh | Nút A: Turbo | LB/RB: Quay 90° | Nút Y: Quay 180°", True, (170, 170, 170))
        screen.blit(help1, (35, 165))
        screen.blit(help2, (35, 195))

        footer = font.render("Nhả cần gạt để Dừng xe. Đóng cửa sổ để thoát.", True, (120, 120, 120))
        screen.blit(footer, (20, 260))

        pygame.display.flip()

    stop_event.set()
    pygame.quit()
    print("\n[OK] Đã đóng chương trình điều khiển Xbox 360.")

if __name__ == "__main__":
    main()

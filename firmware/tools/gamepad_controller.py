"""Xbox 360 / USB Gamepad & WASD Controller for Mircomouse.

Connects to the robot via Bluetooth HM-10 (or USB-UART serial) and provides
an arcade gaming control experience for Run 1 (Manual Mapping) and testing.

Supports:
  - Xbox 360 / Xbox One wired USB controllers (analog sticks, D-pad, triggers, buttons)
  - Generic DirectInput / XInput USB gamepads
  - Keyboard WASD fallback (playable directly in the HUD window or terminal)
  - Live visual HUD dashboard with virtual stick, speedometer, and telemetry monitor

Firmware mapping:
  - W           : Forward (at current gear speed)
  - S           : Backward (at current gear speed)
  - A           : Pivot Left
  - D           : Pivot Right
  - Q / E       : Arc Forward-Left / Forward-Right
  - Z / C       : Arc Backward-Left / Backward-Right
  - Space       : Emergency Brake / Stop
  - 1 .. 9      : Speed gears (4 to 36 cm/s)
  - M           : Toggle Manual Mode <-> Armed
  - X           : Finish mapping / print timing
  - ?           : Robot health query

Usage:
  python firmware/tools/gamepad_controller.py [--port COM4] [--baud 9600] [--cli]
"""

from __future__ import annotations

import argparse
import math
import sys
import threading
import time
from pathlib import Path
from typing import Optional

sys.path.insert(0, str(Path(__file__).resolve().parent))
import mm_link  # noqa: E402

try:
    import serial
    import serial.tools.list_ports
except ImportError:
    print("Error: pyserial is required. Run: pip install pyserial")
    sys.exit(1)

try:
    import pygame
except ImportError:
    print("Error: pygame is required. Run: pip install pygame-ce")
    sys.exit(1)


# Telemetry cache thread-safe container
class TelemetryData:
    def __init__(self):
        self.lock = threading.Lock()
        self.last_update = 0.0
        self.state_name = "UNKNOWN"
        self.vbat_mv = 0
        self.imu_ok = False
        self.gyro_ready = False
        self.pose_x_mm = 0
        self.pose_y_mm = 0
        self.pose_th_deg = 0.0
        self.tofs_mm = [0, 0, 0, 0]
        self.line_l = 0
        self.line_r = 0
        self.line_thr = 0
        self.last_robot_msg = ""


class GamepadController:
    def __init__(self, port: str, baud: int = 9600, cli_only: bool = False):
        self.port = port
        self.baud = baud
        self.cli_only = cli_only
        self.ser: Optional[serial.Serial] = None
        self.running = True
        self.telem = TelemetryData()

        # Controller state
        self.speed_gear = 5  # 1 to 9 (5 = 20 cm/s default)
        self.current_cmd = " "
        self.last_sent_cmd = ""
        self.last_send_time = 0.0
        self.send_interval = 0.05  # 20 Hz heartbeat

        # Stick coordinates (-1.0 to 1.0)
        self.stick_x = 0.0
        self.stick_y = 0.0
        self.active_action_label = "STOP"

        # Gamepad reference
        self.joystick: Optional[pygame.joystick.Joystick] = None
        self.joystick_name = "Keyboard Only"

    def connect_serial(self) -> bool:
        if not self.port:
            ports = [p.device for p in serial.tools.list_ports.comports()]
            if not ports:
                print("No COM ports found! Robot Bluetooth HM-10 must be paired.")
                return False
            # Choose highest COM port typically assigned to Bluetooth SPP
            bt_ports = [p for p in ports if "COM" in p and int(p.replace("COM", "")) >= 4]
            self.port = bt_ports[0] if bt_ports else ports[0]

        print(f"Connecting to robot at {self.port} @ {self.baud} baud...")
        try:
            self.ser = serial.Serial(self.port, self.baud, timeout=0.1)
            print(f"Connected to {self.port} successfully!\n")
            return True
        except Exception as e:
            print(f"Warning: Could not open {self.port}: {e}")
            print("Running in DEMO / SIMULATION mode without live serial connection.\n")
            self.ser = None
            return False

    def start_telemetry_thread(self):
        if not self.ser:
            return
        t = threading.Thread(target=self._telemetry_worker, daemon=True)
        t.start()

    def _telemetry_worker(self):
        while self.running and self.ser and self.ser.is_open:
            try:
                line = self.ser.readline().decode("utf-8", errors="replace").strip()
                if not line:
                    continue
                with self.telem.lock:
                    self.telem.last_update = time.time()
                    if line.startswith("#"):
                        self.telem.last_robot_msg = line
                        if "vbat=" in line:
                            # parse status string
                            for part in line.split():
                                if part.startswith("vbat="):
                                    self.telem.vbat_mv = int(part.split("=")[1].replace("mV", ""))
                                elif part.startswith("gyro_ready="):
                                    self.telem.gyro_ready = (part.split("=")[1] == "1")
                                elif part.startswith("thr="):
                                    self.telem.line_thr = int(part.split("=")[1])
                    elif line.startswith("$T,"):
                        s = mm_link.parse(line)
                        if s and s.checksum_ok and s.values:
                            v = s.values
                            self.telem.pose_x_mm = v["x_mm"]
                            self.telem.pose_y_mm = v["y_mm"]
                            self.telem.pose_th_deg = v["th_deg"]
                            self.telem.tofs_mm = v["tof"]
                            self.telem.line_l = v["line_l"]
                            self.telem.line_r = v["line_r"]
            except Exception:
                time.sleep(0.05)

    def send_command(self, cmd: str, force: bool = False):
        now = time.time()
        # Send on state change or heartbeat timeout (to prevent dead-man trigger in firmware)
        if force or cmd != self.last_sent_cmd or (cmd != " " and now - self.last_send_time >= self.send_interval):
            self.last_sent_cmd = cmd
            self.last_send_time = now
            if self.ser and self.ser.is_open:
                try:
                    self.ser.write(cmd.encode("ascii"))
                    self.ser.flush()
                except Exception as e:
                    print(f"Serial write error: {e}")

    def set_gear(self, gear: int):
        gear = max(1, min(9, gear))
        if gear != self.speed_gear:
            self.speed_gear = gear
            # Send speed command to firmware
            self.send_command(str(gear), force=True)

    def init_joystick(self):
        pygame.joystick.init()
        count = pygame.joystick.get_count()
        if count > 0:
            self.joystick = pygame.joystick.Joystick(0)
            self.joystick.init()
            self.joystick_name = self.joystick.get_name()
            print(f"[GAMEPAD DETECTED] {self.joystick_name}")
            print("  - Left Stick / D-Pad : Steering & Throttle (WASD + Diagonals)")
            print("  - Triggers / Bumpers : Shift Gears (1-9)")
            print("  - Button A           : Forward (W)")
            print("  - Button B           : Emergency Brake (Space)")
            print("  - Button X           : Finish Mapping (X)")
            print("  - Button Y           : Query Status (?)")
            print("  - Start / Back       : Toggle Manual Mode (M)\n")
        else:
            print("[NO GAMEPAD DETECTED] Using Keyboard WASD mode.")
            print("  - W / A / S / D      : Forward / Left / Backward / Right")
            print("  - Q / E / Z / C      : Curve Arcs")
            print("  - Space              : Brake / Stop")
            print("  - 1 .. 9             : Speed Gears")
            print("  - M                  : Enter / Exit Manual Mode")
            print("  - X                  : Mapping Finish\n")

    def process_input(self):
        cmd = " "
        action = "STOP"
        now = time.time()

        # Check gamepad if available
        if self.joystick:
            # Đọc cần PHẢI (Right Stick: Axis 2 = X, Axis 3 = Y) để loại bỏ hoàn toàn rung nhiễu cần trái
            num_axes = self.joystick.get_numaxes()
            if num_axes >= 4:
                ax_x = self.joystick.get_axis(2)
                ax_y = self.joystick.get_axis(3)
            else:
                ax_x, ax_y = 0.0, 0.0

            # Apply deadzone
            deadzone = 0.15
            if abs(ax_x) < deadzone:
                ax_x = 0.0
            if abs(ax_y) < deadzone:
                ax_y = 0.0

            self.stick_x = ax_x
            self.stick_y = ax_y

            # D-pad (hat 4 nút bấm điều hướng)
            hat_x, hat_y = 0, 0
            if self.joystick.get_numhats() > 0:
                hat_x, hat_y = self.joystick.get_hat(0)

            # Map stick or hat to 8-directional commands
            # Priority to stick, then D-pad
            dir_x = ax_x if abs(ax_x) > 0.0 else float(hat_x)
            dir_y = ax_y if abs(ax_y) > 0.0 else float(-hat_y)

            if dir_y < -0.3 and abs(dir_x) < 0.35:
                cmd = "W"
                action = "FORWARD"
            elif dir_y > 0.3 and abs(dir_x) < 0.35:
                cmd = "S"
                action = "BACKWARD"
            elif dir_x < -0.3 and abs(dir_y) < 0.35:
                cmd = "A"
                action = "PIVOT LEFT"
            elif dir_x > 0.3 and abs(dir_y) < 0.35:
                cmd = "D"
                action = "PIVOT RIGHT"
            elif dir_y < -0.25 and dir_x < -0.25:
                cmd = "Q"
                action = "CURVE FWD-LEFT"
            elif dir_y < -0.25 and dir_x > 0.25:
                cmd = "E"
                action = "CURVE FWD-RIGHT"
            elif dir_y > 0.25 and dir_x < -0.25:
                cmd = "Z"
                action = "CURVE BACK-LEFT"
            elif dir_y > 0.25 and dir_x > 0.25:
                cmd = "C"
                action = "CURVE BACK-RIGHT"

            # Check buttons
            if self.joystick.get_numbuttons() >= 4:
                # Button A (0): Forward gas
                if self.joystick.get_button(0):
                    cmd = "W"
                    action = "GAS (A)"
                # Button B (1): Emergency brake
                if self.joystick.get_button(1):
                    cmd = " "
                    action = "HANDBRAKE (B)"
                # Button X (2): Mapping Finish
                if self.joystick.get_button(2):
                    self.send_command("X", force=True)
                    action = "FINISH (X)"
                # Button Y (3): Query status
                if self.joystick.get_button(3):
                    self.send_command("?", force=True)
                    action = "STATUS QUERY (?)"

            # Bumpers for gears: LB (down), RB (up)
            if self.joystick.get_numbuttons() >= 6:
                if self.joystick.get_button(4):  # LB
                    self.set_gear(self.speed_gear - 1)
                    time.sleep(0.12)
                elif self.joystick.get_button(5):  # RB
                    self.set_gear(self.speed_gear + 1)
                    time.sleep(0.12)

            # Start (7) / Back (6) for mode
            if self.joystick.get_numbuttons() >= 8:
                if self.joystick.get_button(7) or self.joystick.get_button(6):
                    self.send_command("M", force=True)
                    time.sleep(0.2)

        # Keyboard fallback / overlay
        keys = pygame.key.get_pressed()
        if keys[pygame.K_w] and keys[pygame.K_a]:
            cmd = "Q"
            action = "CURVE FWD-LEFT"
        elif keys[pygame.K_w] and keys[pygame.K_d]:
            cmd = "E"
            action = "CURVE FWD-RIGHT"
        elif keys[pygame.K_s] and keys[pygame.K_a]:
            cmd = "Z"
            action = "CURVE BACK-LEFT"
        elif keys[pygame.K_s] and keys[pygame.K_d]:
            cmd = "C"
            action = "CURVE BACK-RIGHT"
        elif keys[pygame.K_w]:
            cmd = "W"
            action = "FORWARD"
        elif keys[pygame.K_s]:
            cmd = "S"
            action = "BACKWARD"
        elif keys[pygame.K_a]:
            cmd = "A"
            action = "PIVOT LEFT"
        elif keys[pygame.K_d]:
            cmd = "D"
            action = "PIVOT RIGHT"
        elif keys[pygame.K_SPACE]:
            cmd = " "
            action = "BRAKE"

        # Keyboard gears 1-9
        for num_k in range(pygame.K_1, pygame.K_9 + 1):
            if keys[num_k]:
                self.set_gear(num_k - pygame.K_1 + 1)

        self.current_cmd = cmd
        self.active_action_label = action
        self.send_command(cmd)

    def run_gui(self):
        pygame.init()
        screen = pygame.display.set_mode((740, 500))
        pygame.display.set_caption("Mircomouse Arcade Gamepad Controller - Run 1 Mapping")
        clock = pygame.time.Clock()

        # Fonts
        font_large = pygame.font.SysFont("Consolas", 24, bold=True)
        font_med = pygame.font.SysFont("Consolas", 18, bold=True)
        font_small = pygame.font.SysFont("Consolas", 14)

        # Palette
        COLOR_BG = (15, 20, 28)
        COLOR_PANEL = (24, 32, 45)
        COLOR_CYAN = (0, 229, 255)
        COLOR_GREEN = (0, 230, 118)
        COLOR_ORANGE = (255, 145, 0)
        COLOR_RED = (255, 23, 68)
        COLOR_WHITE = (240, 244, 250)
        COLOR_MUTED = (120, 140, 160)

        self.init_joystick()

        # Enter manual mode on startup
        self.send_command("M", force=True)
        self.send_command(str(self.speed_gear), force=True)

        while self.running:
            for event in pygame.event.get():
                if event.type == pygame.QUIT:
                    self.running = False
                elif event.type == pygame.KEYDOWN:
                    if event.key == pygame.K_ESCAPE:
                        self.running = False
                    elif event.key == pygame.K_m:
                        self.send_command("M", force=True)
                    elif event.key == pygame.K_x:
                        self.send_command("X", force=True)
                    elif event.key == pygame.K_QUESTION or event.key == pygame.K_SLASH:
                        self.send_command("?", force=True)

            self.process_input()

            # --- Rendering ---
            screen.fill(COLOR_BG)

            # Header
            header_rect = pygame.Rect(15, 12, 710, 48)
            pygame.draw.rect(screen, COLOR_PANEL, header_rect, border_radius=8)
            title = font_large.render("MICROMOUSE GAMEPAD GROUND STATION", True, COLOR_CYAN)
            screen.blit(title, (header_rect.x + 16, header_rect.y + 12))

            dev_text = font_small.render(f"Device: {self.joystick_name[:24]} | Port: {self.port or 'NONE'}", True, COLOR_GREEN)
            screen.blit(dev_text, (header_rect.right - dev_text.get_width() - 16, header_rect.y + 16))

            # Left Panel: Analog Stick / D-Pad Visualizer
            stick_panel = pygame.Rect(15, 70, 230, 260)
            pygame.draw.rect(screen, COLOR_PANEL, stick_panel, border_radius=8)
            lbl_stick = font_med.render("VIRTUAL STICK", True, COLOR_WHITE)
            screen.blit(lbl_stick, (stick_panel.x + 14, stick_panel.y + 12))

            center_x = stick_panel.centerx
            center_y = stick_panel.y + 140
            radius = 80
            pygame.draw.circle(screen, (40, 52, 70), (center_x, center_y), radius)
            pygame.draw.circle(screen, COLOR_CYAN, (center_x, center_y), radius, 2)
            pygame.draw.line(screen, (60, 75, 95), (center_x - radius, center_y), (center_x + radius, center_y), 1)
            pygame.draw.line(screen, (60, 75, 95), (center_x, center_y - radius), (center_x, center_y + radius), 1)

            # Stick thumb position
            thumb_x = int(center_x + self.stick_x * (radius - 14))
            thumb_y = int(center_y + self.stick_y * (radius - 14))
            pygame.draw.circle(screen, COLOR_ORANGE if (self.stick_x != 0 or self.stick_y != 0) else COLOR_MUTED,
                               (thumb_x, thumb_y), 14)
            pygame.draw.circle(screen, COLOR_WHITE, (thumb_x, thumb_y), 14, 2)

            pos_lbl = font_small.render(f"X:{self.stick_x:+4.2f}  Y:{-self.stick_y:+4.2f}", True, COLOR_MUTED)
            screen.blit(pos_lbl, (center_x - pos_lbl.get_width() // 2, stick_panel.bottom - 26))

            # Center Panel: Speedometer & Action Status
            center_panel = pygame.Rect(255, 70, 230, 260)
            pygame.draw.rect(screen, COLOR_PANEL, center_panel, border_radius=8)
            lbl_drive = font_med.render("DRIVE & THROTTLE", True, COLOR_WHITE)
            screen.blit(lbl_drive, (center_panel.x + 14, center_panel.y + 12))

            # Motion status banner
            act_col = COLOR_RED if self.active_action_label == "STOP" or "BRAKE" in self.active_action_label else COLOR_GREEN
            act_txt = font_large.render(self.active_action_label, True, act_col)
            screen.blit(act_txt, (center_panel.centerx - act_txt.get_width() // 2, center_panel.y + 55))

            cmd_lbl = font_small.render(f"Firmware Key: '{self.current_cmd}'", True, COLOR_MUTED)
            screen.blit(cmd_lbl, (center_panel.centerx - cmd_lbl.get_width() // 2, center_panel.y + 90))

            # Gear Box
            speed_cms = 20.0 * float(self.speed_gear) / 5.0
            gear_lbl = font_med.render(f"GEAR: {self.speed_gear} / 9", True, COLOR_CYAN)
            screen.blit(gear_lbl, (center_panel.centerx - gear_lbl.get_width() // 2, center_panel.y + 130))

            spd_val = font_large.render(f"{speed_cms:.1f} cm/s", True, COLOR_WHITE)
            screen.blit(spd_val, (center_panel.centerx - spd_val.get_width() // 2, center_panel.y + 160))

            # Progress bar for speed
            bar_w = 170
            bar_h = 12
            bar_x = center_panel.centerx - bar_w // 2
            bar_y = center_panel.y + 200
            pygame.draw.rect(screen, (40, 52, 70), (bar_x, bar_y, bar_w, bar_h), border_radius=4)
            fill_w = int(bar_w * (self.speed_gear / 9.0))
            pygame.draw.rect(screen, COLOR_CYAN, (bar_x, bar_y, fill_w, bar_h), border_radius=4)

            hint_gear = font_small.render("Shift: Bumpers LB/RB or 1-9", True, COLOR_MUTED)
            screen.blit(hint_gear, (center_panel.centerx - hint_gear.get_width() // 2, center_panel.bottom - 26))

            # Right Panel: Live Robot Telemetry
            telem_panel = pygame.Rect(495, 70, 230, 260)
            pygame.draw.rect(screen, COLOR_PANEL, telem_panel, border_radius=8)
            lbl_telem = font_med.render("LIVE SENSORS", True, COLOR_WHITE)
            screen.blit(lbl_telem, (telem_panel.x + 14, telem_panel.y + 12))

            with self.telem.lock:
                tofs = self.telem.tofs_mm
                px = self.telem.pose_x_mm / 10.0
                py = self.telem.pose_y_mm / 10.0
                pth = self.telem.pose_th_deg
                vbat = self.telem.vbat_mv / 1000.0 if self.telem.vbat_mv else 0.0
                line_l, line_r = self.telem.line_l, self.telem.line_r

            t_lines = [
                f"Battery : {vbat:.2f} V" if vbat > 0 else "Battery : -- V",
                f"Pose X  : {px:5.1f} cm",
                f"Pose Y  : {py:5.1f} cm",
                f"Heading : {pth:5.1f} deg",
                f"ToF DiagL : {tofs[0]:4d} mm",
                f"ToF F-L   : {tofs[1]:4d} mm",
                f"ToF F-R   : {tofs[2]:4d} mm",
                f"ToF DiagR : {tofs[3]:4d} mm",
                f"Line L/R  : {line_l} / {line_r}",
            ]
            for idx, text in enumerate(t_lines):
                col = COLOR_WHITE if "Pose" in text else (COLOR_CYAN if "ToF" in text else COLOR_MUTED)
                r_txt = font_small.render(text, True, col)
                screen.blit(r_txt, (telem_panel.x + 14, telem_panel.y + 45 + idx * 22))

            # Bottom Controls & Instructions
            bot_panel = pygame.Rect(15, 340, 710, 145)
            pygame.draw.rect(screen, COLOR_PANEL, bot_panel, border_radius=8)
            lbl_help = font_med.render("GAMEPAD & KEYBOARD MAPPING REFERENCE", True, COLOR_ORANGE)
            screen.blit(lbl_help, (bot_panel.x + 14, bot_panel.y + 10))

            help_col1 = [
                "[Left Stick / D-Pad] : 8-Way Drive (WASD + QEZC)",
                "[Button A / Gas]     : Forward Drive",
                "[Button B / Handbrake: Instant Stop / Brake",
            ]
            help_col2 = [
                "[RB / LB Bumpers]    : Speed Gear Up / Down (1..9)",
                "[Button X]           : Finish Mapping Run 1",
                "[Button Y / ?]       : Query Diagnostics & Battery",
            ]
            help_col3 = [
                "[Start / Back]       : Manual Mode Toggle (M)",
                "[Space]              : Brake / Stop",
                "[ESC]                : Quit Controller",
            ]

            for i, h in enumerate(help_col1):
                screen.blit(font_small.render(h, True, COLOR_MUTED), (bot_panel.x + 14, bot_panel.y + 38 + i * 20))
            for i, h in enumerate(help_col2):
                screen.blit(font_small.render(h, True, COLOR_MUTED), (bot_panel.x + 250, bot_panel.y + 38 + i * 20))
            for i, h in enumerate(help_col3):
                screen.blit(font_small.render(h, True, COLOR_MUTED), (bot_panel.x + 490, bot_panel.y + 38 + i * 20))

            # Connection status dot at bottom
            conn_ok = (self.ser is not None and self.ser.is_open)
            status_text = f"LINK: {'CONNECTED (' + self.port + ')' if conn_ok else 'SIMULATION / OFFLINE'}"
            status_render = font_small.render(status_text, True, COLOR_GREEN if conn_ok else COLOR_ORANGE)
            screen.blit(status_render, (bot_panel.x + 14, bot_panel.bottom - 22))

            pygame.display.flip()
            clock.tick(30)  # 30 FPS UI loop

        # Shutdown
        self.send_command(" ", force=True)
        if self.ser and self.ser.is_open:
            self.ser.close()
        pygame.quit()
        print("Gamepad controller closed safely.")

    def run_cli(self):
        """Headless command-line mode for environments without a display."""
        self.init_joystick()
        self.send_command("M", force=True)
        self.send_command(str(self.speed_gear), force=True)
        print("Running in CLI mode. Press Ctrl+C to exit.")
        try:
            while self.running:
                pygame.event.pump()
                self.process_input()
                time.sleep(0.05)
        except KeyboardInterrupt:
            self.send_command(" ", force=True)
            if self.ser and self.ser.is_open:
                self.ser.close()
            print("\nCLI Controller exited.")


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description="Mircomouse Xbox 360 / USB Gamepad Controller")
    parser.add_argument("--port", default="", help="Serial/Bluetooth COM port (e.g. COM4). Auto-detected if empty.")
    parser.add_argument("--baud", type=int, default=9600, help="Baud rate (default: 9600)")
    parser.add_argument("--cli", action="store_true", help="Run in headless terminal mode without GUI window")
    args = parser.parse_args(argv)

    controller = GamepadController(port=args.port, baud=args.baud, cli_only=args.cli)
    controller.connect_serial()
    controller.start_telemetry_thread()

    if args.cli:
        controller.run_cli()
    else:
        controller.run_gui()

    return 0


if __name__ == "__main__":
    sys.exit(main())

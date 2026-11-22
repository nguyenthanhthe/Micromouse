"""Luồng BLE nền: worker Bleak + tự kết nối lại (exponential backoff) + rate-limiter 30 Hz.

Chạy asyncio trong thread riêng; GUI và CLI chỉ chạm vào các phương thức thread-safe
(submit/snapshot) — việc mất kết nối hay quét lại không bao giờ đơ giao diện.
Bleak được import bên trong _manager() để module import được cả trên máy chưa cài.
"""
from __future__ import annotations

import asyncio
import logging
import re
import threading
import time
from collections import deque

import config
from core import framing
from core.arbitrator import Arbitrator
from core.link_policy import Backoff, Command, DropTailSlot, ModeChannel, RateLimiter
from core.taught import TaughtCollector
from core.telemetry_logger import FlightCSVRecorder

log = logging.getLogger("micromouse.ble")

_SENTENCE = re.compile(r"#|\$(?=[A-Z])")   # đầu một dòng của xe: "# ..." hoặc "$TAG,..."


def _full_uuid(short: str) -> str:
    """'ffe1' -> '0000ffe1-0000-1000-8000-00805f9b34fb'."""
    u = short.lower().replace("-", "")
    if len(u) == 4:
        return f"0000{u}-0000-1000-8000-00805f9b34fb"
    return u


class BleEngine:
    """Sở hữu kết nối BLE duy nhất của tiến trình; một thực thể cho toàn bộ ứng dụng."""

    def __init__(self, arbitrator: Arbitrator | None = None,
                 ipc_server=None, mock: bool = False, tcp_bridge: str | None = None) -> None:
        self.arb = arbitrator or Arbitrator(speed_limit=config.DEFAULT_SPEED_LIMIT,
                                            steer_expo=config.DEFAULT_STEER_EXPO,
                                            agent_max_duration=config.AGENT_MAX_DURATION_S)
        self.ipc_server = ipc_server          # core.ipc.serve, tiêm vào để tránh phụ thuộc vòng
        self.slot = DropTailSlot()
        self.modes = ModeChannel(framing.CMD_MODE, on_done=self._mode_done)  # có ACK, gửi lại đến khi xe nhận
        self.dn_lost = 0                      # khung downlink xe báo mất (cộng dồn từ bộ đếm vòng LO)
        self._dn_lost_raw: int | None = None
        self.rate = RateLimiter(config.DOWNLINK_HZ)
        self.backoff = Backoff(config.BACKOFF_BASE_S, config.BACKOFF_FACTOR, config.BACKOFF_MAX_S)

        self.mock = mock                      # --mock/--sim: xe ảo trong sa bàn sim/
        self.tcp_bridge = tcp_bridge          # e.g. "127.0.0.1:8889" qua Android BLE bridge
        self.sim = None                       # ArenaSim khi mock; None khi BLE thật
        self.logger = FlightCSVRecorder()     # hộp đen CSV
        self.last_cmd = (0, 0, 0, 0)          # (cmd, speed_l, speed_r, flags) vừa gửi

        self.state = "init"                   # init | scanning | connecting | connected
        self.rssi: int | None = None
        self.seq = 0
        self.tx = 0
        self.tx_dropped = 0
        self.reconnects = 0
        self.connected_since: float | None = None
        self.last_rx: float | None = None
        self.telemetry: framing.Telemetry | None = None
        self.line_telemetry: framing.LineTelemetry | None = None
        self.parser = framing.TelemetryParser()
        self.rx_count = 0                     # tổng khung telemetry (BLE thật + mock)
        self.ascii_lines: deque[str] = deque(maxlen=100)   # các dòng ACK / '#...' từ chip
        self.ascii_total = 0                  # số dòng đã nhận từ đầu: deque đầy thì len() không tăng nữa
        self.taught = TaughtCollector()       # đường lái mẫu đang kéo về từ xe
        self.params: dict[str, float] = {}    # tham số xe đã báo ($P), mới nhất
        self.param_index: dict[str, int] = {} # tên -> số thứ tự trên xe, cho $SET,#i khi dòng > 20 byte
        self._params_total: int | None = None  # số tham số trong $ACK,GET gần nhất
        self._ascii_buf = ""
        self._ascii_busy = False              #True: ticker ngưng heartbeat cho lệnh ASCII đi trọn
        self._gatt_broken = False             #lần connect trước gặp bảng GATT rỗng (module sập)

        self._thread: threading.Thread | None = None
        self._loop: asyncio.AbstractEventLoop | None = None
        self._stop = threading.Event()
        self._wake: asyncio.Event | None = None
        self._client = None
        self._char = None
        self._tcp_writer: asyncio.StreamWriter | None = None
        self._disconnect_evt: asyncio.Event | None = None
        self.mock_robot = None
        if mock:
            from core.arena_sim import ArenaSim
            from core.mock_robot import MockRobot

            self.sim = ArenaSim()
            self.mock_robot = MockRobot(
                self._ingest_telemetry, sim=self.sim, on_line_telemetry=self._ingest_line_telemetry)

    # ---- vòng đời ---------------------------------------------------------
    def start(self) -> None:
        if self.mock_robot is not None:
            self.mock_robot.start()
        self._thread = threading.Thread(target=self._run, name="ble-engine", daemon=True)
        self._thread.start()

    def stop(self) -> None:
        self._stop.set()
        if self.mock_robot is not None:
            self.mock_robot.stop()
        loop, wake = self._loop, self._wake
        if loop is not None and wake is not None:
            try:
                loop.call_soon_threadsafe(wake.set)
            except RuntimeError:
                pass                     # loop đã đóng: các task đã tự thoát theo _stop
        if self._thread is not None:
            self._thread.join(timeout=3.0)

    def _run(self) -> None:
        asyncio.run(self._amain())

    async def _amain(self) -> None:
        self._loop = asyncio.get_running_loop()
        self._wake = asyncio.Event()
        tasks = [asyncio.create_task(self._manager()), asyncio.create_task(self._ticker())]
        if self.ipc_server is not None:
            tasks.append(asyncio.create_task(self.ipc_server(self)))
        try:
            await asyncio.gather(*tasks)
        finally:
            if self._client is not None:
                try:
                    await self._client.disconnect()
                except Exception:
                    pass

    # ---- API thread-safe (GUI / kiểm thử) ----------------------------------
    def submit(self, cmd: Command) -> None:
        """Xếp lệnh vào ô ghi đè; luồng 30 Hz sẽ mang nó xuống trong ≤ 33 ms."""
        loop = self._loop
        if loop is None:
            return

        def _put() -> None:
            self.slot.submit(cmd)

        if threading.current_thread() is self._thread:
            _put()
        else:
            loop.call_soon_threadsafe(_put)

    def send_pid(self, kp: float, ki: float, kd: float) -> None:
        b = framing.pid_bytes(kp, ki, kd)
        self.submit(Command(framing.CMD_SET_PID, b[0], b[1], b[2]))

    def send_calib(self) -> None:
        self.submit(Command(framing.CMD_CALIB_IMU))

    def send_set_speed(self, percent: int) -> None:
        self.submit(Command(framing.CMD_SET_SPEED, max(10, min(100, int(percent))), 0, 0))

    @staticmethod
    def _ascii_frame(text: str) -> bytes:
        """'$PING' -> b'$PING*10': checksum XOR của thân lệnh KHÔNG gồm '$'
        (link.c lưu line không có '$'), hex in hoa sau '*'.

        Giao thức $ của link.c bắt buộc checksum (trừ $STOP); nếu lệnh đã có
        '*' (tự kèm) thì giữ nguyên. $STOP gửi kèm csum vẫn hợp lệ.
        """
        t = text.rstrip("\r\n").strip()
        if "*" in t:
            return t.encode("ascii", "replace") + b"\n"
        cs = 0
        for b in t.removeprefix("$").encode("ascii", "replace"):
            cs ^= b
        return f"{t}*{cs:02X}".encode("ascii") + b"\n"

    # Lệnh đổi trạng thái đi qua kênh MODE nhị phân (CRC + ACK + gửi lại),
    # không qua ASCII: không ngưng heartbeat, không thể mất hay chạy hai lần.
    _MODE_ALIASES = {"$RUN": framing.MODE_RUN, "$ARM": framing.MODE_ARM,
                     "$MAN": framing.MODE_MANUAL, "$RESUME": framing.MODE_RESUME,
                     "$CAL,GYRO": framing.MODE_CAL_GYRO}

    def send_mode(self, req: int, arg: int = 0xFF) -> None:
        """Xếp một lệnh MODE (thread-safe); kết quả hiện ở chip log '# hub: ...'."""
        name = framing.MODE_NAMES.get(req, str(req))
        loop = self._loop
        if loop is None:
            return
        if threading.current_thread() is self._thread:
            self.modes.request(req, arg, name)
        else:
            loop.call_soon_threadsafe(self.modes.request, req, arg, name)

    def _mode_done(self, name: str, verdict: str) -> None:
        t = self.telemetry
        why = "" if verdict == "ok" or t is None else f" (xe đang {t.state})"
        self._chip_line(f"# hub: {name} {verdict}{why}")
        (log.info if verdict == "ok" else log.warning)("lệnh %s: %s%s", name, verdict, why)

    @classmethod
    def mode_of(cls, text: str) -> tuple[int, int] | None:
        """'$RUN' -> (MODE_RUN, 0xFF); '$RESUME,3' -> (MODE_RESUME, 3); khác -> None."""
        t = text.strip().split("*", 1)[0].upper()
        if t in cls._MODE_ALIASES:
            return cls._MODE_ALIASES[t], 0xFF
        if t.startswith("$RESUME,") and t[8:].isdigit():
            return framing.MODE_RESUME, int(t[8:])
        return None

    def send_ascii(self, text: str, repeats: int = 3) -> None:
        """Gửi một dòng ASCII ($SET, $STOP, ...) qua passthrough '$' của binlink.

        $RUN/$ARM/$MAN/$RESUME/$CAL,GYRO được chuyển sang kênh MODE tin cậy.

        Firmware binlink_rx_byte nhường line cho parser ASCII khi thấy '$' ở
        lúc rảnh frame, còn heartbeat nhị phân vẫn chạy song song. Module
        clone hay nghẽn GATT: mỗi lệnh được thử tối đa 4 lần.
        """
        mode = self.mode_of(text)
        if mode is not None:
            self.send_mode(*mode)
            return
        loop = self._loop
        if loop is None:
            return
        payload = self._fit_ascii(text)

        async def _put() -> None:
            # Module clone rớt byte UART RX khi host bơm ghi liên tục, nên:
            # 1) ngưng heartbeat ~0.7 s (failsafe firmware chỉ dừng MANUAL, không hủy lượt tự chạy),
            # 2) lặp lệnh 3 lần (idempotent: lặp $RUN chỉ nhận thêm NAK).
            self._ascii_busy = True
            try:
                await asyncio.sleep(0.12)          # heartbeat đang bay rơi hết
                for _ in range(repeats):
                    if self._tcp_writer is not None:
                        try:
                            self._tcp_writer.write(payload)
                            await self._tcp_writer.drain()
                            self.tx += 1
                        except Exception as e:
                            self.tx_dropped += 1
                            log.warning("ghi ASCII qua TCP thất bại: %r", e)
                        await asyncio.sleep(0.18)
                        continue
                    client, char = self._client, self._char
                    if client is None or char is None or not client.is_connected:
                        self.tx_dropped += 1
                        return
                    try:
                        resp = "write-without-response" not in char.properties
                        await asyncio.wait_for(client.write_gatt_char(char, payload, response=resp),
                                               timeout=0.8)
                        self.tx += 1
                    except Exception as e:
                        self.tx_dropped += 1
                        log.warning("ghi ASCII thất bại (thử lại): %r", e)
                    await asyncio.sleep(0.18)
            finally:
                await asyncio.sleep(0.1)
                self._ascii_busy = False

        if self.mock:
            self._chip_line(f"$ (mock) {text.strip()}")
            return
        asyncio.run_coroutine_threadsafe(_put(), loop)

    def _fit_ascii(self, text: str) -> bytes:
        """The BLE module takes one 20-byte packet per write and garbles a second one
        (08/11: "TX=" inserted), so a long $SET goes as $SET,#<index> (firmware accepts it)."""
        payload = self._ascii_frame(text)
        parts = text.strip().split(",")
        if len(payload) > 20 and len(parts) == 3 and parts[0].upper() == "$SET" \
                and parts[1].upper() in self.param_index:
            payload = self._ascii_frame(f"$SET,#{self.param_index[parts[1].upper()]},{parts[2]}")
        if len(payload) > 20:
            log.warning("lệnh ASCII %d byte > 20, module BLE sẽ làm hỏng: %s", len(payload), text.strip())
        return payload

    def _chip_line(self, line: str) -> None:
        self.ascii_lines.append(line)
        self.ascii_total += 1

    def wait_ascii_reply(self, before_total: int, timeout_s: float = 2.0) -> list[str]:
        """Chờ (đồng bộ) các dòng ACK/printf mới của chip sau khi gửi lệnh.
        before_total = ascii_total lúc gửi."""
        deadline = time.monotonic() + timeout_s
        while time.monotonic() < deadline:
            new = self.ascii_total - before_total
            tail = list(self.ascii_lines)[-new:] if new > 0 else []
            reply = [l for l in tail if not l.startswith("$ (mock)")]
            if reply:
                return reply
            time.sleep(0.05)
        return []

    def pull_taught(self, out_dir, attempts: int = 6, quiet_s: float = 3.0) -> tuple[bool, str]:
        """Kéo đường lái mẫu về file JSON (đồng bộ, chạy ngoài vòng asyncio).
        Mỗi lần xin từ điểm thiếu đầu tiên, đợi đến khi xe im lặng quiet_s."""
        if self.state != "connected":
            return False, "chưa kết nối xe"
        t = self.taught
        t.reset()
        for _ in range(attempts):
            miss = t.missing()
            self.send_ascii(f"$REC,DUMP,{miss[0] if miss else 0}")
            seen, last = -1, time.monotonic()
            while time.monotonic() - last < quiet_s:
                time.sleep(0.1)
                if len(t.points) != seen or t.complete:
                    seen, last = len(t.points), time.monotonic()
                if t.complete:
                    break
            if t.complete:
                break
        if not t.complete:
            return False, f"chưa đủ điểm: có {len(t.points)}/{t.total if t.total is not None else '?'}, hãy thử lại"
        if t.total == 0:
            return False, "xe chưa ghi điểm nào: gửi $REC,START rồi lái trước"
        path = out_dir / time.strftime("taught_%Y%m%d_%H%M%S.json")
        t.save(path)
        log.info("đường lái mẫu: %d điểm -> %s", t.total, path)
        return True, f"đã lưu {t.total} điểm vào {path}"

    def pull_params(self, attempts: int = 3, quiet_s: float = 1.2) -> dict[str, float]:
        """Đọc toàn bộ tham số từ xe. Gửi một lần mỗi lượt: gửi lặp thì câu trả lời
        dài gấp ba và tràn hàng đợi UART 9600 baud của xe."""
        for _ in range(attempts):
            self._params_total = None
            self.send_ascii("$GET", repeats=1)
            seen, last = -1, time.monotonic()
            while time.monotonic() - last < quiet_s:
                time.sleep(0.05)
                if len(self.params) != seen or self._params_total is None and seen < 0:
                    seen, last = len(self.params), time.monotonic()
                if self._params_total is not None:
                    break
            if self._params_total is not None and len(self.params) >= self._params_total:
                break
        return dict(self.params)

    def drain_ascii(self) -> list[str]:
        """Lấy (và xoá) các dòng ASCII ACK / printf gần nhất từ chip."""
        out = list(self.ascii_lines)
        self.ascii_lines.clear()
        return out

    # ---- hộp đen CSV -------------------------------------------------------
    def record_start(self) -> dict:
        path = self.logger.start()
        return {"recording": True, "file": str(path), **{k: v for k, v in self.logger.status().items()
                                                         if k != "recording"}}

    def record_stop(self) -> dict:
        self.logger.stop()
        return self.logger.status()

    def status_dict(self) -> dict:
        t = self.telemetry
        now = time.monotonic()
        return {
            "ble": {
                "state": self.state,
                "address": ("TCP:" + self.tcp_bridge) if self.tcp_bridge else (config.BLE_MAC if not self.mock else "MOCK"),
                "service": f"0x{config.SERVICE_UUID.upper()}",
                "rssi": self.rssi,
                "downlink_hz": config.DOWNLINK_HZ,
                "connected_for_s": None if self.connected_since is None else round(now - self.connected_since, 1),
                "reconnects": self.reconnects,
                "seq": self.seq,
                "tx_frames": self.tx,
                "tx_dropped": self.tx_dropped,
                "rx_frames": self.rx_count,
                "rx_crc_errors": self.parser.crc_errors,
                "up_lost": self.parser.lost,
                "dn_lost": self.dn_lost,
                "mode": self.modes.status(),
                "telemetry_age_ms": None if self.last_rx is None else round((now - self.last_rx) * 1000),
                "mock": self.mock,
            },
            "telemetry": t.as_dict() if t is not None else None,
            "line": self.line_telemetry.as_dict() if self.line_telemetry is not None else None,
            "arbitrator": self.arb.status(),
            "recorder": self.logger.status(),
            "arena": self.sim.snapshot() if self.sim is not None else None,
            "chip_log": list(self.ascii_lines)[-20:],
            "chip_total": self.ascii_total,
            "params": dict(self.params),
            "hints": self.hints(),
            "hub_time": time.strftime("%Y-%m-%dT%H:%M:%S"),
        }

    def hints(self) -> list[str]:
        """Vì sao xe có thể không theo tay cầm lúc này (hiện trên dashboard)."""
        out: list[str] = []
        t, arb = self.telemetry, self.arb
        if self.state != "connected":
            out.append(f"BLE chưa kết nối ({self.state}): đợi Hub tự nối lại, kiểm tra nguồn xe")
        elif self.last_rx is None or time.monotonic() - self.last_rx > 1.0:
            out.append("Đã kết nối BLE nhưng không nhận telemetry: Hub tự nối lại sau vài giây, đừng tắt nguồn xe")
        if arb.estop_latched:
            out.append("E-STOP đang chốt: nhấn A để nhả")
        if arb.input == "none":
            out.append("Không thấy tay cầm: cắm lại USB, hoặc bấm một nút khi tab dashboard đang được chọn")
        elif arb.input == "web":
            out.append("Tay cầm đọc qua trình duyệt: giữ tab dashboard được chọn, nếu không xe sẽ không nhận lệnh")
        if t is not None:
            if t.state in ("RUN", "START_DELAY"):
                out.append("Xe đang tự chạy: cần lái bị bỏ qua, B để dừng")
            elif t.state == "CALIBRATE":
                out.append("Xe đang hiệu chuẩn: chờ vài giây")
            if t.failsafe:
                out.append("Xe báo failsafe: không nhận được khung lệnh từ Hub")
            if t.vbat_low:
                out.append(f"Pin yếu ({t.vbat_v:.1f} V)")
        return out

    # ---- nhiệm vụ nền ------------------------------------------------------
    async def _sleep(self, seconds: float) -> None:
        wake = self._wake
        try:
            await asyncio.wait_for(wake.wait(), timeout=seconds)
            wake.clear()
        except asyncio.TimeoutError:
            pass

    async def _find_char(self, client):
        # WinRT discovery trên module clone có thể mất > 10 s sau khi nó bận;
        # kiên nhẫn 15 x 0.7 s thay vì chém connection sau 3 s.
        for _ in range(15):
            services = client.services
            for short in (config.CHAR_UUID, *config.CHAR_FALLBACKS):
                ch = services.get_characteristic(_full_uuid(short))
                if ch is not None and ("write" in ch.properties or "write-without-response" in ch.properties):
                    return ch
            for svc in services:
                for ch in svc.characteristics:
                    if "write" in ch.properties or "write-without-response" in ch.properties:
                        return ch
            await asyncio.sleep(0.7)
        return None

    def _on_disconnect(self, _client) -> None:
        log.info("BLE ngắt kết nối")
        self.state = "scanning"
        if self._disconnect_evt is not None:
            self._disconnect_evt.set()

    def _scan_ascii(self, b: bytes) -> None:
        """Trích các dòng in được bắt đầu bằng '#' hoặc '$' (ACK/printf của chip)
        khỏi luồng nhị phân; byte không in được cắt dòng ngay."""
        for c in b:
            ch = chr(c)
            if ch in "\r\n":
                line, self._ascii_buf = self._ascii_buf.strip(), ""
                m = _SENTENCE.search(line)   # byte cuối khung nhị phân in được dính vào đầu dòng
                if m:
                    line = line[m.start():]
                if self.taught.feed(line):
                    continue
                if self._feed_param(line):
                    continue
                if self._feed_line_ascii(line):
                    self._chip_line(line)
                    log.info("xe: %s", line)
                    continue
                if len(line) >= 3 and (line[0] in "#$" or line[:4] in ("ACK,", "NAK,")):
                    self._chip_line(line)
                    log.info("xe: %s", line)
            elif 32 <= c < 127:
                self._ascii_buf += ch
                if len(self._ascii_buf) > 200:
                    self._ascii_buf = ""
            else:
                self._ascii_buf = ""

    def _feed_param(self, line: str) -> bool:
        """$P,NAME,VALUE*CS và $ACK,GET,n. True: không cần hiện trong log chip."""
        body, _, cs = line.partition("*")
        if not cs or not body.startswith("$"):
            return False
        check = 0
        for b in body[1:].encode("ascii", "replace"):
            check ^= b
        try:
            if int(cs[:2], 16) != check:
                return False
        except ValueError:
            return False
        parts = body[1:].split(",")
        if parts[0] == "P" and len(parts) in (3, 4):
            try:
                self.params[parts[1]] = float(parts[2])
                if len(parts) == 4:
                    self.param_index[parts[1].upper()] = int(parts[3])
            except ValueError:
                return False
            return True
        if parts[:2] == ["ACK", "GET"] and len(parts) == 3 and parts[2].isdigit():
            self._params_total = int(parts[2])
        return False

    def _feed_line_ascii(self, line: str) -> bool:
        """Fallback đọc số đo dò vạch từ $LINE,L,R,W[,THR,MASK]*CS hoặc # state=... line=L,R thr=T."""
        if line.startswith("$LINE,"):
            body, _, cs = line.partition("*")
            if cs:
                check = 0
                for b in body[1:].encode("ascii", "replace"):
                    check ^= b
                try:
                    if int(cs[:2], 16) != check:
                        return False
                except ValueError:
                    return False
            parts = body[1:].split(",")
            try:
                l_raw, r_raw = int(parts[1]), int(parts[2])
                thr = int(parts[4]) if len(parts) >= 5 else int(self.params.get("LINE_THR", 1800))
                mask = int(parts[5]) if len(parts) >= 6 else (framing.LINE_RIGHT_OFF | (0 if int(parts[3]) else framing.LINE_LEFT_TAPE))
                self.line_telemetry = framing.LineTelemetry(time.monotonic(), l_raw, r_raw, thr, mask)
                return True
            except (IndexError, ValueError):
                return False
        if line.startswith("# state=") and " line=" in line:
            try:
                kv = dict(p.split("=", 1) for p in line[2:].split() if "=" in p)
                l_raw, r_raw = map(int, kv["line"].split(",", 1))
                thr = int(kv.get("thr", self.params.get("LINE_THR", 1800)))
                fl = framing.LINE_RIGHT_OFF | (framing.LINE_LEFT_TAPE if l_raw < thr else 0)
                self.line_telemetry = framing.LineTelemetry(time.monotonic(), l_raw, r_raw, thr, fl)
                return True
            except (KeyError, ValueError):
                return False
        return False

    def _ingest_line_telemetry(self, lt: framing.LineTelemetry) -> None:
        self.line_telemetry = lt

    def _on_notify(self, _sender, data: bytearray) -> None:
        if data:
            self.last_rx = time.monotonic()
        self._scan_ascii(bytes(data))
        frames = self.parser.feed(bytes(data))
        if self.parser.last_line is not None:
            self.line_telemetry = self.parser.last_line
        if frames:
            self._ingest_telemetry(frames[-1])

    def _ingest_telemetry(self, t: framing.Telemetry) -> None:
        """Đường dẫn telemetry chung cho BLE thật và robot ảo (thread-safe đủ dùng)."""
        prev = self.telemetry
        if prev is None or prev.state != t.state:
            log.info("FSM %s -> %s", prev.state if prev else "?", t.state)
        if prev is not None and prev.failsafe != t.failsafe:
            log.warning("xe báo failsafe %s", "BẬT (không nhận khung từ Hub)" if t.failsafe else "tắt")
        self.telemetry = t
        self.rx_count += 1                 # đếm cả mock (parser chỉ thấy BLE thật)
        self.last_rx = time.monotonic()
        if self._dn_lost_raw is not None:
            d = (t.dn_lost - self._dn_lost_raw) & 0xFF
            if d < framing.SEQ_RESYNC:
                self.dn_lost += d
        self._dn_lost_raw = t.dn_lost
        self.modes.on_ack(t.ack, self.last_rx)
        _cmd, sl, sr, fl = self.last_cmd
        self.logger.write(t, sl, sr, fl, t.state)

    async def _connect_once(self):
        from bleak import BleakClient, BleakScanner

        # Khai báo sẵn bảng GATT FFE0: WinRT discovery trên module clone
        # thường xuyên trả bảng rỗng -> _find_char không bao giờ thấy 0xFFE1.
        svcs = [_full_uuid(config.SERVICE_UUID)]

        async def try_connect(device) -> object | None:
            for attempt, kwargs in enumerate(({"services": svcs}, {})):
                client = BleakClient(device, disconnected_callback=self._on_disconnect,
                                     timeout=config.BLE_CONNECT_TIMEOUT, **kwargs)
                try:
                    await client.connect()
                    return client
                except Exception as e:
                    log.warning("connect (services=%s) thất bại: %r", attempt == 0, e)
            return None

        self.state = "connecting"
        client = None
        try:
            client = await try_connect(config.BLE_MAC)
        except Exception as e:
            log.warning("connect theo địa chỉ thất bại: %r", e)
        if client is None:
            # Windows cache địa chỉ đôi khi lỗi: quét tìm MAC hoặc tên module.
            # Tín hiệu yếu (-80 dBm) cần cửa sổ scan dài, 3-5 s thường bỏ lỡ.
            dev = await BleakScanner.find_device_by_address(config.BLE_MAC, timeout=12.0)
            if dev is None and getattr(config, "BLE_NAME_HINTS", None):
                devs = await BleakScanner.discover(timeout=10.0)
                # Chỉ chấp nhận thiết bị khớp đúng tên độc quyền UET-Team16, không bao giờ nhận module generic
                dev = next((d for d in devs
                            if any(h.lower() == (d.name or "").strip().lower() or
                                   (d.name and d.name.strip().lower().startswith(h.lower()))
                                   for h in config.BLE_NAME_HINTS)), None)
            if dev is not None:
                client = await try_connect(dev)
        if client is None:
            raise ConnectionError(f"không tìm thấy {config.BLE_MAC}")

        char = await self._find_char(client)
        if char is None:
            await client.disconnect()
            # Bảng GATT rỗng = stack module vừa sập sau một phiên notify; nó
            # cần vài giây để tự khôi phục, retry sớm chỉ đạp thêm.
            self._gatt_broken = True
            raise ConnectionError("module BLE không expose characteristic ghi được")
        return client, char

    async def _manager(self) -> None:
        if self.mock:
            self.state = "connected"
            self.rssi = -50
            self.connected_since = time.monotonic()
            while not self._stop.is_set():
                await self._sleep(1.0)
            return

        if self.tcp_bridge:
            host, port_str = self.tcp_bridge.split(":")
            port = int(port_str)
            while not self._stop.is_set():
                try:
                    self.state = "connecting"
                    reader, writer = await asyncio.open_connection(host, port)
                except Exception as e:
                    self.state = "scanning"
                    log.warning("kết nối TCP bridge thất bại (%s:%d): %s — thử lại sau %.2fs", host, port, e, self.backoff._delay)
                    await self._sleep(self.backoff.next_delay())
                    continue

                self.state = "connected"
                self.rssi = -42
                self.connected_since = time.monotonic()
                self.reconnects += 1
                self.backoff.reset()
                log.info("đã kết nối TCP bridge %s:%d (Android BLE)", host, port)
                self._tcp_writer = writer

                try:
                    while not self._stop.is_set():
                        data = await reader.read(256)
                        if not data:
                            log.warning("TCP bridge đóng kết nối — thử lại")
                            break
                        self._on_notify(None, bytearray(data))
                except Exception as e:
                    log.warning("lỗi đọc TCP bridge: %s", e)
                finally:
                    self._tcp_writer = None
                    try:
                        writer.close()
                        await writer.wait_closed()
                    except Exception:
                        pass

                self.connected_since = None
                self.state = "scanning"
                if not self._stop.is_set():
                    await self._sleep(self.backoff.next_delay())
            return

        while not self._stop.is_set():
            try:
                client, char = await self._connect_once()
            except (Exception, asyncio.CancelledError) as e:
                # Bleak/WinRT raises CancelledError when Windows aborts GATT discovery;
                # uncaught it killed this thread for good (08/11). Re-raise only a real cancel.
                if asyncio.current_task().cancelling():
                    raise
                log.warning("kết nối thất bại: %r — thử lại sau %.2fs", e, self.backoff._delay)
                self.state = "scanning"
                # Bảng GATT rỗng = module vừa sập: nghỉ 5 s cho nó khôi phục.
                if self._gatt_broken:
                    self._gatt_broken = False
                    await self._sleep(5.0)
                else:
                    await self._sleep(self.backoff.next_delay())
                continue

            self._client, self._char = client, char
            self._disconnect_evt = asyncio.Event()
            self.state = "connected"
            self.connected_since = time.monotonic()
            self.reconnects += 1
            self.backoff.reset()
            log.info("đã kết nối %s (char %s)", config.BLE_MAC, char.uuid)
            try:
                await client.start_notify(char, self._on_notify)
            except Exception as e:
                log.warning("start_notify thất bại: %s", e)

            # Vòng giữ kết nối: RSSI 2 s/lần + phát hiện link chết (nửa mở trên Windows)
            while not self._stop.is_set() and not self._disconnect_evt.is_set():
                await self._sleep(2.0)
                if self._stop.is_set() or self._disconnect_evt.is_set():
                    break
                try:
                    if hasattr(client, "read_rssi"):
                        self.rssi = await client.read_rssi()
                except Exception:
                    pass
                if (self.last_rx is not None
                        and time.monotonic() - self.last_rx > max(config.UPLINK_TIMEOUT_MS / 1000 + 6.0, 8.0)
                        and time.monotonic() - self.connected_since > 10.0):
                    log.warning("telemetry im lặng quá lâu — nối lại chủ động")
                    break

            self.connected_since = None
            try:
                await client.disconnect()
            except Exception:
                pass
            self._client = None
            self.state = "scanning"
            if not self._stop.is_set():
                # Module vừa sập GATT: nghỉ dài 5 s thay vì backoff ngắn.
                if self._gatt_broken:
                    self._gatt_broken = False
                    await self._sleep(5.0)
                else:
                    await self._sleep(self.backoff.next_delay())

    async def _ticker(self) -> None:
        """30 Hz: ưu tiên lệnh submit ngoài (PID/calib/E-Stop CLI), còn lại lấy từ trọng tài."""
        period = 1.0 / config.DOWNLINK_HZ
        loop = asyncio.get_running_loop()
        next_t = loop.time()
        while not self._stop.is_set():
            next_t += period
            now = loop.time()
            if now < next_t:
                await self._sleep(next_t - now)
            else:
                next_t = now                  # bỏ qua tick bị chậm, không dồnburst

            if self._ascii_busy:      # nhường đường cho lệnh ASCII (xem send_ascii)
                await self._tick_held()
                continue
            if self.arb.toggle_mode_requested:
                self.arb.toggle_mode_requested = False
                cur = self.telemetry.state if self.telemetry else "ARMED"
                # ARMED -> MANUAL; MANUAL, RECOVERY, FINISHED, CALIBRATE -> ARMED
                self.send_mode(framing.MODE_MANUAL if cur == "ARMED" else framing.MODE_ARM)
            if self.arb.run_requested:
                self.arb.run_requested = False
                cur = self.telemetry.state if self.telemetry else "?"
                if cur == "RECOVERY":
                    self.send_mode(framing.MODE_RESUME)
                elif cur == "ARMED":
                    self.send_mode(framing.MODE_RUN)
                else:
                    self._chip_line(f"# hub: START bỏ qua (xe đang {cur}, cần ARMED hoặc RECOVERY; Y = về ARMED)")
                    log.warning("START bỏ qua: xe đang %s", cur)
            if self.arb.calib_gyro_requested:
                self.arb.calib_gyro_requested = False
                self.send_mode(framing.MODE_CAL_GYRO)
            if self.arb.teach_requested:
                self.arb.teach_requested = False
                self._teach_button()
            # E-STOP chặn khung MODE: để lại trong hàng đợi thì $RUN sẽ tự chạy khi nhả.
            if self.arb.estop_latched and self.modes.pending:
                self.modes.cancel_all("bị hủy vì E-STOP", time.monotonic())
            if self.connected_since is not None and \
                    time.monotonic() - self.connected_since < 2.0:
                await self._tick_held()   # ân hạn sau connect: module clone cần nghe trước, ghi sau
                continue
            cmd = self.slot.take(max_age_s=0.25, now=time.monotonic())
            if cmd is None and not self.arb.estop_latched:
                cmd = self.modes.due(time.monotonic())   # MODE xen giữa heartbeat, ≤ 1 khung / 150 ms
            if cmd is None:
                cmd = self.arb.tick()
            if self.rate.allow(time.monotonic()):
                await self._send(cmd)

    def _teach_button(self) -> None:
        """BACK: ARMED bắt đầu ghi, MANUAL lưu đường. Firmware giữ đường cũ nếu đường mới quá ngắn."""
        cur = self.telemetry.state if self.telemetry else "?"
        if self.arb.estop_latched or cur not in ("ARMED", "MANUAL"):
            why = "E-STOP đang chốt" if self.arb.estop_latched else f"xe đang {cur}, cần ARMED hoặc MANUAL"
            self._chip_line(f"# hub: BACK bỏ qua ({why})")
            return
        self._chip_line("# hub: BACK = " + ("bắt đầu ghi đường" if cur == "ARMED" else "lưu đường"))
        self.send_ascii("$REC,START" if cur == "ARMED" else "$REC,STOP")

    async def _tick_held(self) -> None:
        """Khi đang nhường đường: vẫn đọc nút, vì nhấn B rồi nhả trong lúc này sẽ
        mất hẳn cạnh nhấn; riêng phanh thì không chờ ai."""
        cmd = self.arb.tick()
        if cmd.cmd == framing.CMD_BRAKE and self.rate.allow(time.monotonic()):
            await self._send(cmd)

    async def _send(self, cmd: Command) -> None:
        frame = framing.build_command(cmd.cmd, cmd.speed_l, cmd.speed_r, cmd.flags, self.seq)
        self.seq = (self.seq + 1) & 0xFF
        self.last_cmd = (cmd.cmd, cmd.speed_l, cmd.speed_r, cmd.flags)

        if self.mock:
            self.tx += 1
            self.mock_robot.feed(frame)     # robot ảo nhận đúng khung nhị phân này
            return

        if self._tcp_writer is not None:
            try:
                self._tcp_writer.write(frame)
                await self._tcp_writer.drain()
                self.tx += 1
                return
            except Exception as e:
                self.tx_dropped += 1
                log.warning("ghi TCP bridge thất bại: %r", e)
                return

        client, char = self._client, self._char
        if client is None or char is None or not client.is_connected:
            self.tx_dropped += 1
            return
        try:
            # ponytail: HM-10/BT05 0xFFE1 accepts write-without-response reliably without blocking Windows ATT queue
            await asyncio.wait_for(
                client.write_gatt_char(char, frame, response=False), timeout=0.08)
            self.tx += 1
        except asyncio.TimeoutError:
            self.tx_dropped += 1
            # Windows ATT queue busy: drop stale frame quickly without sleeping so next tick sends fresh command
            return
        except Exception as e:
            if "write-without-response" in char.properties:
                self.tx_dropped += 1
                log.warning("ghi GATT thất bại: %r", e)
                return
            try:
                await asyncio.wait_for(
                    client.write_gatt_char(char, frame, response=True), timeout=0.10)
                self.tx += 1
            except Exception as e2:
                self.tx_dropped += 1
                log.warning("ghi GATT thất bại: %r", e2)

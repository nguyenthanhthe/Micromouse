"""Local STM32 MCP server for the Mircomouse firmware (STM32F411CEU6).

A thin stdio MCP wrapper around tools that are already installed on this
machine. It downloads nothing and talks to no network service:

  * build   - CMake + Ninja with the GNU Arm toolchain bundled in STM32CubeIDE
  * flash   - STM32_Programmer_CLI (ST-Link over SWD, or USB DFU)
  * serial  - pyserial (ST-Link VCP, USB-UART adapter, or the HC-05 COM port)

Registered in the project's .mcp.json as server "stm32".

Tool locations are auto-detected from PATH and the STM32CubeIDE install. They
can be pinned with environment variables when auto-detection picks wrong:

    STM32_GCC_BIN          directory holding arm-none-eabi-gcc
    STM32_PROGRAMMER_CLI   full path to STM32_Programmer_CLI
    STM32_CMAKE, STM32_NINJA

Never print to stdout here: stdout carries the MCP protocol.
"""

from __future__ import annotations

import glob
import os
import shutil
import subprocess
import sys
import threading
import time
from pathlib import Path

try:  # mcp >= 2
    from mcp.server.mcpserver import MCPServer as _Server
except ImportError:  # mcp 1.x
    from mcp.server.fastmcp import FastMCP as _Server

PROJECT_ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(Path(__file__).resolve().parent))   # mm_link (link protocol)
EXE = ".exe" if os.name == "nt" else ""
OUTPUT_TAIL = 6000  # characters of tool output returned to the caller

mcp = _Server("stm32")


# --------------------------------------------------------------------------
# Tool discovery
# --------------------------------------------------------------------------
def _cube_ide_plugin_dirs() -> list[str]:
    roots = [
        "C:/ST/STM32CubeIDE_*/STM32CubeIDE/plugins",
        "C:/ST/STM32CubeIDE*/plugins",
        "/opt/st/stm32cubeide_*/plugins",
        "/Applications/STM32CubeIDE.app/Contents/Eclipse/plugins",
    ]
    out: list[str] = []
    for r in roots:
        out += glob.glob(r)
    return sorted(out, reverse=True)  # newest install first


def _works(path: str) -> bool:
    """True if `<path> --version` runs cleanly (a cmake on PATH can be a broken install).

    A cmake that has lost its Modules directory still exits 0, so the output is
    checked as well.
    """
    try:
        r = subprocess.run([path, "--version"], stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                           stderr=subprocess.STDOUT, timeout=20)
        return r.returncode == 0 and b"Error" not in r.stdout
    except (OSError, subprocess.TimeoutExpired):
        return False


def _find(exe: str, env: str | None, plugin_glob: str | None, extra: tuple[str, ...] = (),
          check: bool = False) -> str | None:
    """Locate an executable: env override, then PATH, then known install dirs.

    With check=True a candidate is only accepted if it actually runs.
    """
    name = exe + EXE
    cands: list[str] = []
    if env and os.environ.get(env):
        p = Path(os.environ[env])
        cand = p / name if p.is_dir() else p
        if cand.is_file():
            cands.append(str(cand))
    hit = shutil.which(exe)
    if hit:
        cands.append(hit)
    if plugin_glob:
        for plugins in _cube_ide_plugin_dirs():
            cands += sorted(glob.glob(f"{plugins}/{plugin_glob}/tools/bin/{name}"), reverse=True)
    for pattern in extra:
        cands += sorted(glob.glob(pattern), reverse=True)
    for c in cands:
        if not check or _works(c):
            return c
    return None


def _tools() -> dict[str, str | None]:
    return {
        "arm-none-eabi-gcc": _find("arm-none-eabi-gcc", "STM32_GCC_BIN", "*gnu-tools-for-stm32*"),
        "STM32_Programmer_CLI": _find(
            "STM32_Programmer_CLI",
            "STM32_PROGRAMMER_CLI",
            "*cubeprogrammer*",
            ("C:/Program Files/STMicroelectronics/STM32Cube/STM32CubeProgrammer/bin/STM32_Programmer_CLI.exe",),
        ),
        "openocd": _find("openocd", None, "*externaltools.openocd*"),
        "cmake": _find("cmake", "STM32_CMAKE", "*externaltools.cmake*", check=True),
        "ninja": _find("ninja", "STM32_NINJA", "*externaltools.ninja*", check=True),
        "st-flash": _find("st-flash", None, None),
        "platformio": _find("pio", None, None),
    }


def _run(cmd: list[str], cwd: Path | None = None, timeout: int = 600, env: dict | None = None) -> tuple[int, str]:
    try:
        r = subprocess.run(
            cmd,
            cwd=str(cwd) if cwd else None,
            env=env,
            stdin=subprocess.DEVNULL,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            timeout=timeout,
        )
        return r.returncode, r.stdout.decode("utf-8", "replace")
    except subprocess.TimeoutExpired as e:
        return 124, (e.stdout or b"").decode("utf-8", "replace") + f"\n[timed out after {timeout}s]"
    except OSError as e:
        return 127, f"could not start {cmd[0]}: {e}"


def _tail(text: str, n: int = OUTPUT_TAIL) -> str:
    text = text.replace("\r\n", "\n")
    return text if len(text) <= n else "[... output truncated ...]\n" + text[-n:]


def _resolve(path: str) -> Path:
    p = Path(path)
    return p if p.is_absolute() else PROJECT_ROOT / p


def _need(name: str) -> str:
    p = _tools()[name]
    if not p:
        raise RuntimeError(f"{name} was not found. Install it or set its environment override (see server docstring).")
    return p


# --------------------------------------------------------------------------
# Build / flash tools
# --------------------------------------------------------------------------
@mcp.tool()
def stm32_detect_tools() -> dict:
    """Report which STM32 build/flash tools were found on this machine and where."""
    found = _tools()
    out: dict = {"project_root": str(PROJECT_ROOT), "tools": found}
    gcc = found["arm-none-eabi-gcc"]
    if gcc:
        _, v = _run([gcc, "--version"], timeout=20)
        out["gcc_version"] = v.splitlines()[0] if v else ""
    return out


@mcp.tool()
def stm32_list_probes() -> dict:
    """List connected ST-Link / J-Link probes and STM32 devices in USB DFU mode."""
    code, text = _run([_need("STM32_Programmer_CLI"), "-l"], timeout=60)
    lower = text.lower()
    return {
        "exit_code": code,
        "stlink_connected": "st-link probe" in lower or ("stlink interface" in lower and "no st-link detected" not in lower),
        "dfu_connected": "dfu interface" in lower and "no stm32 device in dfu mode" not in lower,
        "output": _tail(text, 3000),
    }


@mcp.tool()
def stm32_build(project_dir: str = "firmware", build_type: str = "Release", clean: bool = False, target: str = "") -> dict:
    """Configure (CMake + Ninja) and build the firmware with arm-none-eabi-gcc.

    project_dir: folder holding CMakeLists.txt, relative to the repo root.
    build_type:  Release | Debug | RelWithDebInfo | MinSizeRel.
    clean:       delete the build directory first.
    target:      optional CMake target; empty builds everything.
    Returns the build log tail and the paths/sizes of the produced images.
    """
    src = _resolve(project_dir)
    if not (src / "CMakeLists.txt").is_file():
        raise RuntimeError(f"no CMakeLists.txt in {src}")
    gcc, cmake, ninja = _need("arm-none-eabi-gcc"), _need("cmake"), _need("ninja")
    gcc_bin = str(Path(gcc).parent)
    build = src / "build" / build_type
    if clean and build.exists():
        shutil.rmtree(build)
    build.mkdir(parents=True, exist_ok=True)

    env = dict(os.environ)
    env["PATH"] = gcc_bin + os.pathsep + str(Path(ninja).parent) + os.pathsep + env.get("PATH", "")

    cfg = [cmake, "-S", str(src), "-B", str(build), "-G", "Ninja", f"-DCMAKE_MAKE_PROGRAM={ninja}",
           f"-DCMAKE_BUILD_TYPE={build_type}", f"-DARM_TOOLCHAIN_BIN={gcc_bin}"]
    toolchain = src / "cmake" / "arm-none-eabi.cmake"
    if toolchain.is_file():
        cfg.append(f"-DCMAKE_TOOLCHAIN_FILE={toolchain}")
    code, log = _run(cfg, cwd=src, env=env)
    if code != 0:
        return {"ok": False, "stage": "configure", "exit_code": code, "output": _tail(log)}

    cmd = [cmake, "--build", str(build)]
    if target:
        cmd += ["--target", target]
    code, blog = _run(cmd, cwd=src, env=env, timeout=1200)
    result: dict = {"ok": code == 0, "stage": "build", "exit_code": code, "build_dir": str(build), "output": _tail(blog)}
    if code == 0:
        images = [p for ext in ("*.elf", "*.hex", "*.bin") for p in build.glob(ext)]
        result["artifacts"] = {p.name: {"path": str(p), "bytes": p.stat().st_size} for p in images}
        size = Path(gcc_bin) / ("arm-none-eabi-size" + EXE)
        elfs = [p for p in images if p.suffix == ".elf"]
        if size.is_file() and elfs:
            _, s = _run([str(size), str(elfs[0])], timeout=30)
            result["size"] = s.strip()
    return result


@mcp.tool()
def stm32_flash(file: str, interface: str = "swd", address: str = "0x08000000", verify: bool = True, reset: bool = True) -> dict:
    """Write a firmware image to the MCU. This overwrites the chip's flash.

    file:      .elf, .hex or .bin (relative paths are resolved from the repo root).
    interface: "swd" (ST-Link) or "dfu" (hold BOOT0, tap NRST, connect USB-C).
    address:   load address, only used for .bin images.
    """
    image = _resolve(file)
    if not image.is_file():
        raise RuntimeError(f"image not found: {image}")
    if interface not in ("swd", "dfu"):
        raise RuntimeError('interface must be "swd" or "dfu"')
    cli = _need("STM32_Programmer_CLI")
    connect = ["-c", "port=SWD", "mode=UR", "reset=HWrst"] if interface == "swd" else ["-c", "port=USB1"]
    cmd = [cli, *connect, "-w", str(image)]
    if image.suffix.lower() == ".bin":
        cmd.append(address)
    if verify:
        cmd.append("-v")
    if reset:
        cmd += ["-rst"] if interface == "swd" else ["-s", address]
    code, text = _run(cmd, timeout=180)
    return {"ok": code == 0, "exit_code": code, "image": str(image), "interface": interface, "output": _tail(text, 4000)}


@mcp.tool()
def stm32_reset() -> dict:
    """Hardware-reset the MCU through the ST-Link without reprogramming it."""
    code, text = _run([_need("STM32_Programmer_CLI"), "-c", "port=SWD", "mode=UR", "-rst"], timeout=60)
    return {"ok": code == 0, "exit_code": code, "output": _tail(text, 2000)}


# --------------------------------------------------------------------------
# Serial tools
# --------------------------------------------------------------------------
class _Serial:
    """One open port with a background reader, so nothing is lost between calls."""

    def __init__(self) -> None:
        self.port = None
        self.buf = bytearray()
        self.lock = threading.Lock()
        self.thread: threading.Thread | None = None
        self.stop = threading.Event()
        self.error = ""

    def open(self, port: str, baud: int) -> None:
        import serial

        self.close()
        self.port = serial.Serial(port, baud, timeout=0.05)
        self.buf.clear()
        self.error = ""
        self.stop.clear()
        self.thread = threading.Thread(target=self._pump, daemon=True)
        self.thread.start()

    def _pump(self) -> None:
        while not self.stop.is_set():
            try:
                data = self.port.read(4096)
            except Exception as e:  # port unplugged, etc.
                self.error = str(e)
                return
            if data:
                with self.lock:
                    self.buf += data
                    if len(self.buf) > 1_000_000:  # keep the newest megabyte
                        del self.buf[: len(self.buf) - 1_000_000]

    def close(self) -> None:
        self.stop.set()
        if self.thread:
            self.thread.join(timeout=1.0)
            self.thread = None
        if self.port:
            try:
                self.port.close()
            finally:
                self.port = None


_serial = _Serial()


@mcp.tool()
def serial_list_ports() -> list[dict]:
    """List serial (COM) ports: ST-Link VCP, USB-UART adapters, Bluetooth SPP."""
    from serial.tools import list_ports

    return [
        {"port": p.device, "description": p.description, "hwid": p.hwid, "manufacturer": p.manufacturer}
        for p in list_ports.comports()
    ]


@mcp.tool()
def serial_connect(port: str, baudrate: int = 115200) -> dict:
    """Open a serial port (closing any port this server already has open)."""
    _serial.open(port, baudrate)
    return {"ok": True, "port": port, "baudrate": baudrate}


@mcp.tool()
def serial_read(timeout_s: float = 1.0, max_bytes: int = 8000, until: str = "") -> dict:
    """Return text received since the last read.

    Waits up to timeout_s for data; returns early once `until` appears.
    """
    if not _serial.port:
        raise RuntimeError("no serial port open - call serial_connect first")
    deadline = time.monotonic() + max(0.0, timeout_s)
    marker = until.encode() if until else None
    while time.monotonic() < deadline:
        with _serial.lock:
            if marker and marker in _serial.buf:
                break
        if _serial.error:
            break
        time.sleep(0.02)
    with _serial.lock:
        data = bytes(_serial.buf[:max_bytes])
        del _serial.buf[:max_bytes]
        pending = len(_serial.buf)
    return {"text": data.decode("utf-8", "replace"), "bytes": len(data), "pending_bytes": pending, "error": _serial.error}


@mcp.tool()
def serial_write(data: str, append_newline: bool = False) -> dict:
    """Send raw text to the open serial port (e.g. the W/A/S/D/space drive keys).

    For '$' commands prefer link_command, which adds the checksum and waits for the reply."""
    if not _serial.port:
        raise RuntimeError("no serial port open - call serial_connect first")
    payload = data.encode() + (b"\n" if append_newline else b"")
    return {"ok": True, "bytes": _serial.port.write(payload)}


def _take_until(predicate, timeout_s: float) -> tuple[list[str], str | None]:
    """Consume complete lines from the reader buffer until predicate(line) or timeout."""
    deadline = time.monotonic() + max(0.0, timeout_s)
    seen: list[str] = []
    while True:
        with _serial.lock:
            nl = _serial.buf.find(b"\n")
            raw = None
            if nl >= 0:
                raw = bytes(_serial.buf[:nl])
                del _serial.buf[: nl + 1]
        if raw is not None:
            line = raw.decode("utf-8", "replace").strip()
            seen.append(line)
            if predicate(line):
                return seen, line
            continue
        if time.monotonic() >= deadline or _serial.error:
            return seen, None
        time.sleep(0.01)


@mcp.tool()
def link_command(command: str, timeout_s: float = 1.5) -> dict:
    """Send a checksummed ground-station command and wait for its $ACK/$NAK.

    command: e.g. "PING", "GET", "GET,KP", "SET,KP,0.05", "TLM,50", "CAL,LINE",
             "STAT", "STOP" (also "set kp 0.05"). The '$' and checksum are added.
    Returns the reply plus every other line (telemetry, '#' events, $P values)
    that arrived meanwhile. Protocol: docs/TELEMETRY_PROTOCOL.md.
    """
    import mm_link

    if not _serial.port:
        raise RuntimeError("no serial port open - call serial_connect first")
    body = mm_link.normalize_command(command)
    name = body.split(",", 1)[0]
    _serial.port.write(mm_link.frame(body))

    def is_reply(line: str) -> bool:
        s = mm_link.parse(line)
        return bool(s and s.checksum_ok and s.tag in ("ACK", "NAK") and s.values.get("cmd") == name)

    seen, reply = _take_until(is_reply, timeout_s)
    params = {}
    for line in seen:
        s = mm_link.parse(line)
        if s and s.checksum_ok and s.tag == "P" and s.values:
            params[s.values["name"]] = s.values["value"]
    return {
        "sent": f"${body}",
        "reply": reply,
        "ok": bool(reply and reply.startswith("$ACK")),
        "params": params,
        "events": [x for x in seen if x.startswith("#")],
        "other_lines": len(seen) - (1 if reply else 0),
    }


@mcp.tool()
def link_snapshot(timeout_s: float = 1.5) -> dict:
    """Decode the telemetry stream: the newest $T state frame and $L loop stats.

    Drains what has arrived (waiting up to timeout_s for a $L, which comes once
    per second), and reports '#' events, $O obstacle hits and checksum errors.
    """
    import mm_link

    if not _serial.port:
        raise RuntimeError("no serial port open - call serial_connect first")
    last = {"T": None, "L": None}
    events, obstacles, bad, n_t = [], [], 0, 0

    def take(line: str) -> None:
        nonlocal bad, n_t
        s = mm_link.parse(line)
        if s is None:
            if line.startswith("#"):
                events.append(line)
        elif not s.checksum_ok:
            bad += 1
        elif s.tag in last and s.values:
            last[s.tag] = s.values
            n_t += s.tag == "T"
        elif s.tag == "O" and s.values:
            obstacles.append(s.values)

    def take_until_both(line: str) -> bool:
        take(line)
        return last["L"] is not None and last["T"] is not None

    def take_all(line: str) -> bool:
        take(line)
        return False

    _take_until(take_until_both, timeout_s)   # wait (bounded) for at least one of each
    _take_until(take_all, 0.0)                # then drain the rest, so "newest" really is
    loop = last["L"]
    return {
        "telemetry": last["T"],
        "loop": loop,
        "loop_within_budget": None if loop is None else
        (loop["max_us"] < mm_link.LOOP_BUDGET_US and loop["overruns"] == 0),
        "t_frames": n_t,
        "bad_checksums": bad,
        "events": events,
        "obstacles": obstacles,
    }


@mcp.tool()
def serial_disconnect() -> dict:
    """Close the serial port."""
    _serial.close()
    return {"ok": True}


if __name__ == "__main__":
    mcp.run()

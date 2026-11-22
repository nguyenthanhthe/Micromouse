"""Automated link verification for the Mircomouse ground station.

Offline (no robot): checks mm_link against the same vectors the firmware's
host test uses (tools/test_link.c), so the PC and robot sides agree.

On the robot (ARMED, wheels free or on the floor - nothing moves):
  1. PING round trip                     5. $TLM rate and checksum error rate
  2. bad checksum -> NAK CSUM            6. $T field count and value sanity
  3. unknown command -> NAK UNKNOWN      7. $L loop budget (max < 350 us, 0 overruns)
  4. GET all / SET round trip / range    8. telemetry rate restored

Usage:
  python -X utf8 firmware/tools/link_selftest.py --offline
  python -X utf8 firmware/tools/link_selftest.py --port COM5 [--hz 50] [--seconds 3] [--json]
Exit code 0 = every check passed.
"""

from __future__ import annotations

import argparse
import json
import math
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import mm_link  # noqa: E402


class Report:
    def __init__(self) -> None:
        self.results: list[dict] = []

    def check(self, name: str, ok: bool, detail: str = "", warn: bool = False) -> bool:
        status = "PASS" if ok else ("WARN" if warn else "FAIL")
        self.results.append({"check": name, "status": status, "detail": detail})
        print(f"  [{status}] {name}{' - ' + detail if detail else ''}")
        return ok

    @property
    def failed(self) -> int:
        return sum(r["status"] == "FAIL" for r in self.results)


# --------------------------------------------------------------------------
def offline(rep: Report) -> None:
    print("Offline protocol checks (mm_link vs firmware vectors)")
    vec = {"PING": 0x10, "SET,KP,0.05": 0x42, "GET": 0x56, "TLM,50": 0x7C, "STOP": 0x18,
           "ACK,PING,1234": 0x5D, "T,1,2,3": 0x48, "set,KP,0.05": 0x62, "tlm,50": 0x5C}
    for body, cs in vec.items():
        rep.check(f"checksum {body}", mm_link.checksum(body) == cs, f"{mm_link.checksum(body):02X} vs {cs:02X}")

    rep.check("frame", mm_link.frame("SET,KP,0.05") == b"$SET,KP,0.05*42\n")
    rep.check("normalize spaces", mm_link.normalize_command("set kp 0.05") == "SET,KP,0.05")
    rep.check("normalize framed", mm_link.normalize_command("$SET,KP,0.05*42") == "SET,KP,0.05")

    # Exactly what lenh_chu_gui() emits on the robot (verified in test_link.c).
    s = mm_link.parse("$ACK,PING,1234*5D")
    rep.check("parse ACK", s is not None and s.checksum_ok and s.values == {"cmd": "PING", "args": ["1234"]})
    rep.check("parse bad checksum", not mm_link.parse("$ACK,PING,1234*5E").checksum_ok)
    rep.check("parse missing checksum", not mm_link.parse("$ACK,PING,1234").checksum_ok)
    rep.check("text line ignored", mm_link.parse("# ARMED: calibrating") is None)

    body = "T,123456,2,1500,-250,9000,280,300,275,301,4200,-12,65535,812,640,65535,3100,2950,0"
    t = mm_link.parse(mm_link.frame(body).decode().strip())
    v = t.values if t else {}
    rep.check("decode T", bool(v) and v["state_name"] == "RUN" and v["xte_mm"] == -12 and v["tof"][0] == mm_link.TOF_NONE
              and v["th_deg"] == 90.0 and v["guard_name"] == "CLEAR", str(v.get("state_name")))
    body = "L,5000,18,11,0,0,412,187,0,7810,0,50"
    lv = mm_link.parse(mm_link.frame(body).decode().strip()).values
    rep.check("decode L", lv.get("max_us") == 18 and lv.get("bus_pm") == 412 and lv.get("tlm_hz") == 50)
    p = mm_link.parse(mm_link.frame("P,KP,0.04500").decode().strip()).values
    rep.check("decode P", p == {"name": "KP", "value": 0.045})
    short = mm_link.parse(mm_link.frame("T,1,2,3").decode().strip())
    rep.check("short T is not decoded", short.checksum_ok and short.values == {})


# --------------------------------------------------------------------------
def on_robot(rep: Report, link: mm_link.Link, hz: int, seconds: float) -> None:
    print("Robot link checks")

    t0 = time.monotonic()
    ack, _ = link.command("PING")
    rtt = (time.monotonic() - t0) * 1000.0
    if not rep.check("PING", ack is not None and ack.tag == "ACK", f"round trip {rtt:.0f} ms"):
        rep.check("robot answering", False, "no $ACK,PING - wrong port, robot off, or old firmware")
        return
    rep.check("PING latency < 250 ms", rtt < 250.0, f"{rtt:.0f} ms", warn=True)

    link.send_raw(b"$PING*00\n")
    nak = link.wait_for("NAK", 1.5)
    rep.check("bad checksum rejected", nak is not None and nak.values.get("args") == ["CSUM"])

    nak, _ = link.command("FROB")
    rep.check("unknown command", nak is not None and nak.tag == "NAK" and nak.values.get("args") == ["UNKNOWN"])

    ack, lines = link.command("GET", timeout=3.0)
    params = {}
    for line in lines:
        s = mm_link.parse(line)
        if s and s.checksum_ok and s.tag == "P" and s.values:
            params[s.values["name"]] = s.values["value"]
    expected = int(ack.values["args"][0]) if ack is not None and ack.tag == "ACK" and ack.values["args"] else -1
    rep.check("GET all", expected > 0 and len(params) == expected, f"{len(params)} of {expected}: {sorted(params)}")

    # SET the current value back (no behaviour change), then an out-of-range one.
    if "MAN_V" in params:
        val = params["MAN_V"]
        ack, lines = link.command(f"SET,MAN_V,{val:.5f}")
        if ack is not None and ack.tag == "NAK" and ack.values["args"] in (["LOCKED"], ["STATE"]):
            rep.check("SET round trip", True, f"skipped: {ack.values['args'][0]} (competition mode or not ARMED)",
                      warn=True)
        else:
            echoed = [mm_link.parse(x).values for x in lines if x.startswith("$P,")]
            rep.check("SET round trip", ack is not None and ack.tag == "ACK" and echoed
                      and math.isclose(echoed[-1]["value"], val, abs_tol=1e-4), f"MAN_V = {val}")
            nak, _ = link.command("SET,MAN_V,999")
            rep.check("SET range check", nak is not None and nak.values.get("args") == ["RANGE"])

    # Telemetry stream.
    ack, _ = link.command(f"TLM,{hz}")
    rep.check(f"TLM {hz}", ack is not None and ack.tag == "ACK")
    bad0 = link.bad_checksums
    n_t, n_l, last_l, short_t = 0, 0, None, 0
    t_first = t_last = None
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        line = link.readline(0.5)
        s = mm_link.parse(line) if line else None
        if not s or not s.checksum_ok:
            continue
        if s.tag == "T":
            if not s.values:
                short_t += 1
                continue
            n_t += 1
            t_first = s.values["t_ms"] if t_first is None else t_first
            t_last = s.values["t_ms"]
        elif s.tag == "L" and s.values:
            n_l += 1
            last_l = s.values
    span = (t_last - t_first) / 1000.0 if n_t > 1 else 0.0
    rate = (n_t - 1) / span if span > 0 else 0.0
    bad = link.bad_checksums - bad0
    rep.check(f"$T rate ~{hz} Hz", hz == 0 or abs(rate - hz) <= 0.1 * hz, f"{rate:.1f} Hz from robot timestamps, {n_t} frames")
    rep.check("$T field count", short_t == 0, f"{short_t} short frames")
    rep.check("checksum error rate < 1%", n_t == 0 or bad / max(1, n_t) < 0.01, f"{bad} bad of {n_t + bad}")

    if last_l is None:
        rep.check("$L received", False, "no loop-stats sentence in the window")
    else:
        rep.check("$L received", True, json.dumps(last_l))
        rep.check(f"control tick max < {mm_link.LOOP_BUDGET_US} us", last_l["max_us"] < mm_link.LOOP_BUDGET_US,
                  f"max {last_l['max_us']} us, avg {last_l['avg_us']} us")
        rep.check("no tick overruns / budget misses", last_l["overruns"] == 0 and last_l["over_budget"] == 0,
                  f"overruns {last_l['overruns']}, over budget {last_l['over_budget']}")
        rep.check("I2C bus load", True, f"{last_l['bus_pm'] / 10:.1f}% busy, ToF {last_l['tof_hz']} samples/s")
        rep.check("no UART TX drops", last_l["tx_drop"] == 0, f"{last_l['tx_drop']} bytes", warn=True)


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--offline", action="store_true", help="protocol checks only, no robot")
    ap.add_argument("--port", default="", help="COM port of the HM-10 / USB-UART")
    ap.add_argument("--baud", type=int, default=9600)
    ap.add_argument("--hz", type=int, default=50, help="telemetry rate to test (0..100)")
    ap.add_argument("--seconds", type=float, default=3.0, help="telemetry measurement window")
    ap.add_argument("--json", action="store_true", help="print a JSON summary at the end")
    args = ap.parse_args(argv)

    rep = Report()
    offline(rep)
    if not args.offline:
        if not args.port:
            print("--port is required unless --offline")
            return 2
        import serial

        with serial.Serial(args.port, args.baud, timeout=0.05) as ser:
            ser.reset_input_buffer()
            link = mm_link.Link(ser)
            try:
                on_robot(rep, link, args.hz, args.seconds)
            finally:
                link.send(f"TLM,{50}")   # leave the default rate behind

    print(f"\n{len(rep.results) - rep.failed} passed, {rep.failed} failed")
    if args.json:
        print(json.dumps({"failed": rep.failed, "results": rep.results}, indent=1))
    return 1 if rep.failed else 0


if __name__ == "__main__":
    sys.exit(main())

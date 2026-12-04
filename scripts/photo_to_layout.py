"""Offline photo-to-layout digitizer & validator for the 180x120 cm UET Micromouse arena.

Supports both agent-assisted CLI workflows (warp -> inspect -> verify) and 100% offline
interactive clicking on exam day (no internet required).

Subcommands:
    check  --layout <json>
        Validate arena bounds, U-void clearance, cube non-overlap, and O4/O5 candidates.

    warp   <photo> --corners x0,y0 x1,y1 x2,y2 x3,y3 --out <warped.png>
        Perspective-rectify photo using the 4 outer inner-tape corners in order:
        BL (0,0), BR (180,0), TR (180,120), TL (0,120) -> 1800x1200 px (10 px/cm)
        with a 10 cm coordinate grid and 5 cm ticks.

    verify <photo_or_warped> --layout <json> [--corners ...] --out <overlay.png>
        Validate layout JSON and render 10x10 cm static (#1..N) + candidate (?1..M)
        boxes directly onto the rectified 180x120 cm photo for visual confirmation.

    edit   <photo> --out <layout.json> [--base sim/layouts/official_2026-10-12.json]
        Interactive offline GUI: click 4 arena corners, then click/drag-place cubes
        directly on the rectified photo, validate, and export JSON + overlay PNG.
"""

from __future__ import annotations

import argparse
import json
import math
import sys
from pathlib import Path
from typing import Sequence

import cv2
import numpy as np

ARENA_W_CM = 180.0
ARENA_H_CM = 120.0
PX_PER_CM = 10
WARP_W = int(ARENA_W_CM * PX_PER_CM)   # 1800 px
WARP_H = int(ARENA_H_CM * PX_PER_CM)   # 1200 px
CUBE_HALF_CM = 5.0
UVOID_X0, UVOID_X1 = 60.0, 120.0
UVOID_Y0, UVOID_Y1 = 0.0, 60.0

CORNER_LABELS = [
    "1/4: Goc DUOI-TRAI mep trong bang dinh (0, 0)",
    "2/4: Goc DUOI-PHAI mep trong bang dinh (180, 0)",
    "3/4: Goc TREN-PHAI mep trong bang dinh (180, 120)",
    "4/4: Goc TREN-TRAI mep trong bang dinh (0, 120)",
]


def cm_to_px(x_cm: float, y_cm: float) -> tuple[float, float]:
    """Arena cm (origin bottom-left, +Y up) -> rectified image pixels (+Y down)."""
    return x_cm * PX_PER_CM, (ARENA_H_CM - y_cm) * PX_PER_CM


def px_to_cm(u_px: float, v_px: float) -> tuple[float, float]:
    """Rectified image pixels (+Y down) -> arena cm (origin bottom-left, +Y up)."""
    return u_px / PX_PER_CM, ARENA_H_CM - (v_px / PX_PER_CM)


def parse_corners(raw: Sequence[str]) -> np.ndarray:
    if len(raw) != 4:
        raise ValueError(f"Expected exactly 4 corners (BL BR TR TL), got {len(raw)}")
    pts = []
    for item in raw:
        parts = item.replace(";", ",").split(",")
        if len(parts) != 2:
            raise ValueError(f"Invalid corner '{item}'; expected 'x,y'")
        pts.append([float(parts[0].strip()), float(parts[1].strip())])
    return np.asarray(pts, dtype=np.float32)


def compute_homography(corners_px: np.ndarray) -> np.ndarray:
    """Compute perspective matrix mapping 4 photo corners (BL, BR, TR, TL) to WARP_W x WARP_H."""
    src = np.asarray(corners_px, dtype=np.float32).reshape(4, 2)
    dst = np.asarray([
        cm_to_px(0.0, 0.0),
        cm_to_px(ARENA_W_CM, 0.0),
        cm_to_px(ARENA_W_CM, ARENA_H_CM),
        cm_to_px(0.0, ARENA_H_CM),
    ], dtype=np.float32)
    return cv2.getPerspectiveTransform(src, dst)


def warp_arena_image(img_bgr: np.ndarray, corners_px: np.ndarray) -> np.ndarray:
    H = compute_homography(corners_px)
    return cv2.warpPerspective(img_bgr, H, (WARP_W, WARP_H), flags=cv2.INTER_LINEAR)


def photo_pt_to_cm(H: np.ndarray, u_px: float, v_px: float) -> tuple[float, float]:
    vec = np.array([[[u_px, v_px]]], dtype=np.float32)
    warped = cv2.perspectiveTransform(vec, H)[0, 0]
    return px_to_cm(float(warped[0]), float(warped[1]))


def draw_grid_overlay(img_bgr: np.ndarray) -> np.ndarray:
    """Return a copy of a WARP_W x WARP_H image with 10 cm grid, 5 cm ticks, and U-void outline."""
    out = img_bgr.copy()
    # 5 cm minor lines (subtle)
    for x in range(5, int(ARENA_W_CM), 5):
        u = int(round(x * PX_PER_CM))
        major = (x % 10 == 0)
        color = (220, 220, 220) if major else (175, 175, 175)
        thick = 1
        cv2.line(out, (u, 0), (u, WARP_H - 1), color, thick)
        if major:
            cv2.putText(out, str(x), (u + 2, WARP_H - 8), cv2.FONT_HERSHEY_SIMPLEX, 0.45, (30, 30, 220), 1, cv2.LINE_AA)
            cv2.putText(out, str(x), (u + 2, 16), cv2.FONT_HERSHEY_SIMPLEX, 0.45, (30, 30, 220), 1, cv2.LINE_AA)
    for y in range(5, int(ARENA_H_CM), 5):
        _, v = cm_to_px(0.0, float(y))
        vi = int(round(v))
        major = (y % 10 == 0)
        color = (220, 220, 220) if major else (175, 175, 175)
        cv2.line(out, (0, vi), (WARP_W - 1, vi), color, 1)
        if major:
            cv2.putText(out, str(y), (4, vi - 4), cv2.FONT_HERSHEY_SIMPLEX, 0.45, (30, 30, 220), 1, cv2.LINE_AA)
            cv2.putText(out, str(y), (WARP_W - 34, vi - 4), cv2.FONT_HERSHEY_SIMPLEX, 0.45, (30, 30, 220), 1, cv2.LINE_AA)

    # Outer border + U-void forbidden box + 60 cm tile dividers
    cv2.rectangle(out, (0, 0), (WARP_W - 1, WARP_H - 1), (0, 0, 255), 2)
    u0, v1 = cm_to_px(UVOID_X0, UVOID_Y1)
    u1, v0 = cm_to_px(UVOID_X1, UVOID_Y0)
    cv2.rectangle(out, (int(u0), int(v1)), (int(u1), int(v0)), (0, 0, 255), 3)
    cv2.putText(out, "VUNG CAM U-VOID (60..120, 0..60)", (int(u0) + 60, int(v1) + 40),
                cv2.FONT_HERSHEY_SIMPLEX, 0.7, (0, 0, 255), 2, cv2.LINE_AA)
    # Start & Finish banners
    cv2.putText(out, "START y=0 (x 0..60)", (150, WARP_H - 28), cv2.FONT_HERSHEY_SIMPLEX, 0.65, (0, 150, 0), 2, cv2.LINE_AA)
    cv2.putText(out, "FINISH y=0 (x 120..180)", (1320, WARP_H - 28), cv2.FONT_HERSHEY_SIMPLEX, 0.65, (0, 140, 255), 2, cv2.LINE_AA)
    return out


def _cube_in_uvoid(cx: float, cy: float) -> bool:
    return (cx + CUBE_HALF_CM > UVOID_X0 + 1e-6 and cx - CUBE_HALF_CM < UVOID_X1 - 1e-6 and
            cy + CUBE_HALF_CM > UVOID_Y0 + 1e-6 and cy - CUBE_HALF_CM < UVOID_Y1 - 1e-6)


def validate_layout_dict(data: dict) -> list[str]:
    """Validate an arena layout JSON dict. Returns a list of human-readable error strings."""
    errors: list[str] = []
    if not isinstance(data, dict):
        return ["Root JSON phai la object."]

    statics = data.get("static_obstacles")
    if not isinstance(statics, list) or len(statics) == 0:
        errors.append("Thieu danh sach static_obstacles (hoac rong).")
        statics = []

    pts_static: list[tuple[float, float]] = []
    for idx, ob in enumerate(statics, start=1):
        if not isinstance(ob, dict) or "x" not in ob or "y" not in ob:
            errors.append(f"Khoi tinh #{idx} thieu truong x/y.")
            continue
        x, y = float(ob["x"]), float(ob["y"])
        if not (math.isfinite(x) and math.isfinite(y)):
            errors.append(f"Khoi tinh #{idx} co toa do NaN/Inf.")
            continue
        if x < CUBE_HALF_CM - 0.1 or x > ARENA_W_CM - CUBE_HALF_CM + 0.1 or \
           y < CUBE_HALF_CM - 0.1 or y > ARENA_H_CM - CUBE_HALF_CM + 0.1:
            errors.append(f"Khoi tinh #{idx} ({x:.1f}, {y:.1f}) tran ra ngoai bien 180x120 cm.")
        if _cube_in_uvoid(x, y):
            errors.append(f"Khoi tinh #{idx} ({x:.1f}, {y:.1f}) de vao vung cam giua chu U (60..120, 0..60).")
        pts_static.append((x, y))

    for i in range(len(pts_static)):
        for j in range(i + 1, len(pts_static)):
            dx = abs(pts_static[i][0] - pts_static[j][0])
            dy = abs(pts_static[i][1] - pts_static[j][1])
            if dx < 9.5 and dy < 9.5:
                errors.append(
                    f"Khoi tinh #{i+1} {pts_static[i]} va #{j+1} {pts_static[j]} chong len nhau (< 10 cm)."
                )

    cands = data.get("random_candidates", [])
    if not isinstance(cands, list):
        errors.append("random_candidates phai la mang [[x, y], ...].")
        cands = []
    for k, c in enumerate(cands, start=1):
        if not isinstance(c, (list, tuple)) or len(c) != 2:
            errors.append(f"Ung vien ?{k} sai dinh dang (can [x, y]).")
            continue
        cx, cy = float(c[0]), float(c[1])
        if not (math.isfinite(cx) and math.isfinite(cy)):
            errors.append(f"Ung vien ?{k} co toa do NaN/Inf.")
            continue
        if cx < 120.0 + CUBE_HALF_CM - 0.1 or cx > ARENA_W_CM - CUBE_HALF_CM + 0.1 or \
           cy < CUBE_HALF_CM - 0.1 or cy > ARENA_H_CM - CUBE_HALF_CM + 0.1:
            errors.append(f"Ung vien ?{k} ({cx:.1f}, {cy:.1f}) nam ngoai canh phai O4/O5 (x 125..175, y 5..115).")
        for idx, (sx, sy) in enumerate(pts_static, start=1):
            if abs(cx - sx) < 9.5 and abs(cy - sy) < 9.5:
                errors.append(f"Ung vien ?{k} ({cx:.1f}, {cy:.1f}) chong len khoi tinh #{idx} ({sx:.1f}, {sy:.1f}).")
    return errors


def draw_layout_overlay(warped_bgr: np.ndarray, data: dict) -> np.ndarray:
    """Draw grid + 10x10 cm static cubes + random candidates onto a WARP_W x WARP_H image."""
    out = draw_grid_overlay(warped_bgr)
    for idx, ob in enumerate(data.get("static_obstacles", []), start=1):
        cx, cy = float(ob["x"]), float(ob["y"])
        u0, v1 = cm_to_px(cx - CUBE_HALF_CM, cy + CUBE_HALF_CM)
        u1, v0 = cm_to_px(cx + CUBE_HALF_CM, cy - CUBE_HALF_CM)
        uc, vc = cm_to_px(cx, cy)
        cv2.rectangle(out, (int(round(u0)), int(round(v1))), (int(round(u1)), int(round(v0))), (255, 220, 0), 2)
        cv2.drawMarker(out, (int(round(uc)), int(round(vc))), (255, 220, 0), cv2.MARKER_CROSS, 14, 2)
        cv2.putText(out, f"#{idx} ({cx:.0f},{cy:.0f})", (int(round(u0)) + 4, int(round(v1)) + 20),
                    cv2.FONT_HERSHEY_SIMPLEX, 0.45, (255, 255, 0), 1, cv2.LINE_AA)
    for k, c in enumerate(data.get("random_candidates", []), start=1):
        cx, cy = float(c[0]), float(c[1])
        u0, v1 = cm_to_px(cx - CUBE_HALF_CM, cy + CUBE_HALF_CM)
        u1, v0 = cm_to_px(cx + CUBE_HALF_CM, cy - CUBE_HALF_CM)
        uc, vc = cm_to_px(cx, cy)
        cv2.rectangle(out, (int(round(u0)), int(round(v1))), (int(round(u1)), int(round(v0))), (0, 165, 255), 3)
        cv2.drawMarker(out, (int(round(uc)), int(round(vc))), (0, 165, 255), cv2.MARKER_TILTED_CROSS, 16, 2)
        cv2.putText(out, f"?{k} ({cx:.0f},{cy:.0f})", (int(round(u0)) + 4, int(round(v0)) - 8),
                    cv2.FONT_HERSHEY_SIMPLEX, 0.5, (0, 165, 255), 2, cv2.LINE_AA)
    return out


def build_layout_dict(
    name: str,
    statics: Sequence[tuple[float, float]],
    candidates: Sequence[tuple[float, float]],
    source_note: str,
) -> dict:
    return {
        "_source": source_note,
        "_coords": "cm; goc (0,0) = goc duoi-trai mep TRONG bang dinh; X sang phai, Y len tren.",
        "name": name,
        "static_obstacles": [{"x": round(float(x), 1), "y": round(float(y), 1)} for x, y in statics],
        "random_candidates_measured": True,
        "random_candidates": [[round(float(x), 1), round(float(y), 1)] for x, y in candidates],
    }


def run_interactive_edit(photo_path: Path, out_path: Path, base_path: Path | None, name: str) -> int:
    """Offline matplotlib interactive editor: pick 4 corners -> place/adjust cubes -> save JSON."""
    import matplotlib.patches as patches
    import matplotlib.pyplot as plt

    img_bgr = cv2.imread(str(photo_path))
    if img_bgr is None:
        print(f"[ERROR] Khong doc duoc anh: {photo_path}", file=sys.stderr)
        return 1
    img_rgb = cv2.cvtColor(img_bgr, cv2.COLOR_BGR2RGB)

    # --- Stage 1: Pick 4 arena corners ---
    corners: list[tuple[float, float]] = []
    fig, ax = plt.subplots(figsize=(12, 8))
    ax.imshow(img_rgb)

    def _redraw_corners():
        ax.clear()
        ax.imshow(img_rgb)
        for i, (u, v) in enumerate(corners):
            ax.plot(u, v, "ro", ms=8)
            ax.text(u + 8, v - 8, f"C{i+1}", color="yellow", fontsize=11, fontweight="bold")
        if len(corners) >= 2:
            xs = [p[0] for p in corners] + ([corners[0][0]] if len(corners) == 4 else [])
            ys = [p[1] for p in corners] + ([corners[0][1]] if len(corners) == 4 else [])
            ax.plot(xs, ys, "lime", lw=2)
        if len(corners) < 4:
            ax.set_title(f"{CORNER_LABELS[len(corners)]} | Chuot phai = Hoan tac")
        else:
            ax.set_title("Du 4 goc! Bam ENTER de duoi phang 180x120 cm (hoac chuot phai de sua)")
        fig.canvas.draw_idle()

    def _on_click_corner(ev):
        if ev.inaxes != ax:
            return
        if ev.button == 1 and len(corners) < 4:
            corners.append((float(ev.xdata), float(ev.ydata)))
            _redraw_corners()
        elif ev.button == 3 and corners:
            corners.pop()
            _redraw_corners()

    def _on_key_corner(ev):
        if ev.key in ("enter", "return") and len(corners) == 4:
            plt.close(fig)

    fig.canvas.mpl_connect("button_press_event", _on_click_corner)
    fig.canvas.mpl_connect("key_press_event", _on_key_corner)
    _redraw_corners()
    plt.show()

    if len(corners) != 4:
        print("[ABORT] Chua chon du 4 goc san.", file=sys.stderr)
        return 1

    warped_bgr = warp_arena_image(img_bgr, np.asarray(corners, dtype=np.float32))
    warped_rgb = cv2.cvtColor(warped_bgr, cv2.COLOR_BGR2RGB)

    # --- Stage 2: Place/edit 17 static cubes + 4 random candidates ---
    statics: list[tuple[float, float]] = []
    cands: list[tuple[float, float]] = []
    if base_path is not None and base_path.exists():
        base_data = json.loads(base_path.read_text(encoding="utf-8"))
        statics = [(float(o["x"]), float(o["y"])) for o in base_data.get("static_obstacles", [])]
        cands = [(float(c[0]), float(c[1])) for c in base_data.get("random_candidates", [])]

    state = {"snap_cm": 1.0, "saved": False}

    def _snap(val: float) -> float:
        step = state["snap_cm"]
        return round(val / step) * step

    fig2, ax2 = plt.subplots(figsize=(14, 9))

    def _redraw_cubes():
        ax2.clear()
        ax2.imshow(warped_rgb, extent=(0.0, ARENA_W_CM, 0.0, ARENA_H_CM), origin="upper")
        ax2.set_xlim(0.0, ARENA_W_CM)
        ax2.set_ylim(0.0, ARENA_H_CM)
        ax2.set_xticks(range(0, 181, 10))
        ax2.set_yticks(range(0, 121, 10))
        ax2.grid(color="white", alpha=0.35, lw=0.6)
        ax2.add_patch(patches.Rectangle((60, 0), 60, 60, fill=False, ec="red", lw=2.5))
        for idx, (cx, cy) in enumerate(statics, start=1):
            ax2.add_patch(patches.Rectangle((cx - 5, cy - 5), 10, 10, fill=False, ec="cyan", lw=2))
            ax2.plot(cx, cy, "+", color="cyan", ms=8)
            ax2.text(cx - 4.5, cy + 5.5, f"#{idx}", color="yellow", fontsize=8, fontweight="bold")
        for k, (cx, cy) in enumerate(cands, start=1):
            ax2.add_patch(patches.Rectangle((cx - 5, cy - 5), 10, 10, fill=False, ec="orange", lw=2, ls="--"))
            ax2.plot(cx, cy, "x", color="orange", ms=8)
            ax2.text(cx - 4.5, cy - 8.0, f"?{k}", color="orange", fontsize=9, fontweight="bold")
        ax2.set_title(
            f"Tinh={len(statics)} | Boc tham={len(cands)} | Snap={state['snap_cm']:.1f}cm | "
            "Trai: dat/doi tinh | Phai: dat/doi ? | d: xoa tinh | r: xoa ? | g: doi snap (1/5cm) | c: xoa het | s/Enter: LUU"
        )
        fig2.canvas.draw_idle()

    def _nearest(pts: list[tuple[float, float]], x: float, y: float) -> tuple[int, float]:
        if not pts:
            return -1, 1e9
        dists = [math.hypot(px - x, py - y) for px, py in pts]
        best = int(np.argmin(dists))
        return best, dists[best]

    def _on_click_cube(ev):
        if ev.inaxes != ax2 or ev.xdata is None or ev.ydata is None:
            return
        x = _snap(float(ev.xdata))
        y = _snap(float(ev.ydata))
        if ev.button == 1:
            idx, d = _nearest(statics, x, y)
            if idx >= 0 and d <= 9.0:
                statics[idx] = (x, y)
            else:
                statics.append((x, y))
        elif ev.button == 3:
            idx, d = _nearest(cands, x, y)
            if idx >= 0 and d <= 9.0:
                cands[idx] = (x, y)
            else:
                cands.append((x, y))
        _redraw_cubes()

    def _on_key_cube(ev):
        if ev.key == "g":
            state["snap_cm"] = 5.0 if state["snap_cm"] < 2.0 else 1.0
            _redraw_cubes()
        elif ev.key == "c":
            statics.clear()
            cands.clear()
            _redraw_cubes()
        elif ev.key in ("d", "backspace") and ev.xdata is not None and ev.ydata is not None:
            idx, d = _nearest(statics, float(ev.xdata), float(ev.ydata))
            if idx >= 0 and d <= 15.0:
                statics.pop(idx)
                _redraw_cubes()
        elif ev.key == "r" and ev.xdata is not None and ev.ydata is not None:
            idx, d = _nearest(cands, float(ev.xdata), float(ev.ydata))
            if idx >= 0 and d <= 15.0:
                cands.pop(idx)
                _redraw_cubes()
        elif ev.key in ("s", "enter", "return"):
            state["saved"] = True
            plt.close(fig2)

    fig2.canvas.mpl_connect("button_press_event", _on_click_cube)
    fig2.canvas.mpl_connect("key_press_event", _on_key_cube)
    _redraw_cubes()
    plt.show()

    if not state["saved"]:
        print("[ABORT] Dong cua so khong luu.", file=sys.stderr)
        return 1

    data = build_layout_dict(name, statics, cands, f"Digitized from {photo_path.name} via scripts/photo_to_layout.py")
    errs = validate_layout_dict(data)
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_text(json.dumps(data, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    overlay_path = out_path.with_name(out_path.stem + "_overlay.png")
    cv2.imwrite(str(overlay_path), draw_layout_overlay(warped_bgr, data))
    print(f"[OK] Da luu layout: {out_path}")
    print(f"[OK] Da luu anh kiem chung: {overlay_path}")
    if errs:
        print("[WARN] Phat hien loi hinh hoc trong layout:")
        for e in errs:
            print(f"  - {e}")
        return 1
    print(f"\nChay tiep de tao duong chinh cho firmware:\n  python firmware/tools/gen_golden_path.py --layout {out_path}\n"
          "  roi chep bang moi sang firmware/xe/du_lieu_duong_di.c (ten theo firmware/xe/BANG_DOI_TEN.md)")
    return 0


def main(argv: Sequence[str] | None = None) -> int:
    for s in (sys.stdout, sys.stderr):
        if hasattr(s, "reconfigure"):
            s.reconfigure(encoding="utf-8")

    ap = argparse.ArgumentParser(description="Offline photo-to-layout digitizer & validator (180x120 cm U-arena)")
    sub = ap.add_subparsers(dest="cmd", required=True)

    p_check = sub.add_parser("check", help="Validate an existing arena layout JSON")
    p_check.add_argument("--layout", required=True, type=Path)

    p_warp = sub.add_parser("warp", help="Rectify an arena photo from 4 corner pixels (BL BR TR TL)")
    p_warp.add_argument("photo", type=Path)
    p_warp.add_argument("--corners", nargs=4, required=True, metavar="X,Y")
    p_warp.add_argument("--out", required=True, type=Path)
    p_warp.add_argument("--no-grid", action="store_true", help="Save clean warped image without grid lines")

    p_verify = sub.add_parser("verify", help="Validate JSON and render 10x10 cm boxes onto rectified photo")
    p_verify.add_argument("photo", type=Path)
    p_verify.add_argument("--layout", required=True, type=Path)
    p_verify.add_argument("--corners", nargs=4, metavar="X,Y", help="If photo is raw (not yet 1800x1200 warped)")
    p_verify.add_argument("--out", required=True, type=Path)

    p_edit = sub.add_parser("edit", help="Interactive offline GUI to rectify & click-place cubes")
    p_edit.add_argument("photo", type=Path)
    p_edit.add_argument("--out", required=True, type=Path)
    p_edit.add_argument("--base", type=Path, default=Path("sim/layouts/official_2026-10-12.json"))
    p_edit.add_argument("--name", default="exam-day")

    args = ap.parse_args(argv)

    if args.cmd == "check":
        data = json.loads(args.layout.read_text(encoding="utf-8"))
        errs = validate_layout_dict(data)
        if errs:
            print(f"[FAIL] {args.layout} co {len(errs)} loi:")
            for e in errs:
                print(f"  - {e}")
            return 1
        print(f"[PASS] {args.layout}: {len(data['static_obstacles'])} khoi tinh, "
              f"{len(data.get('random_candidates', []))} ung vien O4/O5 hop le.")
        return 0

    if args.cmd == "warp":
        img = cv2.imread(str(args.photo))
        if img is None:
            print(f"[ERROR] Khong doc duoc anh: {args.photo}", file=sys.stderr)
            return 1
        corners = parse_corners(args.corners)
        warped = warp_arena_image(img, corners)
        final_img = warped if args.no_grid else draw_grid_overlay(warped)
        args.out.parent.mkdir(parents=True, exist_ok=True)
        cv2.imwrite(str(args.out), final_img)
        print(f"[OK] Da duoi anh san 180x120 cm ({WARP_W}x{WARP_H} px): {args.out}")
        return 0

    if args.cmd == "verify":
        img = cv2.imread(str(args.photo))
        if img is None:
            print(f"[ERROR] Khong doc duoc anh: {args.photo}", file=sys.stderr)
            return 1
        if args.corners:
            warped = warp_arena_image(img, parse_corners(args.corners))
        elif img.shape[1] == WARP_W and img.shape[0] == WARP_H:
            warped = img
        else:
            warped = cv2.resize(img, (WARP_W, WARP_H), interpolation=cv2.INTER_LINEAR)
        data = json.loads(args.layout.read_text(encoding="utf-8"))
        errs = validate_layout_dict(data)
        args.out.parent.mkdir(parents=True, exist_ok=True)
        cv2.imwrite(str(args.out), draw_layout_overlay(warped, data))
        if errs:
            print(f"[FAIL] {args.layout} co {len(errs)} loi (van xuat anh overlay: {args.out}):")
            for e in errs:
                print(f"  - {e}")
            return 1
        print(f"[PASS] {args.layout} hop le; da xuat anh kiem chung: {args.out}")
        return 0

    if args.cmd == "edit":
        return run_interactive_edit(args.photo, args.out, args.base, args.name)

    return 1


if __name__ == "__main__":
    sys.exit(main())

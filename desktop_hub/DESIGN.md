# Team 16 · UET Micromouse Hub — Design System (`DESIGN.md`)

Surface mode: **Operate** (UET Hardware Pit-Wall & Architectural Drafting Instrument UI).

## 1. Architecture & Exam-Day Map Philosophy (Phương án 1)
- **Single Source of Truth:** `sim/layouts/official_2026-10-12.json` drives both the simulator (`ArenaSim`) and the Hub (`/api/map`) without runtime OpenCV pipelines or redundant CRUD endpoints.
- **Exam-Day Workflow (`01/12/2026`):** Real-arena photographs are inspected and converted cleanly into updated layout coordinates directly in the single JSON file; during runs, operators toggle the drawn Lượt 2 random cube (`?1 Ô4` – `?4 Ô5`) client-side for live clearance feedback (`computeClearance`).
- **Four Focused Tabs:** `Chạy xe` (`#run`), `Cảm biến` (`#sensors`), `Nhật ký` (`#log`), and `Tham số` (`#params`).

## 2. Structural Shell & Visual Identity
- **Committed UET Navy Left Rail (`#side`, 224 px):** Houses the official `/assets/logo_uet.svg` institutional seal, crisp `Micromouse` / `TEAM 16 · ELT3240` stencil identity, solid-keycap active navigation, and the recessed `ĐO LƯỜNG TRỰC TIẾP` instrument readout at the bottom.
- **Hairline Pit-Wall Telemetry Strip (`#top .tele-strip`):** 7 continuous hairline-divided instrument cells (`LIÊN KẾT`, `TRẠNG THÁI`, `SW3 · PB5`, `VẠCH S1`, `PIN 2S`, `TRẦN LÁI`, `TAY CẦM`) instead of floating rounded pill bubbles.
- **Invariant Hardware Protection Strip (`#hw-guard-banner`):** Permanent red strip across all 4 tabs in both Web Hub and PyQt6 Hub:
  `CẢNH BÁO PHẦN CỨNG: Không làm hỏng phần cứng cho tới hôm thi`
  accompanied by technical state tags `SENS2 NGẮT · CHỈ DÙNG SENS1 (PB0)` and `PIN 2S ≥ 6,6 V`.

## 3. Color Tokens
All foreground/surface combinations meet or exceed WCAG 2.1 AA (`>= 4.5:1` text, `>= 3:1` UI).

### Structural Left Rail
- Dark `--rail-bg`: `#0B1F3A`, `--rail-sunken`: `#071528`, `--rail-border`: `#1E3A5F`, `--rail-text`: `#F1F5F9`, `--rail-dim`: `#A9C4E2`, active keycap `#58A6FF` / `#071322`.
- Light `--rail-bg`: `#002855`, `--rail-sunken`: `#001D3D`, `--rail-border`: `#1B497A`, `--rail-text`: `#FFFFFF`, `--rail-dim`: `#BED6F0`, active keycap `#FFFFFF` / `#002855`.

### Dark Theme (Default — Carbon Graphite Soldermask)
- Surfaces: `--bg: #0E1113`, `--panel: #15191D`, `--panel-elev: #1C2228`, `--sunken: #101417`, `--border: #2B333B`, `--hover: #232B33`.
- Ink: `--text: #F0F3F6`, `--dim: #9CA7B4`, `--dim2: #94A0AD`.
- Accents: `--primary: #58A6FF`, `--on-primary: #09121D`, `--select: #15293E`, `--ok: #34D399`, `--warn: #F5B041`, `--danger: #F87171`, `--stop: #C81E1E`.

### Light Theme (Cool Architectural Drafting Ground — Zero Warm Cream)
- Surfaces: `--bg: #E6EBEF`, `--panel: #FFFFFF`, `--panel-elev: #F4F7FA`, `--sunken: #DCE3EA`, `--border: #BCC8D4`, `--hover: #E5ECF2`.
- Ink: `--text: #111820`, `--dim: #42505E`, `--dim2: #4A5968`.
- Accents: `--primary: #003D7A`, `--on-primary: #FFFFFF`, `--select: #D9E8F6`, `--ok: #046C4E`, `--warn: #9A4A06`, `--danger: #B91C1C`, `--stop: #C81E1E`.

## 4. Typography, Geometry & Quality Floor
- **Offline Fonts:** `"Be Vietnam Pro"` (`400..700`) + `"JetBrains Mono"` (`400..700`, `tabular-nums`) self-hosted under `/assets/fonts/`.
- **Type Scale:** `h1` `20px`, `h2` `15px`, `h3` `13.5px`, `body` `14px`, compact technical metadata `12px` floor (zero sub-12px UI text).
- **Precision Radii:** `3px` controls/tags/nav keys, `4px` cards, zero glowing borders, zero gradients, zero emoji icons, zero `side-tab` left stripes, zero nested card-in-card chrome.

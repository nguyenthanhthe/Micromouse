# Team 16 · UET Micromouse Command Hub — Design System (`DESIGN.md`)

Surface mode: **Operate** (real-time robotics telemetry, mission control, and exam-day photo map calibration).

## 1. Brand & Identity
- **Team:** Team 16 · Khoa Điện tử – Viễn thông, Trường Đại học Công nghệ (UET – VNU Hanoi)
- **Course:** Nhập môn Hệ thống Nhúng (`ELT3240`)
- **Logo asset:** `/assets/logo_uet.svg` (official UET institutional emblem)
- **Hardware protection invariant:** Permanent top warning bar across every view:
  `CẢNH BÁO PHẦN CỨNG: Không làm hỏng phần cứng cho tới hôm thi`

## 2. Color Tokens
All foreground/surface combinations satisfy WCAG 2.1 AA (`>= 4.5:1` normal text, `>= 3:1` UI/large text).

### Dark Theme (Default — UET Carbon Navy)
- `--bg`: `#0B111B`
- `--panel`: `#121A27`
- `--panel-elev`: `#182334`
- `--sunken`: `#0E1521`
- `--border`: `#253449`
- `--hover`: `#1D2A3D`
- `--text`: `#ECF2F9`
- `--dim`: `#9BB0C9` (contrast > 7.5:1 on `--panel`)
- `--dim2`: `#7C92AD` (contrast > 5.0:1 on `--panel`)
- `--brand-uet`: `#00477F`
- `--primary`: `#4C9AFF`
- `--on-primary`: `#061326`
- `--select`: `#162B47`
- `--ok`: `#2FD48B`
- `--warn`: `#F5B041`
- `--danger`: `#F87171`
- `--stop`: `#DC2626`
- `--guard-bg`: `#991B1B`
- `--guard-border`: `#EF4444`
- `--guard-text`: `#FFFFFF`

### Light Theme (Exam-Hall Technical Blueprint)
- `--bg`: `#EEF2F7`
- `--panel`: `#FFFFFF`
- `--panel-elev`: `#F8FAFC`
- `--sunken`: `#E6ECF4`
- `--border`: `#CBD5E1`
- `--hover`: `#E2E8F0`
- `--text`: `#0F172A`
- `--dim`: `#475569`
- `--dim2`: `#526175`
- `--brand-uet`: `#002855`
- `--primary`: `#00477F`
- `--on-primary`: `#FFFFFF`
- `--select`: `#E0EEFF`
- `--ok`: `#047857`
- `--warn`: `#B45309`
- `--danger`: `#B91C1C`
- `--stop`: `#DC2626`
- `--guard-bg`: `#B91C1C`
- `--guard-border`: `#991B1B`
- `--guard-text`: `#FFFFFF`

## 3. Typography (Self-Hosted Offline)
- **UI & Headings:** `"Be Vietnam Pro", "Segoe UI", system-ui, -apple-system, sans-serif` (weights 400, 500, 600, 700; Vietnamese + Latin `.woff2`)
- **Telemetry, Coordinates, CLI:** `"JetBrains Mono", Consolas, monospace` (weights 400, 500, 600, 700; `font-variant-numeric: tabular-nums`)
- **Type Scale:**
  - `h1`: `20px` / `700` / `-0.02em` (brand & page titles)
  - `h2`: `15px` / `600` (card & panel headings)
  - `h3`: `13px` / `600` (section group headings)
  - `body`: `14px` / `400` / line-height `1.45`
  - `ui / pill / btn`: `13px` / `500`
  - `meta / table-head`: `12px` / `500` (minimum readable floor `12px` across all UI text)

## 4. Spacing, Radii & Motion
- **Spacing scale:** `4px`, `8px`, `12px`, `16px`, `20px`
- **Radii:** `6px` (buttons, inputs, nav items), `8px` (cards, alerts, toolbars), `10px` (dialogs, studio panes), `999px` (status pills)
- **Padding floor:** `.pill` min-height `32px`, padding `5px 12px`; `.btn` min-height `34px`, padding `0 14px`; `.card` header/body `12px 16px`
- **Motion:** `150ms cubic-bezier(0.22, 1, 0.36, 1)` on interactive state transitions; zero decorative pulsing dots or glowing shadows; honors `prefers-reduced-motion: reduce`.

## 5. Quality Floor (Zero AI Slop)
- Inline consistent SVG icons (`stroke-width: 1.75`, `aria-hidden="true"`), zero emoji icons.
- Native `<dialog>` for modal workflows, zero blocking `prompt()` / `confirm()`.
- Zero side-tab borders, zero nested card-in-card boxes, zero gradient text, zero eyebrow labels above headings.

"""
Generate clean, white-theme academic vector SVG maps for:
- Hình 2.1: Sơ đồ sa bàn chữ U theo luật thi chính thức
- Hình 2.2: Sáu vị trí bốc thăm của hai vật cản ngẫu nhiên
"""
import os
from pathlib import Path

_OUT_ROOT = Path(__file__).resolve().parents[1]

def _out(output_path):
    """Chỉ cho ghi file nằm trong repository."""
    p = Path(output_path).resolve()
    if not p.is_relative_to(_OUT_ROOT):
        raise SystemExit(f'output path escapes the repository: {p}')
    return p

def generate_hinh_2_1(output_path):
    svg = []
    svg.append('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 840 560" width="100%" height="100%">')
    svg.append('<defs>')
    svg.append('''
      <marker id="arrow-blue" viewBox="0 0 10 10" refX="6" refY="5" markerWidth="6" markerHeight="6" orient="auto-start-reverse">
        <path d="M 0 1.5 L 8 5 L 0 8.5 z" fill="#1D4ED8"/>
      </marker>
      <marker id="dim-arrow-start" viewBox="0 0 10 10" refX="2" refY="5" markerWidth="6" markerHeight="6" orient="auto">
        <path d="M 8 2 L 1 5 L 8 8 z" fill="#475569"/>
      </marker>
      <marker id="dim-arrow-end" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="6" markerHeight="6" orient="auto">
        <path d="M 2 2 L 9 5 L 2 8 z" fill="#475569"/>
      </marker>
      <pattern id="forbidden-hatch" width="16" height="16" patternTransform="rotate(45 0 0)" patternUnits="userSpaceOnUse">
        <line x1="0" y1="0" x2="0" y2="16" stroke="#FDA4AF" stroke-width="4"/>
      </pattern>
      <pattern id="checkerboard" width="20" height="20" patternUnits="userSpaceOnUse">
        <rect width="10" height="10" fill="#0F172A"/>
        <rect x="10" width="10" height="10" fill="#FFFFFF"/>
        <rect y="10" width="10" height="10" fill="#FFFFFF"/>
        <rect x="10" y="10" width="10" height="10" fill="#0F172A"/>
      </pattern>
    ''')
    svg.append('</defs>')

    # Background
    svg.append('<rect width="840" height="560" fill="#FFFFFF"/>')

    # Grid of tiles: 3 columns x 2 rows (each 210 x 210 px = 60 x 60 cm)
    x0, y0 = 105, 55
    tile_w, tile_h = 210, 210
    
    # Floor tile backgrounds
    for r in range(2):
        for c in range(3):
            tx = x0 + c * tile_w
            ty = y0 + r * tile_h
            if r == 1 and c == 1:
                continue
            svg.append(f'<rect x="{tx}" y="{ty}" width="{tile_w}" height="{tile_h}" fill="#F8FAFC" stroke="#CBD5E1" stroke-width="1.5" stroke-dasharray="4,4"/>')
            # Only put tile label on top 3 tiles to prevent clutter with start/finish lines
            if r == 0:
                svg.append(f'<text x="{tx+105}" y="{ty+110}" font-family="Times New Roman, serif" font-size="12" fill="#94A3B8" text-anchor="middle">Ô gạch 60 × 60 cm</text>')

    # Forbidden Zone (Center bottom: r=1, c=1)
    fz_x = x0 + tile_w
    fz_y = y0 + tile_h
    svg.append(f'<rect x="{fz_x}" y="{fz_y}" width="{tile_w}" height="{tile_h}" fill="#FFF1F2" stroke="#E2E8F0" stroke-width="1"/>')
    svg.append(f'<rect x="{fz_x}" y="{fz_y}" width="{tile_w}" height="{tile_h}" fill="url(#forbidden-hatch)" opacity="0.65"/>')
    # Warning sign box in forbidden zone
    svg.append(f'<rect x="{fz_x+25}" y="{fz_y+65}" width="160" height="80" rx="8" fill="#FFFFFF" stroke="#E11D48" stroke-width="2.5" filter="drop-shadow(0 2px 4px rgba(225,29,72,0.15))"/>')
    svg.append(f'<text x="{fz_x+105}" y="{fz_y+102}" font-family="Times New Roman, serif" font-size="17" font-weight="bold" fill="#BE123C" text-anchor="middle">CẤM ĐI TẮT</text>')
    svg.append(f'<text x="{fz_x+105}" y="{fz_y+126}" font-family="Times New Roman, serif" font-size="13" font-style="italic" fill="#E11D48" text-anchor="middle">= ra khỏi sa bàn</text>')

    # Outer black tape boundary: 180 x 120 cm
    svg.append(f'<rect x="{x0}" y="{y0}" width="630" height="420" fill="none" stroke="#0F172A" stroke-width="6"/>')
    # Inner black tape boundary for U-shape: left, top, right of forbidden zone
    svg.append(f'<polyline points="{fz_x},{y0+420} {fz_x},{fz_y} {fz_x+tile_w},{fz_y} {fz_x+tile_w},{y0+420}" fill="none" stroke="#0F172A" stroke-width="6"/>')

    # Start Line (Left branch bottom)
    start_y = y0 + 335
    svg.append(f'<line x1="{x0}" y1="{start_y}" x2="{x0+tile_w}" y2="{start_y}" stroke="#16A34A" stroke-width="4.5" stroke-dasharray="10,6"/>')
    # Start robot icon / marker
    svg.append(f'<rect x="{x0+90}" y="{start_y+18}" width="30" height="36" rx="4" fill="#DCFCE7" stroke="#16A34A" stroke-width="2"/>')
    svg.append(f'<line x1="{x0+90}" y1="{start_y+30}" x2="{x0+120}" y2="{start_y+30}" stroke="#16A34A" stroke-width="1.5"/>')
    svg.append(f'<circle cx="{x0+105}" cy="{start_y+24}" r="3" fill="#16A34A"/>')
    svg.append(f'<path d="M {x0+105} {start_y+14} L {x0+101} {start_y+20} L {x0+109} {start_y+20} Z" fill="#16A34A"/>')
    # Text placed cleanly to the left of path
    svg.append(f'<text x="{x0+55}" y="{start_y-10}" font-family="Times New Roman, serif" font-size="14" font-weight="bold" fill="#15803D" text-anchor="middle">XUẤT PHÁT</text>')
    svg.append(f'<text x="{x0+105}" y="{start_y+72}" font-family="Times New Roman, serif" font-size="11" fill="#475569" text-anchor="middle">(Cả thân xe đặt sau vạch)</text>')

    # Finish Line (Right branch bottom)
    finish_y = y0 + 335
    finish_x = x0 + 2 * tile_w
    svg.append(f'<rect x="{finish_x}" y="{finish_y-6}" width="{tile_w}" height="12" fill="url(#checkerboard)" stroke="#0F172A" stroke-width="1.5"/>')
    # Text placed cleanly to the right of path
    svg.append(f'<text x="{finish_x+155}" y="{finish_y-14}" font-family="Times New Roman, serif" font-size="14" font-weight="bold" fill="#0F172A" text-anchor="middle">VẠCH ĐÍCH</text>')
    svg.append(f'<text x="{finish_x+105}" y="{finish_y+32}" font-family="Times New Roman, serif" font-size="11" fill="#475569" text-anchor="middle">(Cả thân xe qua vạch mới tính về đích)</text>')

    # Regulated Trajectory (U-Turn Blue Path)
    traj_path = f'''M {x0+105} {start_y} 
                    L {x0+105} {y0+140} 
                    Q {x0+105} {y0+80} {x0+165} {y0+80} 
                    L {finish_x+45} {y0+80} 
                    Q {finish_x+105} {y0+80} {finish_x+105} {y0+140} 
                    L {finish_x+105} {finish_y+15}'''
    svg.append(f'<path d="{traj_path}" fill="none" stroke="#2563EB" stroke-width="4.5" stroke-linecap="round" stroke-linejoin="round"/>')
    
    # Arrow heads along trajectory
    svg.append(f'<line x1="{x0+105}" y1="{y0+250}" x2="{x0+105}" y2="{y0+230}" stroke="#2563EB" stroke-width="4.5" marker-end="url(#arrow-blue)"/>')
    svg.append(f'<line x1="{x0+300}" y1="{y0+80}" x2="{x0+330}" y2="{y0+80}" stroke="#2563EB" stroke-width="4.5" marker-end="url(#arrow-blue)"/>')
    svg.append(f'<line x1="{x0+480}" y1="{y0+80}" x2="{x0+510}" y2="{y0+80}" stroke="#2563EB" stroke-width="4.5" marker-end="url(#arrow-blue)"/>')
    svg.append(f'<line x1="{finish_x+105}" y1="{y0+230}" x2="{finish_x+105}" y2="{y0+250}" stroke="#2563EB" stroke-width="4.5" marker-end="url(#arrow-blue)"/>')
    
    # Trajectory title badge
    svg.append(f'<rect x="{x0+220}" y="{y0+45}" width="190" height="24" rx="4" fill="#EFF6FF" stroke="#3B82F6" stroke-width="1.2"/>')
    svg.append(f'<text x="{x0+315}" y="{y0+62}" font-family="Times New Roman, serif" font-size="12" font-weight="bold" fill="#1D4ED8" text-anchor="middle">Hành trình xe di chuyển (Chữ U)</text>')

    # Dimension lines:
    # 180 cm (Top)
    dim_y = y0 - 24
    svg.append(f'<line x1="{x0}" y1="{y0-32}" x2="{x0}" y2="{y0-5}" stroke="#94A3B8" stroke-width="1"/>')
    svg.append(f'<line x1="{x0+630}" y1="{y0-32}" x2="{x0+630}" y2="{y0-5}" stroke="#94A3B8" stroke-width="1"/>')
    svg.append(f'<line x1="{x0+8}" y1="{dim_y}" x2="{x0+622}" y2="{dim_y}" stroke="#475569" stroke-width="1.5" marker-start="url(#dim-arrow-start)" marker-end="url(#dim-arrow-end)"/>')
    svg.append(f'<rect x="{x0+285}" y="{dim_y-12}" width="60" height="20" fill="#FFFFFF"/>')
    svg.append(f'<text x="{x0+315}" y="{dim_y+3}" font-family="Times New Roman, serif" font-size="14" font-weight="bold" fill="#1E293B" text-anchor="middle">180 cm</text>')

    # 120 cm (Left)
    dim_x = x0 - 28
    svg.append(f'<line x1="{x0-36}" y1="{y0}" x2="{x0-5}" y2="{y0}" stroke="#94A3B8" stroke-width="1"/>')
    svg.append(f'<line x1="{x0-36}" y1="{y0+420}" x2="{x0-5}" y2="{y0+420}" stroke="#94A3B8" stroke-width="1"/>')
    svg.append(f'<line x1="{dim_x}" y1="{y0+8}" x2="{dim_x}" y2="{y0+412}" stroke="#475569" stroke-width="1.5" marker-start="url(#dim-arrow-start)" marker-end="url(#dim-arrow-end)"/>')
    svg.append(f'<rect x="{dim_x-10}" y="{y0+200}" width="20" height="50" fill="#FFFFFF"/>')
    svg.append(f'<text x="{dim_x}" y="{y0+225}" font-family="Times New Roman, serif" font-size="14" font-weight="bold" fill="#1E293B" text-anchor="middle" transform="rotate(-90 {dim_x} {y0+225})">120 cm</text>')

    # Corridor widths: 60 cm on bottom
    bdim_y = y0 + 445
    # Left corridor 60 cm
    svg.append(f'<line x1="{x0+6}" y1="{bdim_y}" x2="{x0+tile_w-6}" y2="{bdim_y}" stroke="#64748B" stroke-width="1.2" marker-start="url(#dim-arrow-start)" marker-end="url(#dim-arrow-end)"/>')
    svg.append(f'<rect x="{x0+90}" y="{bdim_y-8}" width="30" height="16" fill="#FFFFFF"/>')
    svg.append(f'<text x="{x0+105}" y="{bdim_y+4}" font-family="Times New Roman, serif" font-size="11" fill="#475569" text-anchor="middle">60 cm</text>')
    # Forbidden corridor 60 cm
    svg.append(f'<line x1="{fz_x+6}" y1="{bdim_y}" x2="{fz_x+tile_w-6}" y2="{bdim_y}" stroke="#64748B" stroke-width="1.2" marker-start="url(#dim-arrow-start)" marker-end="url(#dim-arrow-end)"/>')
    svg.append(f'<rect x="{fz_x+90}" y="{bdim_y-8}" width="30" height="16" fill="#FFFFFF"/>')
    svg.append(f'<text x="{fz_x+105}" y="{bdim_y+4}" font-family="Times New Roman, serif" font-size="11" fill="#475569" text-anchor="middle">60 cm</text>')
    # Right corridor 60 cm
    svg.append(f'<line x1="{finish_x+6}" y1="{bdim_y}" x2="{finish_x+tile_w-6}" y2="{bdim_y}" stroke="#64748B" stroke-width="1.2" marker-start="url(#dim-arrow-start)" marker-end="url(#dim-arrow-end)"/>')
    svg.append(f'<rect x="{finish_x+90}" y="{bdim_y-8}" width="30" height="16" fill="#FFFFFF"/>')
    svg.append(f'<text x="{finish_x+105}" y="{bdim_y+4}" font-family="Times New Roman, serif" font-size="11" fill="#475569" text-anchor="middle">60 cm</text>')

    # Legend at the bottom
    leg_y = 510
    svg.append(f'<rect x="80" y="{leg_y}" width="680" height="38" rx="6" fill="#F8FAFC" stroke="#E2E8F0" stroke-width="1.2"/>')
    
    # Legend Item 1: Băng dính đen
    svg.append(f'<line x1="95" y1="{leg_y+19}" x2="125" y2="{leg_y+19}" stroke="#0F172A" stroke-width="5"/>')
    svg.append(f'<text x="133" y="{leg_y+23}" font-family="Times New Roman, serif" font-size="12" fill="#334155">Băng dính đen biên</text>')
    
    # Legend Item 2: Vùng cấm
    svg.append(f'<rect x="250" y="{leg_y+11}" width="20" height="16" fill="#FFF1F2" stroke="#E11D48" stroke-width="1.5"/>')
    svg.append(f'<rect x="250" y="{leg_y+11}" width="20" height="16" fill="url(#forbidden-hatch)" opacity="0.7"/>')
    svg.append(f'<text x="278" y="{leg_y+23}" font-family="Times New Roman, serif" font-size="12" fill="#334155">Vùng cấm đi tắt</text>')

    # Legend Item 3: Vạch xuất phát
    svg.append(f'<line x1="380" y1="{leg_y+19}" x2="410" y2="{leg_y+19}" stroke="#16A34A" stroke-width="3" stroke-dasharray="6,4"/>')
    svg.append(f'<text x="418" y="{leg_y+23}" font-family="Times New Roman, serif" font-size="12" fill="#334155">Vạch xuất phát</text>')

    # Legend Item 4: Vạch đích
    svg.append(f'<rect x="505" y="{leg_y+13}" width="24" height="12" fill="url(#checkerboard)" stroke="#0F172A" stroke-width="1"/>')
    svg.append(f'<text x="537" y="{leg_y+23}" font-family="Times New Roman, serif" font-size="12" fill="#334155">Vạch đích</text>')

    # Legend Item 5: Quỹ đạo
    svg.append(f'<line x1="605" y1="{leg_y+19}" x2="635" y2="{leg_y+19}" stroke="#2563EB" stroke-width="3" marker-end="url(#arrow-blue)"/>')
    svg.append(f'<text x="647" y="{leg_y+23}" font-family="Times New Roman, serif" font-size="12" fill="#334155">Hành trình chữ U</text>')

    svg.append('</svg>')

    with _out(output_path).open('w', encoding='utf-8') as f:
        f.write('\n'.join(svg))
    print(f"Generated {output_path}")

def generate_hinh_2_2(output_path):
    svg = []
    svg.append('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 950 560" width="100%" height="100%">')
    svg.append('<defs>')
    svg.append('''
      <pattern id="forbidden-hatch-2" width="14" height="14" patternTransform="rotate(45 0 0)" patternUnits="userSpaceOnUse">
        <line x1="0" y1="0" x2="0" y2="14" stroke="#FECDD3" stroke-width="3"/>
      </pattern>
      <pattern id="checkerboard-2" width="16" height="16" patternUnits="userSpaceOnUse">
        <rect width="8" height="8" fill="#0F172A"/>
        <rect x="8" width="8" height="8" fill="#FFFFFF"/>
        <rect y="8" width="8" height="8" fill="#FFFFFF"/>
        <rect x="8" y="8" width="8" height="8" fill="#0F172A"/>
      </pattern>
    ''')
    svg.append('</defs>')

    # Background
    svg.append('<rect width="950" height="560" fill="#FFFFFF"/>')

    # Left Section: Field with Obstacles
    fx0, fy0 = 35, 45
    fw, fh = 480, 320
    tw, th = 160, 160 # 60cm tiles

    # Outer border and grid
    for r in range(2):
        for c in range(3):
            tx = fx0 + c * tw
            ty = fy0 + r * th
            if r == 1 and c == 1:
                continue
            svg.append(f'<rect x="{tx}" y="{ty}" width="{tw}" height="{th}" fill="#F8FAFC" stroke="#E2E8F0" stroke-width="1.2" stroke-dasharray="3,3"/>')

    # Forbidden zone
    fz_x = fx0 + tw
    fz_y = fy0 + th
    svg.append(f'<rect x="{fz_x}" y="{fz_y}" width="{tw}" height="{th}" fill="#FFF1F2"/>')
    svg.append(f'<rect x="{fz_x}" y="{fz_y}" width="{tw}" height="{th}" fill="url(#forbidden-hatch-2)" opacity="0.7"/>')
    svg.append(f'<rect x="{fz_x+20}" y="{fz_y+55}" width="120" height="50" rx="6" fill="#FFFFFF" stroke="#E11D48" stroke-width="2"/>')
    svg.append(f'<text x="{fz_x+80}" y="{fz_y+85}" font-family="Times New Roman, serif" font-size="14" font-weight="bold" fill="#BE123C" text-anchor="middle">CẤM ĐI TẮT</text>')

    # Black tape boundary
    svg.append(f'<rect x="{fx0}" y="{fy0}" width="{fw}" height="{fh}" fill="none" stroke="#0F172A" stroke-width="5"/>')
    svg.append(f'<polyline points="{fz_x},{fy0+fh} {fz_x},{fz_y} {fz_x+tw},{fz_y} {fz_x+tw},{fy0+fh}" fill="none" stroke="#0F172A" stroke-width="5"/>')

    # Start line
    sy = fy0 + 260
    svg.append(f'<line x1="{fx0}" y1="{sy}" x2="{fx0+tw}" y2="{sy}" stroke="#16A34A" stroke-width="3.5" stroke-dasharray="8,5"/>')
    svg.append(f'<text x="{fx0+80}" y="{sy-8}" font-family="Times New Roman, serif" font-size="13" font-weight="bold" fill="#15803D" text-anchor="middle">XUẤT PHÁT</text>')

    # Finish line
    finish_x = fx0 + 2 * tw
    svg.append(f'<rect x="{finish_x}" y="{sy-5}" width="{tw}" height="10" fill="url(#checkerboard-2)" stroke="#0F172A" stroke-width="1.2"/>')
    svg.append(f'<text x="{finish_x+80}" y="{sy-10}" font-family="Times New Roman, serif" font-size="13" font-weight="bold" fill="#0F172A" text-anchor="middle">ĐÍCH</text>')

    # Helper function to draw a 10x10 cm foam obstacle
    obs_size = 26
    def draw_fixed_obstacle(cx, cy, label):
        x = cx - obs_size / 2
        y = cy - obs_size / 2
        svg.append(f'<rect x="{x}" y="{y}" width="{obs_size}" height="{obs_size}" rx="3" fill="#334155" stroke="#0F172A" stroke-width="1.5" filter="drop-shadow(0 2px 3px rgba(0,0,0,0.2))"/>')
        svg.append(f'<text x="{cx}" y="{cy+4}" font-family="Times New Roman, serif" font-size="11" font-weight="bold" fill="#FFFFFF" text-anchor="middle">{label}</text>')

    # 8 Fixed Obstacles on the field
    draw_fixed_obstacle(fx0 + 80, fy0 + 190, "T1")
    draw_fixed_obstacle(fx0 + 120, fy0 + 110, "T2")
    draw_fixed_obstacle(fx0 + 200, fy0 + 65, "T3")
    draw_fixed_obstacle(fx0 + 280, fy0 + 115, "T4")
    draw_fixed_obstacle(finish_x + 130, fy0 + 95, "T6")
    draw_fixed_obstacle(finish_x + 35, fy0 + 185, "T7")
    draw_fixed_obstacle(finish_x + 125, fy0 + 240, "T8")

    # Helper function to draw candidate spots
    def draw_candidate_spot(cx, cy, number):
        x = cx - obs_size / 2
        y = cy - obs_size / 2
        svg.append(f'<rect x="{x}" y="{y}" width="{obs_size}" height="{obs_size}" rx="4" fill="#FEF3C7" stroke="#D97706" stroke-width="2" stroke-dasharray="4,3"/>')
        svg.append(f'<text x="{cx}" y="{cy+5}" font-family="Times New Roman, serif" font-size="14" font-weight="bold" fill="#B45309" text-anchor="middle">{number}</text>')

    # Box A: Candidate spots 1, 2, 3 (Upper right junction)
    draw_candidate_spot(fx0 + 355, fy0 + 60, 1)
    draw_candidate_spot(fx0 + 420, fy0 + 75, 2)
    draw_candidate_spot(finish_x + 55, fy0 + 75, 3)
    # Badge for Box A
    svg.append(f'<rect x="{fx0+330}" y="{fy0+15}" width="165" height="24" rx="4" fill="#FFFBEB" stroke="#F59E0B" stroke-width="1.2"/>')
    svg.append(f'<text x="{fx0+412}" y="{fy0+31}" font-family="Times New Roman, serif" font-size="12" font-weight="bold" fill="#B45309" text-anchor="middle">HỘP A: Vị trí 1, 2, 3</text>')

    # Box B: Candidate spots 4, 5, 6 (Right branch downward)
    draw_candidate_spot(finish_x + 55, fy0 + 130, 4)
    draw_candidate_spot(finish_x + 115, fy0 + 155, 5)
    draw_candidate_spot(finish_x + 65, fy0 + 225, 6)
    # Badge for Box B
    svg.append(f'<rect x="{finish_x+10}" y="{fy0+285}" width="140" height="24" rx="4" fill="#FFFBEB" stroke="#F59E0B" stroke-width="1.2"/>')
    svg.append(f'<text x="{finish_x+80}" y="{fy0+301}" font-family="Times New Roman, serif" font-size="12" font-weight="bold" fill="#B45309" text-anchor="middle">HỘP B: Vị trí 4, 5, 6</text>')

    # Field Legend on Left Side
    leg_y = fy0 + fh + 25
    svg.append(f'<rect x="{fx0}" y="{leg_y}" width="{fw}" height="70" rx="6" fill="#F8FAFC" stroke="#E2E8F0" stroke-width="1.2"/>')
    # Item 1: Vật cản tĩnh
    svg.append(f'<rect x="{fx0+15}" y="{leg_y+15}" width="18" height="18" rx="2" fill="#334155" stroke="#0F172A" stroke-width="1"/>')
    svg.append(f'<text x="{fx0+40}" y="{leg_y+29}" font-family="Times New Roman, serif" font-size="12" font-weight="bold" fill="#1E293B">8 vật cản tĩnh (T1..T8):</text>')
    svg.append(f'<text x="{fx0+185}" y="{leg_y+29}" font-family="Times New Roman, serif" font-size="11" fill="#475569">Cố định vị trí trong cả 2 lượt thi</text>')
    # Item 2: Vị trí bốc thăm ngẫu nhiên
    svg.append(f'<rect x="{fx0+15}" y="{leg_y+42}" width="18" height="18" rx="3" fill="#FEF3C7" stroke="#D97706" stroke-width="1.5" stroke-dasharray="3,2"/>')
    svg.append(f'<text x="{fx0+24}" y="{leg_y+55}" font-family="Times New Roman, serif" font-size="11" font-weight="bold" fill="#B45309" text-anchor="middle">1</text>')
    svg.append(f'<text x="{fx0+40}" y="{leg_y+55}" font-family="Times New Roman, serif" font-size="12" font-weight="bold" fill="#B45309">6 vị trí bốc thăm (1..6):</text>')
    svg.append(f'<text x="{fx0+185}" y="{leg_y+55}" font-family="Times New Roman, serif" font-size="11" fill="#475569">Hộp A chọn 1/3, Hộp B chọn 1/3 (9 kịch bản)</text>')

    # Right Section: Contest Rules & Protocol Card (x: 540, y: 35, width: 380, height: 495)
    rx = 540
    ry = 35
    rw = 380
    rh = 490
    svg.append(f'<rect x="{rx}" y="{ry}" width="{rw}" height="{rh}" rx="8" fill="#F8FAFC" stroke="#CBD5E1" stroke-width="1.5" filter="drop-shadow(0 2px 6px rgba(0,0,0,0.06))"/>')
    
    # Header of Info Card
    svg.append(f'<rect x="{rx}" y="{ry}" width="{rw}" height="42" rx="8" fill="#002855"/>')
    svg.append(f'<rect x="{rx}" y="{ry+34}" width="{rw}" height="8" fill="#002855"/>')
    svg.append(f'<text x="{rx+rw/2}" y="{ry+26}" font-family="Times New Roman, serif" font-size="15" font-weight="bold" fill="#FFFFFF" text-anchor="middle">QUY CHẾ BỐC THĂM &amp; THỂ THỨC THI</text>')

    # Box 1: Quy trình bốc thăm (3 bước)
    b1_y = ry + 52
    svg.append(f'<rect x="{rx+12}" y="{b1_y}" width="{rw-24}" height="140" rx="6" fill="#FFFFFF" stroke="#E2E8F0" stroke-width="1.2"/>')
    svg.append(f'<text x="{rx+22}" y="{b1_y+22}" font-family="Times New Roman, serif" font-size="12.5" font-weight="bold" fill="#1E3A8A">Quy trình bốc thăm vật cản ngẫu nhiên:</text>')
    
    steps = [
        ("1", "Khóa xe:", "Xe đặt sau vạch xuất phát, giữ yên trong 30 giây."),
        ("2", "Bốc thăm:", "Đại diện bốc 1 thăm Hộp A (1, 2, 3) và 1 thăm Hộp B (4, 5, 6)", "→ Đúng 3 × 3 = 9 tổ hợp kịch bản."),
        ("3", "Đặt vật cản:", "Trọng tài đặt 2 khối xốp 10×10 cm vào đúng 2 vị trí vừa bốc;", "hoàn thăm vào hộp cho lượt thi của nhóm kế tiếp.")
    ]
    # Step 1
    svg.append(f'<circle cx="{rx+28}" cy="{b1_y+42}" r="8" fill="#002855"/>')
    svg.append(f'<text x="{rx+28}" y="{b1_y+46}" font-family="Times New Roman, serif" font-size="10" font-weight="bold" fill="#FFFFFF" text-anchor="middle">1</text>')
    svg.append(f'<text x="{rx+42}" y="{b1_y+46}" font-family="Times New Roman, serif" font-size="11" font-weight="bold" fill="#0F172A">Khóa xe:</text>')
    svg.append(f'<text x="{rx+92}" y="{b1_y+46}" font-family="Times New Roman, serif" font-size="11" fill="#334155">Xe đặt sau vạch xuất phát, giữ yên trong 30 giây.</text>')

    # Step 2
    svg.append(f'<circle cx="{rx+28}" cy="{b1_y+72}" r="8" fill="#002855"/>')
    svg.append(f'<text x="{rx+28}" y="{b1_y+76}" font-family="Times New Roman, serif" font-size="10" font-weight="bold" fill="#FFFFFF" text-anchor="middle">2</text>')
    svg.append(f'<text x="{rx+42}" y="{b1_y+76}" font-family="Times New Roman, serif" font-size="11" font-weight="bold" fill="#0F172A">Bốc thăm:</text>')
    svg.append(f'<text x="{rx+100}" y="{b1_y+76}" font-family="Times New Roman, serif" font-size="11" fill="#334155">Đại diện bốc 1 thăm Hộp A (1, 2, 3) và 1 thăm Hộp B (4, 5, 6)</text>')
    svg.append(f'<text x="{rx+42}" y="{b1_y+91}" font-family="Times New Roman, serif" font-size="11" fill="#334155">→ Đúng 3 × 3 = 9 tổ hợp kịch bản dẫn đường tính sẵn.</text>')

    # Step 3
    svg.append(f'<circle cx="{rx+28}" cy="{b1_y+115}" r="8" fill="#002855"/>')
    svg.append(f'<text x="{rx+28}" y="{b1_y+119}" font-family="Times New Roman, serif" font-size="10" font-weight="bold" fill="#FFFFFF" text-anchor="middle">3</text>')
    svg.append(f'<text x="{rx+42}" y="{b1_y+119}" font-family="Times New Roman, serif" font-size="11" font-weight="bold" fill="#0F172A">Đặt vật cản:</text>')
    svg.append(f'<text x="{rx+112}" y="{b1_y+119}" font-family="Times New Roman, serif" font-size="11" fill="#334155">Trọng tài đặt 2 khối xốp vào đúng 2 vị trí vừa bốc;</text>')
    svg.append(f'<text x="{rx+42}" y="{b1_y+133}" font-family="Times New Roman, serif" font-size="11" fill="#334155">hoàn thăm vào hộp cho lượt thi của nhóm kế tiếp.</text>')

    # Box 2: Thể thức hai lượt thi
    b2_y = b1_y + 148
    svg.append(f'<rect x="{rx+12}" y="{b2_y}" width="{rw-24}" height="148" rx="6" fill="#FFFFFF" stroke="#E2E8F0" stroke-width="1.2"/>')
    svg.append(f'<text x="{rx+22}" y="{b2_y+22}" font-family="Times New Roman, serif" font-size="12.5" font-weight="bold" fill="#1E3A8A">Thể thức thi đấu hai lượt:</text>')
    
    # Lượt 1
    svg.append(f'<rect x="{rx+20}" y="{b2_y+32}" width="{rw-40}" height="48" rx="4" fill="#EFF6FF" stroke="#BFDBFE" stroke-width="1"/>')
    svg.append(f'<text x="{rx+30}" y="{b2_y+48}" font-family="Times New Roman, serif" font-size="11" font-weight="bold" fill="#1D4ED8">Lượt 1: Quét bản đồ (Tối đa 3 phút, không phạt va chạm)</text>')
    svg.append(f'<text x="{rx+30}" y="{b2_y+63}" font-family="Times New Roman, serif" font-size="10" fill="#1E40AF">• Chỉ có vật cản tĩnh. Lái tay không dây qua Bluetooth để đo đạc.</text>')
    svg.append(f'<text x="{rx+30}" y="{b2_y+75}" font-family="Times New Roman, serif" font-size="10" fill="#1E40AF">• Thời gian còn dư được cộng dồn sang Lượt 2 của nhóm.</text>')

    # Lượt 2
    svg.append(f'<rect x="{rx+20}" y="{b2_y+88}" width="{rw-40}" height="48" rx="4" fill="#F0FDF4" stroke="#BBF7D0" stroke-width="1"/>')
    svg.append(f'<text x="{rx+30}" y="{b2_y+104}" font-family="Times New Roman, serif" font-size="11" font-weight="bold" fill="#15803D">Lượt 2: Chạy tự hành tính điểm chính thức (Tối đa 5 phút)</text>')
    svg.append(f'<text x="{rx+30}" y="{b2_y+119}" font-family="Times New Roman, serif" font-size="10" fill="#166534">• Xe tự động nhận diện và né đủ 10 vật cản (8 tĩnh + 2 ngẫu nhiên).</text>')
    svg.append(f'<text x="{rx+30}" y="{b2_y+131}" font-family="Times New Roman, serif" font-size="10" fill="#166534">• Chạm tay can thiệp tính lỗi chỉnh xe (+10 điểm phạt).</text>')

    # Box 3: Quy tắc vượt vật cản
    b3_y = b2_y + 156
    svg.append(f'<rect x="{rx+12}" y="{b3_y}" width="{rw-24}" height="120" rx="6" fill="#FFFFFF" stroke="#E2E8F0" stroke-width="1.2"/>')
    svg.append(f'<text x="{rx+22}" y="{b3_y+22}" font-family="Times New Roman, serif" font-size="12.5" font-weight="bold" fill="#1E3A8A">Điều kiện công nhận vượt vật cản:</text>')
    svg.append(f'<text x="{rx+22}" y="{b3_y+45}" font-family="Times New Roman, serif" font-size="10.5" fill="#334155">• Toàn bộ thân xe phải vượt qua đường thẳng vuông góc</text>')
    svg.append(f'<text x="{rx+22}" y="{b3_y+60}" font-family="Times New Roman, serif" font-size="10.5" fill="#334155">  với hướng chạy tại mép xa của khối xốp.</text>')
    svg.append(f'<text x="{rx+22}" y="{b3_y+80}" font-family="Times New Roman, serif" font-size="10.5" fill="#334155">• Khối xốp 10×10×10 cm không bị xô lệch vị trí.</text>')
    svg.append(f'<text x="{rx+22}" y="{b3_y+100}" font-family="Times New Roman, serif" font-size="10.5" fill="#334155">• Xe chạy hoàn toàn bên trong giới hạn vạch biên.</text>')

    svg.append('</svg>')

    with _out(output_path).open('w', encoding='utf-8') as f:
        f.write('\n'.join(svg))
    print(f"Generated {output_path}")

if __name__ == "__main__":
    generate_hinh_2_1("report/images/so_do_sa_ban_chu_u.svg")
    generate_hinh_2_2("report/images/sau_vi_tri_boc_tham.svg")

"""Patch outdated labels in slide_9_so_do_khoi_chuc_nang_he_thong.png in place.

The Typst/Matplotlib sources of this figure drifted from the exported PNG, so
the exported PNG is the source of truth. Coordinates are in the 2000 px preview,
scaled by 2.4 to the 4800 px image.
"""
from PIL import Image, ImageDraw, ImageFont

SRC = "slide_9_so_do_khoi_chuc_nang_he_thong.png"
K = 2.4
F = "C:/Windows/Fonts/segoeui.ttf"
FB = "C:/Windows/Fonts/segoeuib.ttf"
BODY, HEAD, LABEL = 33, 35, 27
DARK, BLUE, GREY = (30, 41, 59), (2, 132, 199), (71, 85, 105)

# (x0, y0, x1, y1, text, font, size, colour, centred)
PATCHES = [
    (114, 432, 530, 454, "• Khẩu độ quét nón FoV 25° hẹp (±40°, ±10°)", F, BODY, DARK, False),
    (114, 724, 530, 746, "• Nút MODE (PB5) pull-up; lệnh chính từ Hub", F, BODY, DARK, False),
    (114, 285, 530, 307, "• Mép mũi xe, cách sàn 4 mm (span 6.54 cm)", F, BODY, DARK, False),
    (110, 251, 525, 275, "2x MẮT DÒ VẠCH ITR1502 (ADC1, CHƯA LẮP)", FB, HEAD, (255, 255, 255), True),
    (725, 256, 1285, 278, "• Bus I2C 400 kHz (Pull-up 4.7 kΩ) & USART1 9600 bps", F, BODY, DARK, False),
    (725, 561, 1285, 583, "• ADC Analog Watchdog: ngắt cấp 0, chưa bật vì chưa lắp ITR1502", F, BODY, DARK, False),
    (1475, 510, 1895, 534, "MODULE BLE HM-10", FB, HEAD, (255, 255, 255), True),
    (1481, 546, 1895, 568, "• Giao tiếp USART1 TX/RX (PA9/PA10, 9600 bps)", F, BODY, DARK, False),
    (1481, 572, 1895, 594, "• Nhận lệnh từ Desktop Hub + tay cầm Xbox", F, BODY, DARK, False),
    (1481, 598, 1895, 620, "• Telemetry 10 Hz; mất lệnh 500 ms: tự phanh", F, BODY, DARK, False),
    (1481, 761, 1895, 783, "• LED chớp nhanh khi vào FSM RECOVERY", F, BODY, DARK, False),
    (1328, 552, 1428, 567, "(9600 bps)", FB, LABEL, BLUE, True),
    (1328, 715, 1428, 730, "(LED)", FB, LABEL, GREY, True),
    (572, 712, 672, 727, "MODE (PB5)", FB, LABEL, GREY, True),
]

img = Image.open(SRC).convert("RGB")
d = ImageDraw.Draw(img)
for x0, y0, x1, y1, text, font, size, colour, centred in PATCHES:
    box = [round(v * K) for v in (x0, y0, x1, y1)]
    d.rectangle(box, fill=img.getpixel((box[0] + 2, box[1] + 2)))
    f = ImageFont.truetype(font, size)
    cy = (box[1] + box[3]) // 2
    if centred:
        d.text(((box[0] + box[2]) // 2, cy), text, font=f, fill=colour, anchor="mm")
    else:
        d.text((box[0] + 1, cy), text, font=f, fill=colour, anchor="lm")
img.save("slide_9_so_do_khoi_chuc_nang_he_thong_v2.png")

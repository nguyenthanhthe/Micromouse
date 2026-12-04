"""Xuất vài trang PDF ra ảnh JPG để xem. python pdf_anh.py file.pdf thu_muc trang1,trang2,... [dpi]"""
import sys
import fitz

pdf, out = sys.argv[1], sys.argv[2]
trang = [int(x) for x in sys.argv[3].split(",")]
dpi = int(sys.argv[4]) if len(sys.argv) > 4 else 70
doc = fitz.open(pdf)
print("pages", doc.page_count)
for t in trang:
    if 1 <= t <= doc.page_count:
        pix = doc[t - 1].get_pixmap(dpi=dpi)
        pix.save(f"{out}/trang_{t:02d}.jpg")
        print(f"{out}/trang_{t:02d}.jpg")

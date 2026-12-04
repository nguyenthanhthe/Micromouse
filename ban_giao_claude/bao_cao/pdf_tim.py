"""Tìm trang chứa các cụm chữ trong PDF. python pdf_tim.py file.pdf "cụm 1" "cụm 2" ..."""
import sys
import warnings
warnings.filterwarnings("ignore")
import fitz

doc = fitz.open(sys.argv[1])
for cum in sys.argv[2:]:
    trang = [i + 1 for i in range(doc.page_count) if cum in doc[i].get_text()]
    print(cum, "->", trang)

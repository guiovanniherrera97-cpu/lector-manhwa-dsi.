"""Uso: python convertir.py carpeta_con_imagenes capitulo1.mhw
Requiere: pip install pillow numpy"""
import re, sys
from pathlib import Path
import numpy as np
from PIL import Image

Image.MAX_IMAGE_PIXELS = None

def orden(p):
    return [int(t) if t.isdigit() else t for t in re.split(r"(\d+)", p.name.lower())]

carpeta, salida = Path(sys.argv[1]), sys.argv[2]
paginas = sorted((p for p in carpeta.iterdir()
                  if p.suffix.lower() in {".jpg", ".jpeg", ".png", ".webp"}), key=orden)
if not paginas:
    sys.exit("No hay imagenes en esa carpeta.")

with open(salida, "wb") as f:
    for p in paginas:
        img = Image.open(p).convert("RGB")
        alto = max(1, round(img.height * 256 / img.width))
        a = np.asarray(img.resize((256, alto), Image.LANCZOS), dtype=np.uint16) >> 3
        px = a[..., 0] | (a[..., 1] << 5) | (a[..., 2] << 10) | 0x8000
        f.write(px.astype("<u2").tobytes())
        print(p.name)
print("Listo:", salida)

#!/usr/bin/env python3
import os
from PIL import Image

BASE = "assets/models/textures"
OUT = {
    "ace":   (255, 180, 180),  # red tint
    "tank":  (170, 230, 170),  # green
    "viper": (210, 170, 255),  # purple
    "nova":  (170, 210, 255),  # blue
    "blitz": (255, 235, 150),  # yellow
}

def tint_image(img, color):
    img = img.convert("RGBA")
    r,g,b,a = img.split()
    # scale channels by tint
    tr,tg,tb = color
    r = r.point(lambda v: int(v * tr / 255))
    g = g.point(lambda v: int(v * tg / 255))
    b = b.point(lambda v: int(v * tb / 255))
    return Image.merge("RGBA", (r,g,b,a))

def main():
    names = [n for n in sorted(os.listdir(BASE)) if n.lower().endswith('.png')]
    for char, color in OUT.items():
        odir = os.path.join(BASE, f"tint_{char}")
        os.makedirs(odir, exist_ok=True)
        for name in names:
            src = os.path.join(BASE, name)
            if not os.path.isfile(src): continue
            img = Image.open(src)
            out = tint_image(img, color)
            out.save(os.path.join(odir, name))
        print(char, len(names))
if __name__ == '__main__':
    main()

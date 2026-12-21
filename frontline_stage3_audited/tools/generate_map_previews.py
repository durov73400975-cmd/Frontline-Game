#!/usr/bin/env python3
"""Generate crisp tactical satellite-style preview cards (512x256 PNG) for Berdyansk, Kharkiv, and Donetsk."""
import os
from PIL import Image, ImageDraw, ImageFont

OUT_DIR = "assets/textures/maps"
os.makedirs(OUT_DIR, exist_ok=True)

def load_font(sz):
    for p in ("assets/fonts/ui_font.ttf", "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"):
        if os.path.exists(p):
            try:
                return ImageFont.truetype(p, sz)
            except Exception:
                pass
    return ImageFont.load_default()

def w2s(x, z, cx=256, cz=128, sx=0.68, sz=0.38):
    return (int(cx + x * sx), int(cz + z * sz))

def draw_base(title, subtitle, water_fn, roads, settlements, river_pts=None):
    img = Image.new("RGB", (512, 256), (52, 62, 48))
    dr = ImageDraw.Draw(img)

    # Subtle steppe/field grid blocks
    for gy in range(0, 256, 24):
        for gx in range(0, 512, 32):
            tone = ((gx // 32 + gy // 24) * 7) % 12 - 6
            dr.rectangle([gx, gy, gx+30, gy+22], fill=(56+tone, 66+tone, 48+tone))

    water_fn(dr)

    if river_pts:
        for line in river_pts:
            pts = [w2s(x, z) for (x, z) in line]
            dr.line(pts, fill=(44, 96, 134), width=6)
            dr.line(pts, fill=(68, 128, 168), width=2)

    # Roads
    for (x1, z1), (x2, z2) in roads:
        dr.line([w2s(x1, z1), w2s(x2, z2)], fill=(122, 118, 108), width=3)

    f_main = load_font(16)
    f_sub = load_font(11)
    f_lbl = load_font(10)

    # Settlements
    for name, x, z, is_main in settlements:
        px, py = w2s(x, z)
        r = 12 if is_main else 5
        if is_main:
            dr.ellipse([px-r-4, py-r-4, px+r+4, py+r+4], outline=(235, 196, 98), width=2)
            dr.ellipse([px-r, py-r, px+r, py+r], fill=(168, 152, 128), outline=(30, 34, 30), width=1)
        else:
            dr.ellipse([px-r, py-r, px+r, py+r], fill=(182, 174, 154), outline=(28, 32, 28), width=1)
        dr.text((px + r + 4, py - 6), name, fill=(255, 240, 190) if is_main else (228, 236, 224), font=f_lbl)

    # Header overlay bar
    dr.rectangle([0, 0, 512, 42], fill=(18, 24, 26))
    dr.line([(0, 42), (512, 42)], fill=(214, 176, 78), width=2)
    dr.text((12, 6), title, fill=(242, 206, 112), font=f_main)
    dr.text((12, 25), subtitle, fill=(168, 202, 212), font=f_sub)

    # Compass N
    dr.text((488, 12), "N↑", fill=(242, 206, 112), font=f_sub)
    return img

# 1. Berdyansk (Azov Sea south + spit)
def berdyansk_water(dr):
    dr.rectangle([0, 178, 512, 256], fill=(32, 86, 128))
    dr.polygon([(256, 178), (242, 246), (254, 248), (272, 178)], fill=(198, 182, 138)) # Berdyansk Spit
    dr.line([(0, 178), (512, 178)], fill=(208, 194, 148), width=4) # sandy beach

img_b = draw_base(
    "БЕРДЯНСЬК", "Азовське узбережжя · Запорізька обл.",
    berdyansk_water,
    [((-300, 60), (0, 0)), ((0, 0), (265, -25)), ((-275, -245), (-195, -165)),
     ((-195, -165), (0, 0)), ((-45, -255), (0, 0)), ((45, -185), (0, 0)), ((180, -145), (0, 0))],
    [("Бердянськ", 0, 0, True), ("Приморськ", -240, 55, False), ("Андріївка", -195, -165, False),
     ("Осипенко", 45, -185, False), ("Нововасилівка", 180, -145, False),
     ("Чернігівка", -275, -245, False), ("Берестове", -45, -255, False), ("Мангуш", 265, -25, False)]
)
img_b.save(os.path.join(OUT_DIR, "berdyansk.png"), "PNG")

# 2. Kharkiv (Lopan/Kharkiv rivers + Pechenihy Reservoir + Old Saltiv)
def kharkiv_water(dr):
    dr.ellipse([435, 36, 492, 185], fill=(34, 92, 134)) # Pechenihy Reservoir / Siverskyi Donets

img_k = draw_base(
    "ХАРКІВ", "Слобожанщина · Харківська обл.",
    kharkiv_water,
    [((-70, -205), (0, 0)), ((-260, 15), (0, 0)), ((-85, 245), (0, 0)), ((25, 185), (0, 0)),
     ((0, 0), (235, 145)), ((235, 145), (310, 45)), ((0, 0), (255, -210))],
    [("Харків", 0, 0, True), ("Дергачі", -70, -205, False), ("Люботин", -260, 15, False),
     ("Мерефа", -85, 245, False), ("Чугуїв", 235, 145, False), ("Печеніги", 310, 45, False),
     ("Ст. Салтів", 255, -210, False), ("Безлюдівка", 25, 185, False)],
    river_pts=[[(-45, -240), (-15, -40), (0, 15), (18, 120), (35, 250)], [(20, -220), (5, -20), (0, 15)]]
)
img_k.save(os.path.join(OUT_DIR, "kharkiv.png"), "PNG")

# 3. Donetsk (Kalmius River + industrial ring + satellite cities)
def donetsk_water(dr):
    dr.ellipse([268, 76, 286, 175], fill=(36, 86, 122)) # Kalmius reservoir

img_d = draw_base(
    "ДОНЕЦЬК", "Промисловий центр · Донецька обл.",
    donetsk_water,
    [((15, -185), (0, 0)), ((0, 0), (165, -45)), ((165, -45), (270, 15)),
     ((165, -45), (195, -265)), ((195, -265), (275, -210)), ((0, 0), (185, 175)), ((185, 175), (295, 255))],
    [("Донецьк", 0, 0, True), ("Макіївка", 165, -45, False), ("Горлівка", 195, -265, False),
     ("Єнакієве", 275, -210, False), ("Харцизьк", 270, 15, False), ("Ясинувата", 15, -185, False),
     ("Моспине", 185, 175, False), ("Амвросіївка", 295, 255, False)],
    river_pts=[[(18, -240), (24, -40), (28, 80), (22, 240)]]
)
img_d.save(os.path.join(OUT_DIR, "donetsk.png"), "PNG")
print("Generated 3 map preview PNGs in", OUT_DIR)

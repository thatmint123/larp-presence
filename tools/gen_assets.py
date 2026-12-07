#!/usr/bin/env python3
"""Draws the PNGs the Discord application needs for the presence images.

Upload each file in the Discord Developer Portal under your application's
Rich Presence -> Art Assets, with the file name (without .png) as the asset key:
jason, lucia, leonida, freeroam, mission, fishing, driving, flying, boating,
cycling, swimming, combat, wanted, phone, cutscene, switching.
"""
import math
import os

from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(os.path.dirname(HERE), "assets")
S = 512


def sunset(top=(38, 16, 60), bottom=(255, 92, 108)):
    img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    for y in range(S):
        t = y / (S - 1)
        r = int(top[0] + (bottom[0] - top[0]) * t)
        g = int(top[1] + (bottom[1] - top[1]) * t)
        b = int(top[2] + (bottom[2] - top[2]) * t)
        d.line([(0, y), (S, y)], fill=(r, g, b, 255))
    # sun
    d.ellipse([S * 0.58, S * 0.16, S * 0.86, S * 0.44], fill=(255, 214, 140, 235))
    # palms
    for x, h in ((S * 0.16, 0.52), (S * 0.24, 0.40)):
        base = S * 0.98
        d.line([(x, base), (x + S * 0.02, base - S * h)], fill=(20, 10, 24, 255), width=9)
        top_pt = (x + S * 0.02, base - S * h)
        for ang in (-2.6, -2.1, -1.6, -1.1, 2.9):
            d.line([top_pt, (top_pt[0] + math.cos(ang) * S * 0.17, top_pt[1] + math.sin(ang) * S * 0.13)],
                   fill=(20, 10, 24, 255), width=7)
    # sea
    d.rectangle([0, S * 0.82, S, S], fill=(24, 20, 48, 255))
    for x in range(0, S, 42):
        d.arc([x, S * 0.80, x + 44, S * 0.88], 200, 340, fill=(255, 150, 170, 200), width=4)
    return img


def letter(ch, color, outline=None, with_trees=False):
    img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    # gradient + sun only, so the letter reads at 20 px
    for y in range(S):
        t = y / (S - 1)
        d.line([(0, y), (S, y)],
               fill=(int(38 + (255 - 38) * t), int(16 + (92 - 16) * t), int(60 + (108 - 60) * t), 255))
    d.ellipse([S * 0.56, S * 0.12, S * 0.88, S * 0.44], fill=(255, 214, 140, 220))
    if with_trees:
        for x, h in ((S * 0.14, 0.46), (S * 0.22, 0.34)):
            base = S * 0.99
            d.line([(x, base), (x + S * 0.02, base - S * h)], fill=(22, 10, 26, 255), width=10)
            top_pt = (x + S * 0.02, base - S * h)
            for ang in (-2.6, -2.1, -1.6, -1.1, 2.9):
                d.line([top_pt, (top_pt[0] + math.cos(ang) * S * 0.16, top_pt[1] + math.sin(ang) * S * 0.12)],
                       fill=(22, 10, 26, 255), width=8)

    from PIL import ImageFont
    font = None
    for name in ("segoeuib.ttf", "arialbd.ttf", "seguisb.ttf", "DejaVuSans-Bold.ttf"):
        try:
            font = ImageFont.truetype(name, int(S * 0.66))
            break
        except Exception:
            continue
    if font is None:
        font = ImageFont.load_default()
    if outline:
        d.text((S / 2, S / 2 + 6), ch, font=font, anchor="mm", fill=outline,
               stroke_width=14, stroke_fill=outline)
    d.text((S / 2, S / 2 + 6), ch, font=font, anchor="mm", fill=color, stroke_width=0)
    return img


def canvas(accent=(255, 255, 255)):
    img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    d.rounded_rectangle([0, 0, S - 1, S - 1], radius=90, fill=(22, 18, 34, 255))
    d.rounded_rectangle([10, 10, S - 11, S - 11], radius=82, outline=(*accent, 90), width=5)
    return img, d


def icon(name, draw):
    img, d = canvas()
    draw(d, img)
    img.save(os.path.join(OUT, name + ".png"))
    print("wrote", name)


def main():
    os.makedirs(OUT, exist_ok=True)
    letter("J", (255, 236, 210), (12, 60, 70)).save(os.path.join(OUT, "jason.png"))
    letter("L", (255, 236, 210), (120, 24, 60)).save(os.path.join(OUT, "lucia.png"))
    letter("", (255, 236, 210), None, with_trees=True).save(os.path.join(OUT, "leonida.png"))
    print("wrote jason, lucia, leonida")

    W = (245, 245, 255, 255)

    def freeroam(d, img):
        d.ellipse([96, 96, 416, 416], outline=W, width=18)
        d.polygon([(256, 132), (296, 300), (256, 280), (216, 300)], fill=W)
        d.ellipse([236, 236, 276, 276], fill=(255, 120, 150, 255))

    def mission(d, img):
        for r, wdt in ((150, 14), (100, 12), (46, 26)):
            d.ellipse([256 - r, 256 - r, 256 + r, 256 + r], outline=W, width=wdt)
        d.ellipse([244, 244, 268, 268], fill=(255, 120, 150, 255))

    def fishing(d, img):
        # A fish, plainly: body, tail, fins, eye, gill.  Reads at 20 px.
        DARK = (22, 18, 34, 255)
        d.ellipse([96, 188, 372, 344], fill=W)                     # body
        d.polygon([(356, 266), (452, 186), (452, 346)], fill=W)     # tail
        d.polygon([(196, 206), (244, 146), (300, 200)], fill=W)     # dorsal fin
        d.polygon([(214, 330), (258, 382), (304, 330)], fill=W)     # belly fin
        d.ellipse([150, 236, 184, 270], fill=DARK)                  # eye
        d.arc([180, 218, 236, 314], 300, 60, fill=DARK, width=9)    # gill
        d.line([(104, 258), (104, 276)], fill=DARK, width=7)        # mouth

    def driving(d, img):
        d.rounded_rectangle([80, 220, 432, 320], radius=34, fill=W)
        d.polygon([(150, 220), (210, 150), (302, 150), (362, 220)], fill=W)
        d.ellipse([128, 300, 208, 380], fill=(22, 18, 34, 255), outline=W, width=14)
        d.ellipse([304, 300, 384, 380], fill=(22, 18, 34, 255), outline=W, width=14)

    def flying(d, img):
        d.polygon([(256, 70), (300, 240), (256, 214), (212, 240)], fill=W)
        d.polygon([(256, 190), (420, 300), (256, 276), (92, 300)], fill=W)
        d.polygon([(256, 300), (292, 386), (256, 362), (220, 386)], fill=W)

    def boating(d, img):
        d.polygon([(96, 300), (416, 300), (356, 380), (156, 380)], fill=W)
        d.polygon([(258, 96), (258, 286), (370, 286)], fill=W)
        d.line([(258, 110), (258, 300)], fill=(255, 120, 150, 255), width=10)
        d.arc([60, 380, 200, 440], 200, 340, fill=W, width=12)

    def cycling(d, img):
        d.ellipse([92, 292, 212, 412], outline=W, width=16)
        d.ellipse([300, 292, 420, 412], outline=W, width=16)
        d.line([(152, 352), (232, 220), (330, 220), (356, 352)], fill=W, width=16)
        d.line([(232, 220), (356, 352)], fill=W, width=16)
        d.line([(210, 200), (280, 200)], fill=W, width=16)

    def swimming(d, img):
        for i, y in enumerate((180, 260, 340)):
            x0 = 80 + (i % 2) * 24
            d.arc([x0, y, x0 + 150, y + 90], 200, 340, fill=W, width=16)
            d.arc([x0 + 160, y, x0 + 310, y + 90], 200, 340, fill=W, width=16)
        d.ellipse([236, 96, 276, 136], fill=W)

    def combat(d, img):
        d.ellipse([110, 110, 402, 402], outline=W, width=16)
        d.line([(256, 60), (256, 180)], fill=W, width=16)
        d.line([(256, 332), (256, 452)], fill=W, width=16)
        d.line([(60, 256), (180, 256)], fill=W, width=16)
        d.line([(332, 256), (452, 256)], fill=W, width=16)
        d.ellipse([236, 236, 276, 276], fill=(255, 120, 150, 255))

    def wanted(d, img):
        pts = []
        for i in range(10):
            r = 190 if i % 2 == 0 else 82
            a = -math.pi / 2 + i * math.pi / 5
            pts.append((256 + math.cos(a) * r, 256 + math.sin(a) * r))
        d.polygon(pts, fill=W)

    def phone(d, img):
        d.rounded_rectangle([160, 76, 352, 436], radius=40, outline=W, width=18)
        d.line([(210, 130), (302, 130)], fill=W, width=14)
        d.line([(210, 380), (302, 380)], fill=W, width=14)
        d.ellipse([236, 396, 276, 416], fill=(255, 120, 150, 255))

    def cutscene(d, img):
        d.polygon([(90, 150), (422, 150), (402, 200), (70, 200)], fill=W)
        for x in (110, 200, 290, 380):
            d.polygon([(x, 150), (x + 40, 150), (x + 10, 200), (x - 30, 200)], fill=(22, 18, 34, 255))
        d.rectangle([100, 200, 412, 400], fill=W)
        d.polygon([(220, 240), (330, 300), (220, 360)], fill=(22, 18, 34, 255))

    def switching(d, img):
        d.arc([110, 110, 402, 402], 130, 300, fill=W, width=20)
        d.arc([110, 110, 402, 402], 310, 480, fill=W, width=20)
        d.polygon([(392, 190), (432, 250), (360, 246)], fill=W)
        d.polygon([(120, 322), (80, 262), (152, 266)], fill=W)
        d.line([(256, 216), (256, 296)], fill=(255, 120, 150, 255), width=18)

    icon("freeroam", freeroam)
    icon("mission", mission)
    icon("fishing", fishing)
    icon("driving", driving)
    icon("flying", flying)
    icon("boating", boating)
    icon("cycling", cycling)
    icon("swimming", swimming)
    icon("combat", combat)
    icon("wanted", wanted)
    icon("phone", phone)
    icon("cutscene", cutscene)
    icon("switching", switching)


if __name__ == "__main__":
    main()

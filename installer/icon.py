# SPDX-License-Identifier: GPL-3.0-or-later
# Draws src/app.ico: a sunset over a road. Only needed to change the icon: python installer/icon.py
from PIL import Image, ImageDraw
N = 512; i = Image.new('RGBA', (N, N)); d = ImageDraw.Draw(i); H = 300
for y in range(H): k = y / H; d.line((0, y, N, y), fill=(int(48 + 200 * k), int(18 + 90 * k), int(104 - 10 * k), 255))
d.ellipse((126, 90, 386, 350), fill=(255, 212, 84, 255))
for k in range(5): y = 190 + k * 24; w = 5 + k * 3; [d.line((0, y + j, N, y + j), fill=(int(48 + 200 * (y + j) / H), int(18 + 90 * (y + j) / H), int(104 - 10 * (y + j) / H), 255)) for j in range(w)]
d.rectangle((0, H, N, N), fill=(34, 28, 70, 255)); d.polygon([(246, H), (266, H), (470, N), (42, N)], fill=(92, 78, 140, 255))
for a, b in ((0, .1), (.2, .38), (.56, .95)):
    p = lambda t, s: (256 + s * (1.5 + 15 * t), H + (N - H) * t); d.polygon([p(a, -1), p(a, 1), p(b, 1), p(b, -1)], fill=(255, 255, 255, 255))
for s in (-1, 1): d.polygon([(256 + s * 10, H), (256 + s * 13, H), (256 + s * 236, N), (256 + s * 206, N)], fill=(226, 48, 48, 255))
m = Image.new('L', (N, N), 0); ImageDraw.Draw(m).rounded_rectangle((0, 0, N - 1, N - 1), 92, fill=255); i.putalpha(m)
# From 48 pixels up it has the lines of a CRT screen, one every four pixels; in the small sizes they would only be a blur
def at(s):
    o = i.resize((s, s), Image.LANCZOS)
    if s >= 48:
        p = o.load()
        for y in range(s):
            k = (1.12, 1.0, .62, 1.0)[y % 4]
            for x in range(s): r, g, b, a = p[x, y]; p[x, y] = (min(255, int(r * k)), min(255, int(g * k)), min(255, int(b * k)), a)
    return o
z = [at(s) for s in (256, 128, 112, 64, 56, 48, 32, 24, 16)]; z[0].save('src/app.ico', sizes=[q.size for q in z], append_images=z[1:])

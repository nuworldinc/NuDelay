#!/usr/bin/env python3
"""NuDelay face assets EXTRACTED FROM THE APPROVED ARTWORK (Victor).

Per the Polish Rule / NuLevel face method, the metalwork is not drawn or
procedurally approximated: every finish asset below is cropped at native
resolution from the approved stills themselves
  live:     face--nudelay-v1.png           (1920x1280)
  bypassed: face--nudelay-v1--bypassed.png (1920x1280, same geometry)
Live elements (delay trace, ducking curve, chips, pills, meters, knob
pointer lines) stay code-drawn from real engine state on top.

Centres measured from the NuDelay stills by pixel content (warm-gold /
silver blob analysis, Dec 2026): TIME (504,1091), FEEDBACK (705,1092),
DUCKING (960,1092), TONE (1191,1092), MIX (1386,1092) — main knobs
r~57; OUTPUT (1545,1094) — the smaller meter-bay knob, r~46. Corner
screws at the family positions (74,160) etc.

Assets:
  knob.png / knob_grey.png
      DUCKING knob, centre (960,1092), r=58 circular crop (largest,
      cleanest of the machined knobs; radially symmetric, shared by all
      editor knobs like NuShine/NuDouble).
  screw.png / screw_grey.png
      Top-left corner screw, centre (74,160), r=26 circular crop.
  face_bg.png / face_bg_grey.png
      Brushed black-metal face texture: clean 360x98 patch
      (x 80..440, y 22..120 — plain brushed header metal), mirror-tiled
      to 2048x1280 so no seam shows (same method as NuDouble/NuShine).
  panel_tex.png / panel_tex_grey.png
      Hero-panel black bevel surface: strip x 300..700, y 150..174
      from the approved panel's top bevel.
"""
from PIL import Image, ImageDraw, ImageFilter

SRC = "/home/hatch/workspace/goals/pro-tools-noise-reduction-plugin-nuvox/files/pro-tools-plugin/new-faces-design/"
OUT = __file__.rsplit("/", 1)[0] + "/"

live = Image.open(SRC + "face--nudelay-v1.png").convert("RGB")
grey = Image.open(SRC + "face--nudelay-v1--bypassed.png").convert("RGB")
assert live.size == grey.size == (1920, 1280)


def save(img, name):
    img.save(OUT + name)
    print(name, img.size)


def circle_crop(img, cx, cy, r, pad=3):
    S = (r + pad) * 2
    crop = img.crop((cx - r - pad, cy - r - pad, cx + r + pad, cy + r + pad)).convert("RGBA")
    mask = Image.new("L", (S, S), 0)
    d = ImageDraw.Draw(mask)
    d.ellipse([pad, pad, pad + 2 * r, pad + 2 * r], fill=255)
    mask = mask.filter(ImageFilter.GaussianBlur(1.2))
    crop.putalpha(mask)
    return crop


save(circle_crop(live, 960, 1092, 58), "knob.png")
save(circle_crop(grey, 960, 1092, 58), "knob_grey.png")
save(circle_crop(live, 74, 160, 26), "screw.png")
save(circle_crop(grey, 74, 160, 26), "screw_grey.png")


def face_bg(img):
    patch = img.crop((80, 22, 440, 120))
    W, H = 2048, 1280
    out = Image.new("RGB", (W, H))
    tile = patch.resize((512, 160))
    flip_x = tile.transpose(Image.FLIP_LEFT_RIGHT)
    flip_y = tile.transpose(Image.FLIP_TOP_BOTTOM)
    flip_xy = tile.transpose(Image.ROTATE_180)
    # Proper 2x2 mirror tiling: the variant at each block is chosen by
    # (column parity, row parity), so EVERY tile boundary is a mirror
    # edge and the plate is one continuous brushed surface with no seam.
    for by, ty in enumerate(range(0, H, 160)):
        for bx, tx in enumerate(range(0, W, 512)):
            if bx % 2 == 0 and by % 2 == 0:
                t = tile
            elif bx % 2 == 1 and by % 2 == 0:
                t = flip_x
            elif bx % 2 == 0:
                t = flip_y
            else:
                t = flip_xy
            out.paste(t, (tx, ty))
    return out.convert("RGBA")


save(face_bg(live), "face_bg.png")
save(face_bg(grey), "face_bg_grey.png")
save(live.crop((300, 150, 700, 174)).convert("RGBA"), "panel_tex.png")
save(grey.crop((300, 150, 700, 174)).convert("RGBA"), "panel_tex_grey.png")
print("done")

#!/usr/bin/env python3
"""Generates the panel artwork and the matching widget positions (as CVSpeak's tools/make_panel.py).

    make panel          writes res/Bytebeat.svg and src/panel_layout.hpp
    make panel-preview  also draws component outlines into build/panel_preview.png

The layout below is the single source of truth, in mm from the panel's top-left corner. The VCV widgets read it
through src/panel_layout.hpp; the KiCad board and front panel will read it too (as CVSpeak's hardware scripts do).

Labels use CVSpeak's 5x7 pixel font (tools/font5x7.py), drawn as paths because Rack's SVG renderer ignores <text>.
Two colours, so it can become an FR4 panel at JLC: red mask, white silk. Only stdlib Python is needed.
"""

import os
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from font5x7 import FONT  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# ---- look -------------------------------------------------------------------

W, H = 12 * 5.08, 128.5        # 12 HP on the VCV grid
HW_PANEL_W = 60.6              # Doepfer 12 HP metal panel (for the KiCad front panel, later)
HW_HOLES_X = (7.5, 7.5 + 9 * 5.08)
HW_HOLES_Y = (3.0, H - 3.0)
RED = "#c4312a"                # solder mask
WHITE = "#f3efe4"              # silkscreen
PX = 0.30                      # label pixel size: 2.1 mm capitals
TITLE_PX = 0.62

KINDS = {   # visual radius (mm), C++ name suffix
    "knob":   dict(r=5.1, suffix="Knob"),
    "button": dict(r=4.8, suffix="Button"),     # 12 mm DAIER tact, 9 mm cap in a 9.6 mm hole (as CVSpeak)
    "in":     dict(r=4.0, suffix="In"),
    "out":    dict(r=4.0, suffix="Out"),
    "light":  dict(r=1.6, suffix="Light"),      # 3 mm LED in a 3.2 mm hole
}
LABEL_GAP = 0.8

# ---- layout (mm) --------------------------------------------------------------

X3 = [11.0, W / 2, W - 11.0]                   # knob columns
X4 = [8.5, 23.2, 37.8, 52.5]                   # jack columns
# Rows (2026-12-09) fit the real parts (hardware/scripts): Alpha RD901F pots (courtyard 5.1 above / 8.7 below the
# shaft), 12 mm buttons, 3 mm LEDs, PJ398SM jacks 13.5 apart (as CVSpeak). The Pico 2 lies across the back with its
# pin rows at y 28.28 and 46.06, in the gaps between the pot rows. The ALGO LEDs stand in a column between ALGO and
# PITCH (binary, 8 at the top); one red/green LED between LINK and A/B shows green = A, red = B, amber = linked.
ALGO_LED_X = (X3[0] + X3[1]) / 2

ITEMS = [
    ("knob", "Algo", X3[0], 18.0, "ALGO"),
    ("knob", "Pitch", X3[1], 18.0, "PITCH"),
    ("knob", "Spread", X3[2], 18.0, "SPREAD"),
    ("light", "Algo8", ALGO_LED_X, 13.6, ""),
    ("light", "Algo4", ALGO_LED_X, 17.6, ""),
    ("light", "Algo2", ALGO_LED_X, 21.6, ""),
    ("light", "Algo1", ALGO_LED_X, 25.6, ""),
    ("knob", "A", X3[0], 35.5, "A"),
    ("knob", "B", X3[1], 35.5, "B"),
    ("knob", "C", X3[2], 35.5, "C"),
    ("light", "FxDelay", 5.0, 53.5, "DLY"),
    ("light", "FxXmod", 11.0, 53.5, "XOR"),
    ("light", "FxCrush", 17.0, 53.5, "BIT"),
    ("knob", "FxTime", X3[1], 53.5, "TIME"),
    ("knob", "FxAmount", X3[2], 53.5, "AMOUNT"),
    ("button", "Fx", X3[0], 69.8, "FX"),
    ("button", "Link", X3[1], 69.8, "LINK"),
    ("light", "Status", (X3[1] + X3[2]) / 2, 69.8, ""),
    ("button", "Edit", X3[2], 69.8, "A/B"),
    ("in", "AlgoCv", X4[0], 84.5, "ALGO"),
    ("in", "ACv", X4[1], 84.5, "A"),
    ("in", "BCv", X4[2], 84.5, "B"),
    ("in", "CCv", X4[3], 84.5, "C"),
    ("in", "PitchCv", X4[0], 98.0, "PITCH"),
    ("in", "SpreadCv", X4[1], 98.0, "SPREAD"),
    ("in", "TimeCv", X4[2], 98.0, "TIME"),
    ("in", "FxCv", X4[3], 98.0, "AMOUNT"),
    ("in", "Reset", X4[0], 111.5, "RESET"),
    ("in", "Clock", X4[1], 111.5, "CLOCK"),
    ("out", "OutA", X4[2], 111.5, "OUT A"),
    ("out", "OutB", X4[3], 111.5, "OUT B"),
]

# Effects that light two neighbouring LEDs: the label sits below, between them. (text, centre x, bottom y)
PAIR_LABELS = [("LPG", 8.0, 58.0), ("FLT", 14.0, 58.0)]

OUT_BOX = (X4[2] - 6.8, 104.1, X4[3] - X4[2] + 13.6, 12.8)

# ---- pixel font ---------------------------------------------------------------


def text_width(s, px):
    return (len(s) * 6 - 1) * px if s else 0.0


def text_path(s, x, y, px):
    """Path data for text with its top-left at (x, y): one rect per run of pixels."""
    d = []
    for i, ch in enumerate(s.upper()):
        rows = FONT.get(ch, FONT["?"])
        gx = x + i * 6 * px
        for r, row in enumerate(rows):
            c = 0
            while c < 5:
                if row[c] != "#":
                    c += 1
                    continue
                start = c
                while c < 5 and row[c] == "#":
                    c += 1
                d.append(f"M{gx + start * px:.3f} {y + r * px:.3f}h{(c - start) * px:.3f}v{px:.3f}h{-(c - start) * px:.3f}z")
    return "".join(d)


def label(s, cx, bottom, px=PX, fill=WHITE):
    x = cx - text_width(s, px) / 2
    return f'<path fill="{fill}" d="{text_path(s, x, bottom - 7 * px, px)}"/>'


# ---- output -------------------------------------------------------------------


def panel_svg(preview=False):
    out = []
    a = out.append
    a('<?xml version="1.0" encoding="UTF-8"?>')
    a("<!-- Generated by tools/make_panel.py. Edit the layout there and run `make panel`. -->")
    if preview:
        pad = (H - W) / 2
        a(f'<svg xmlns="http://www.w3.org/2000/svg" width="{H}mm" height="{H}mm" viewBox="{-pad:.3f} 0 {H} {H}">')
        a(f'<rect x="{-pad:.3f}" y="0" width="{H}" height="{H}" fill="#777"/>')
    else:
        a(f'<svg xmlns="http://www.w3.org/2000/svg" width="{W:.3f}mm" height="{H}mm" viewBox="0 0 {W:.3f} {H}">')
    a(f'<rect x="0" y="0" width="{W:.3f}" height="{H}" fill="{RED}"/>')
    a(label("BYTEBEAT", W / 2, 6.6, TITLE_PX))
    x, y, w, h = OUT_BOX
    a(f'<rect x="{x:.3f}" y="{y}" width="{w:.3f}" height="{h:.3f}" rx="1.6" fill="{WHITE}"/>')
    for kind, name, cx, cy, text in ITEMS:
        r = KINDS[kind]["r"]
        if text:
            a(label(text, cx, cy - r - LABEL_GAP, fill=RED if kind == "out" else WHITE))
        if preview:
            a(f'<circle cx="{cx:.3f}" cy="{cy}" r="{r}" fill="#222" stroke="#888" stroke-width="0.2"/>')
    for text, cx, bottom in PAIR_LABELS:
        a(label(text, cx, bottom))
    a("</svg>")
    return "\n".join(out) + "\n"


def layout_hpp():
    lines = [
        "#pragma once",
        "// Generated by tools/make_panel.py, together with res/Bytebeat.svg. Edit the",
        "// layout there and run `make panel`. Positions in mm from the panel's top-left.",
        "",
        "namespace panel {",
        "",
        "struct Mm {",
        "    float x, y;",
        "};",
        "",
    ]
    for kind, name, cx, cy, _ in ITEMS:
        lines.append(f"constexpr Mm k{name}{KINDS[kind]['suffix']}{{{cx:.3f}f, {cy:.3f}f}};")
    lines += ["", "}  // namespace panel", ""]
    return "\n".join(lines)


def check_overlaps():
    """Fails if two component bodies, or a label and a body, overlap."""
    boxes = []
    for kind, name, cx, cy, text in ITEMS:
        r = KINDS[kind]["r"]
        boxes.append((name + " body", cx - r, cy - r, cx + r, cy + r))
        if text:
            w = text_width(text, PX)
            b = cy - r - LABEL_GAP
            boxes.append((name + " label", cx - w / 2, b - 7 * PX, cx + w / 2, b))
    for text, cx, bottom in PAIR_LABELS:
        w = text_width(text, PX)
        boxes.append((text + " label", cx - w / 2, bottom - 7 * PX, cx + w / 2, bottom))
    boxes.append(("title", W / 2 - text_width("BYTEBEAT", TITLE_PX) / 2, 6.6 - 7 * TITLE_PX,
                  W / 2 + text_width("BYTEBEAT", TITLE_PX) / 2, 6.6))
    problems = []
    for i in range(len(boxes)):
        for j in range(i + 1, len(boxes)):
            n1, a0, a1, a2, a3 = boxes[i]
            n2, b0, b1, b2, b3 = boxes[j]
            if a0 < b2 and b0 < a2 and a1 < b3 and b1 < a3:
                problems.append(f"{n1} overlaps {n2}")
    for name, x0, y0, x1, y1 in boxes:
        if x0 < 0.5 or x1 > W - 0.5:
            problems.append(f"{name} is off the panel")
        if y0 < 10.0 and "title" not in name:
            problems.append(f"{name} is in the top rail zone")
        if y1 > H - 10.0:
            problems.append(f"{name} is in the bottom rail zone")
    return problems


def main():
    problems = check_overlaps()
    if problems:
        sys.exit("make_panel.py: layout problems:\n  " + "\n  ".join(problems))
    open(os.path.join(ROOT, "res/Bytebeat.svg"), "w").write(panel_svg())
    open(os.path.join(ROOT, "src/panel_layout.hpp"), "w").write(layout_hpp())
    print("wrote res/Bytebeat.svg and src/panel_layout.hpp")
    if "--preview" in sys.argv:
        build = os.path.join(ROOT, "build")
        os.makedirs(build, exist_ok=True)
        svg = os.path.join(build, "panel_preview.svg")
        open(svg, "w").write(panel_svg(preview=True))
        subprocess.run(["qlmanage", "-t", "-s", "1000", "-o", build, svg],
                       check=False, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        png = svg + ".png"
        if os.path.exists(png):
            os.replace(png, os.path.join(build, "panel_preview.png"))
            print("wrote build/panel_preview.png")


if __name__ == "__main__":
    main()

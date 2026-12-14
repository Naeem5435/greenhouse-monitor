"""Draw a preview of the STM32 screen from the firmware's own layout file.

Reads stm32/Core/Inc/display_layout.h and draws the same boxes and text the
firmware's display.c draws. When ST's font tables are present (after
stm32/fetch_st_sources.py) it uses those exact bitmaps; otherwise it falls back
to a monospace system font of the same cell size.

usage: python tools/draw_screen.py [out.png]
"""
import os
import re
import sys

from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LAYOUT = os.path.join(ROOT, "stm32", "Core", "Inc", "display_layout.h")
FONTS = os.path.join(os.environ.get("ST_SOURCES") or os.path.join(ROOT, "stm32", "third_party", "STM32CubeF4"),
                     "Utilities", "Fonts")
W, H, SCALE = 240, 320, 3

L = {}
for name, value in re.findall(r"#define\s+(\w+)\s+(0x[0-9A-Fa-f]+|\d+)u?", open(LAYOUT).read()):
    L[name] = int(value, 0)


def rgb(argb):
    return ((argb >> 16) & 255, (argb >> 8) & 255, argb & 255)


class BitmapFont:
    """One of ST's fixed-size fonts, read from its font<N>.c table."""

    def __init__(self, size, width, height):
        self.w, self.h = width, height
        self.glyphs = None
        path = os.path.join(FONTS, f"font{size}.c")
        if os.path.exists(path):
            src = open(path).read()
            table = src[src.index("Table"):]
            data = [int(x, 16) for x in re.findall(r"0x([0-9A-Fa-f]{2})", table)]
            per_row = (width + 7) // 8
            per_char = per_row * height
            self.glyphs = [data[i * per_char:(i + 1) * per_char] for i in range(95)]
            self.per_row = per_row
        else:
            self.ttf = ImageFont.truetype("consolab.ttf", int(height * 0.92))

    def draw(self, img, x, y, text, fg, bg):
        d = ImageDraw.Draw(img)
        d.rectangle([x, y, x + self.w * len(text) - 1, y + self.h - 1], fill=bg)
        for i, ch in enumerate(text):
            cx = x + i * self.w
            if self.glyphs:
                g = self.glyphs[ord(ch) - 32]
                for row in range(self.h):
                    bits = 0
                    for b in range(self.per_row):
                        bits = (bits << 8) | g[row * self.per_row + b]
                    total = self.per_row * 8
                    for col in range(self.w):
                        if bits & (1 << (total - 1 - col)):
                            img.putpixel((cx + col, y + row), fg)
            else:
                d.text((cx + self.w / 2, y + self.h / 2), ch, font=self.ttf, fill=fg, anchor="mm")


F24, F16, F12 = BitmapFont(24, 17, 24), BitmapFont(16, 11, 16), BitmapFont(12, 7, 12)


def draw(frame, stale=False, status=None):
    img = Image.new("RGB", (W, H), rgb(L["COL_BG"]))
    d = ImageDraw.Draw(img)
    bg = rgb(L["COL_BG"])
    muted = rgb(L["COL_MUTED"])
    fg = muted if stale else rgb(L["COL_TEXT"])

    def text(font, x, y, s, color, width, back=bg):
        font.draw(img, x, y, s.ljust(width)[:width], color, back)

    # fixed parts (display_init)
    d.rectangle([0, 0, W - 1, L["HDR_H"] - 1], fill=rgb(L["COL_PANEL"]))
    text(F16, L["TITLE_X"], L["TITLE_Y"], "GREENHOUSE", rgb(L["COL_TEXT"]), 10, rgb(L["COL_PANEL"]))
    for key, s in (("TEMP", "TEMPERATURE"), ("HUM", "HUMIDITY"),
                   ("MOIST", "SOIL MOISTURE"), ("LIGHT", "LIGHT")):
        text(F12, L[key + "_LABEL_X"], L[key + "_LABEL_Y"], s, muted, len(s))
    bx, by, bw, bh = L["BAR_X"], L["BAR_Y"], L["BAR_W"], L["BAR_H"]
    d.rectangle([bx, by, bx + bw, by + bh], outline=rgb(L["COL_LINE"]))
    d.line([12, L["DIVIDER_Y"], 12 + 216, L["DIVIDER_Y"]], fill=rgb(L["COL_LINE"]))
    for i, name in enumerate(("pump", "bulb", "fan")):
        text(F12, L["ROW_NAME_X"], L["ROW_Y0"] + i * L["ROW_STEP"] + 10, name, muted, len(name))

    # values (display_show)
    t = frame.get("T")
    text(F24, L["TEMP_X"], L["TEMP_Y"], "--.- C" if t is None else f"{t:.1f} C", fg, 7)
    h = frame.get("H")
    text(F24, L["HUM_X"], L["HUM_Y"], "-- %" if h is None else f"{h} %", fg, 5)
    m = frame.get("S")
    text(F24, L["MOIST_X"], L["MOIST_Y"], "-- %" if m is None else f"{m} %", fg, 5)
    dark = frame.get("D")
    text(F24, L["LIGHT_X"], L["LIGHT_Y"], "--" if dark is None else ("DARK" if dark else "LIGHT"), fg, 5)
    if m is not None:
        inner = bw - 4
        fill = inner * m // 100
        col = rgb(L["COL_WARN"]) if m < L["MOIST_DRY_PCT"] else rgb(L["COL_ACCENT"])
        if stale:
            col = muted
        if fill:
            d.rectangle([bx + 2, by + 2, bx + 2 + fill - 1, by + bh - 4 + 2 - 1], fill=col)
    for i, (letter, key) in enumerate((("P", "P"), ("B", "B"), ("F", "F"))):
        y = L["ROW_Y0"] + i * L["ROW_STEP"]
        on = frame.get(key, 0)
        s = L["ROW_BOX_SIZE"]
        d.rectangle([L["ROW_BOX_X"], y, L["ROW_BOX_X"] + s - 1, y + s - 1],
                    fill=rgb(L["COL_ON"] if on else L["COL_OFF"]))
        text(F24, L["ROW_TEXT_X"], y + 3, f"{letter}: {'ON' if on else 'OFF'}", fg, 6)

    # footer and dot (display_status)
    msg, col, dot = status
    text(F12, L["FOOT_X"], L["FOOT_Y"], msg, rgb(L[col]), 32)
    r = L["DOT_R"]
    d.ellipse([L["DOT_X"] - r, L["DOT_Y"] - r, L["DOT_X"] + r, L["DOT_Y"] + r], fill=rgb(L[dot]))
    return img


def framed(screens, captions):
    """Screens side by side at 3x, each in a dark bezel with a caption."""
    pad, bez, cap = 36, 14, 44
    sw, sh = W * SCALE, H * SCALE
    out = Image.new("RGB", (pad + len(screens) * (sw + 2 * bez + pad), sh + 2 * bez + 2 * pad + cap),
                    (238, 241, 245))
    d = ImageDraw.Draw(out)
    label_font = ImageFont.truetype("segoeui.ttf", 26)
    for i, (scr, caption) in enumerate(zip(screens, captions)):
        x = pad + i * (sw + 2 * bez + pad)
        d.rounded_rectangle([x, pad, x + sw + 2 * bez, pad + sh + 2 * bez], radius=16, fill=(24, 28, 34))
        out.paste(scr.resize((sw, sh), Image.NEAREST), (x + bez, pad + bez))
        d.text((x + bez + sw / 2, pad + sh + 2 * bez + 30), caption, font=label_font,
               fill=(60, 70, 82), anchor="mm")
    return out


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "docs", "screen_preview.png")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    normal = draw({"T": 27.5, "H": 55, "S": 62, "D": 0, "P": 0, "B": 0, "F": 0},
                  status=("RX 152  ERR 0  1s ago", "COL_MUTED", "COL_ON"))
    dry = draw({"T": 31.2, "H": 48, "S": 24, "D": 1, "P": 1, "B": 1, "F": 1},
               status=("RX 310  ERR 1  0s ago", "COL_MUTED", "COL_ON"))
    lost = draw({"T": 31.2, "H": 48, "S": 24, "D": 1, "P": 0, "B": 0, "F": 0}, stale=True,
                status=("NO DATA FOR 9s - CHECK PD2", "COL_BAD", "COL_BAD"))
    framed([normal, dry, lost],
           ["Normal", "Dry soil, hot, dark", "ESP8266 link lost"]).save(out)
    normal.save(out.replace(".png", "_240x320.png"))
    print("wrote", out, "(ST fonts)" if F24.glyphs else "(system font fallback)")


if __name__ == "__main__":
    main()

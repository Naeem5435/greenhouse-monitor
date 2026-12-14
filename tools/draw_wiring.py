"""Draw the wiring diagram as SVG (docs/wiring.svg).

Pin names match esp8266/greenhouse_esp8266.ino and stm32/Core/Inc/board.h.
The STM32 board drawing shows the screen preview from draw_screen.py.

usage: python tools/draw_wiring.py
"""
import base64
import os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "docs", "wiring.svg")
SCREEN = os.path.join(ROOT, "docs", "screen_preview_240x320.png")

W, H = 1500, 920
INK, MUTED, LINE = "#0F1B2A", "#5B6B7C", "#C9D3DD"
POWER, GROUND, SIGNAL, LINK = "#C0392B", "#2E3640", "#0A7488", "#A86A12"
FONT = "IBM Plex Sans, Segoe UI, Arial, sans-serif"
MONO = "IBM Plex Mono, Consolas, monospace"

parts = []


def add(s):
    parts.append(s)


def box(x, y, w, h, title, sub=None, fill="#FFFFFF"):
    add(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="10" fill="{fill}" stroke="{INK}" stroke-width="2"/>')
    add(f'<text x="{x + 16}" y="{y + 30}" font-family="{FONT}" font-size="19" font-weight="600" fill="{INK}">{title}</text>')
    if sub:
        add(f'<text x="{x + 16}" y="{y + 52}" font-family="{FONT}" font-size="14" fill="{MUTED}">{sub}</text>')


def pin(x, y, name, side):
    """A pin on a box edge; side 'l' or 'r' says which edge it sits on."""
    add(f'<circle cx="{x}" cy="{y}" r="5" fill="#FFFFFF" stroke="{INK}" stroke-width="2"/>')
    if side == "l":
        add(f'<text x="{x + 12}" y="{y + 5}" font-family="{MONO}" font-size="15" fill="{INK}">{name}</text>')
    else:
        add(f'<text x="{x - 12}" y="{y + 5}" font-family="{MONO}" font-size="15" fill="{INK}" text-anchor="end">{name}</text>')


def wire(points, color, width=3):
    d = " ".join(f"{'M' if i == 0 else 'L'}{x},{y}" for i, (x, y) in enumerate(points))
    add(f'<path d="{d}" fill="none" stroke="{color}" stroke-width="{width}" stroke-linejoin="round"/>')


def dot(x, y, color):
    add(f'<circle cx="{x}" cy="{y}" r="5" fill="{color}"/>')


def label(x, y, text, color=MUTED, size=14, anchor="start", weight="400"):
    add(f'<text x="{x}" y="{y}" font-family="{FONT}" font-size="{size}" fill="{color}" '
        f'text-anchor="{anchor}" font-weight="{weight}">{text}</text>')


# title
label(40, 52, "Greenhouse monitor: wiring", INK, 28, weight="700")
label(40, 80, "NodeMCU ESP8266 reads the sensors and decides; STM32F429I-DISC1 shows the readings and drives the relays.", MUTED, 16)

# sensors
SX, SW = 40, 250
sensors = [
    ("DHT11", "temperature and humidity", 130, [("VCC", "p"), ("DATA", "s"), ("GND", "g")]),
    ("Soil moisture sensor", "probe + module", 330, [("VCC", "p"), ("AO", "s"), ("GND", "g")]),
    ("Light sensor module", "LDR, digital output", 530, [("VCC", "p"), ("DO", "s"), ("GND", "g")]),
]
RAIL_V, RAIL_G = 400, 440
ESP_X, ESP_W = 520, 210
esp_pin_y = {}
for title, sub, y, pins in sensors:
    box(SX, y, SW, 140, title, sub)
    for i, (name, kind) in enumerate(pins):
        py = y + 72 + i * 26
        pin(SX + SW, py, name, "r")
        if kind == "p":
            wire([(SX + SW, py), (RAIL_V, py)], POWER)
            dot(RAIL_V, py, POWER)
        elif kind == "g":
            wire([(SX + SW, py), (RAIL_G, py)], GROUND)
            dot(RAIL_G, py, GROUND)
        else:
            esp_pin_y[title] = py
            wire([(SX + SW, py), (ESP_X, py)], SIGNAL)

# ESP8266
box(ESP_X, 110, ESP_W, 600, "NodeMCU ESP8266", None, "#F4F8FB")
pin(ESP_X, 150, "3V3", "l")
pin(ESP_X, 180, "GND", "l")
pin(ESP_X, esp_pin_y["DHT11"], "D5", "l")
pin(ESP_X, esp_pin_y["Soil moisture sensor"], "A0", "l")
pin(ESP_X, esp_pin_y["Light sensor module"], "D6", "l")
wire([(ESP_X, 150), (RAIL_V, 150), (RAIL_V, 202)], POWER)
wire([(RAIL_V, 202), (RAIL_V, 602)], POWER)
wire([(ESP_X, 180), (RAIL_G, 180), (RAIL_G, 654)], GROUND)
label(RAIL_V - 6, 128, "3.3 V", POWER, 14, "end")
label(RAIL_G + 6, 128, "GND", GROUND, 14)
ESP_R = ESP_X + ESP_W
pin(ESP_R, 450, "D4 (TX1)", "r")
pin(ESP_R, 490, "GND", "r")
label(ESP_X + 16, 672, "Wi-Fi + Blynk app", MUTED, 13)
label(ESP_X + 16, 692, "powered by its USB cable", MUTED, 13)

# STM32 board
STM_X, STM_W, STM_Y, STM_H = 880, 290, 110, 620
box(STM_X, STM_Y, STM_W, STM_H, "STM32F429I-DISC1", None, "#F4F8FB")
if os.path.exists(SCREEN):
    data = base64.b64encode(open(SCREEN, "rb").read()).decode()
    add(f'<rect x="{STM_X + 64}" y="{STM_Y + 70}" width="162" height="216" rx="4" fill="#1A1F26"/>')
    add(f'<image x="{STM_X + 69}" y="{STM_Y + 75}" width="152" height="203" '
        f'href="data:image/png;base64,{data}" image-rendering="pixelated"/>')
pin(STM_X, 450, "PD2 (UART5 RX)", "l")
pin(STM_X, 490, "GND", "l")
wire([(ESP_R, 450), (STM_X, 450)], LINK)
wire([(ESP_R, 490), (STM_X, 490)], GROUND)
label((ESP_R + STM_X) / 2, 438, "9600 baud", LINK, 13, "middle")
label((ESP_R + STM_X) / 2, 514, "common ground", GROUND, 13, "middle")
STM_R = STM_X + STM_W
relay_pins = [("PE2", 550), ("PE3", 590), ("PE4", 630), ("5V", 670), ("GND", 710)]
for name, py in relay_pins:
    pin(STM_R, py, name, "r")
label(STM_X + 16, 692, "screen + relay control", MUTED, 13)
label(STM_X + 16, 712, "powered by its mini-USB cable", MUTED, 13)

# relay module
RX, RW = 1290, 170
box(RX, 500, RW, 240, "Relay module", None)
names = ["IN1", "IN2", "IN3", "VCC", "GND"]
for (stm_name, py), name in zip(relay_pins, names):
    pin(RX, py, name, "l")
    color = POWER if name == "VCC" else GROUND if name == "GND" else SIGNAL
    wire([(STM_R, py), (RX, py)], color)

# loads
loads = [("Pump", "K1"), ("Fan", "K2"), ("Bulb", "K3")]
for i, (name, k) in enumerate(loads):
    lx = 1222 + i * 84
    add(f'<rect x="{lx}" y="790" width="72" height="44" rx="8" fill="#FFFFFF" stroke="{INK}" stroke-width="2"/>')
    label(lx + 36, 818, name, INK, 15, "middle", "600")
    wire([(lx + 36, 790), (lx + 36, 765), (RX + 30 + i * 55, 765), (RX + 30 + i * 55, 740)], MUTED, 2)
    label(RX + 30 + i * 55 + 6, 758, k, MUTED, 12)

# notes
notes = [
    "Relay contacts (COM / NO) switch the pump, fan and bulb on their own supply; nothing heavy runs through the boards.",
    "IN1 pump, IN2 fan, IN3 bulb. Most blue relay modules switch on when IN is low (RELAY_ACTIVE_LOW in board.h).",
    "The ESP8266 and STM32 grounds must be connected, or the serial link will not work. One frame is sent every 2 s.",
]
for i, n in enumerate(notes):
    label(40, 830 + i * 24, n, MUTED, 14)

# legend
lx, ly = 40, 780
for i, (name, color) in enumerate((("power", POWER), ("ground", GROUND), ("sensor / relay signal", SIGNAL), ("ESP8266 to STM32 link", LINK))):
    x = lx + i * 190
    wire([(x, ly), (x + 34, ly)], color)
    label(x + 42, ly + 5, name, INK, 14)

svg = (f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}">'
       f'<rect width="{W}" height="{H}" fill="#FFFFFF"/>' + "".join(parts) + "</svg>")
os.makedirs(os.path.dirname(OUT), exist_ok=True)
open(OUT, "w", encoding="utf-8").write(svg)
print("wrote", OUT)

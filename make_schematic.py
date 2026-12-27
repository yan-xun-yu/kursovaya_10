# -*- coding: utf-8 -*-
"""Принципиальная схема варианта 10 — цифровой делитель частоты."""
from PIL import Image, ImageDraw, ImageFont
import math

W, H = 1200, 940
img = Image.new("RGB", (W, H), "white")
d = ImageDraw.Draw(img)

INK = (25, 25, 25)
BLUE = (222, 236, 252)
GREEN = (25, 140, 55)
RED = (200, 40, 40)
GREY = (110, 110, 110)

def F(sz, bold=False):
    for name in (("arialbd.ttf", "arial.ttf") if bold else ("arial.ttf",)):
        try:
            return ImageFont.truetype(name, sz)
        except Exception:
            pass
    return ImageFont.load_default()

def L(x1, y1, x2, y2, c=INK, w=2):
    d.line([(x1, y1), (x2, y2)], fill=c, width=w)

def R(x, y, w, h, fill=None, out=INK):
    d.rectangle([x, y, x + w, y + h], fill=fill, outline=out, width=2)

def T(x, y, s, sz=13, c=INK, bold=False, anchor="la"):
    d.text((x, y), s, font=F(sz, bold), fill=c, anchor=anchor)

def DOT(x, y, r=4):
    d.ellipse([x - r, y - r, x + r, y + r], fill=INK)

def GND(x, y):
    L(x, y, x, y + 14); L(x - 11, y + 14, x + 11, y + 14)
    L(x - 7, y + 20, x + 7, y + 20); L(x - 3, y + 26, x + 3, y + 26)
    T(x + 16, y + 14, "GND", 11, GREY)

def VCC(x, y, label="3V3"):
    L(x, y, x, y - 14); L(x - 9, y - 14, x + 9, y - 14)
    T(x + 13, y - 26, label, 12, GREY)

def ARROW(x1, y1, x2, y2, c=INK, w=2, size=9):
    L(x1, y1, x2, y2, c, w)
    ang = math.atan2(y2 - y1, x2 - x1)
    a = math.radians(25)
    p1 = (x2 - size * math.cos(ang - a), y2 - size * math.sin(ang - a))
    p2 = (x2 - size * math.cos(ang + a), y2 - size * math.sin(ang + a))
    d.polygon([(x2, y2), p1, p2], fill=c)

# ---- заголовок ----
T(40, 26, "Вариант 10. Цифровой делитель частоты с программируемым коэффициентом деления", 20, INK, True)
T(40, 56, "Принципиальная схема соединений (NUCLEO-F429ZI + внешние элементы)", 13, GREY)

# ---- NUCLEO ----
R(60, 110, 320, 620, fill=BLUE)
T(74, 124, "NUCLEO-F429ZI", 16, INK, True)
T(74, 146, "STM32F429ZI (MB1137)", 12, GREY)

pins = [
    ("PB6",  "TIM4_CH1 (сигнал)",   180),
    ("PA0",  "TIM2_ETR (счёт)",     260),
    ("PA1",  "ADC1_IN1 (потенц.)",  360),
    ("PB14", "GPIO выход (LED)",    500),
    ("PC13", "Кнопка B1 (сброс)",   610),
    ("PC0",  "Кнопка режим",        700),
]
for name, func, y in pins:
    T(368, y - 11, name, 14, INK, True, "ra")
    T(368, y + 5, func, 10, GREY, False, "ra")
    L(380, y, 420, y)

# ---- перемычка PB6 -> PA0 ----
PB6Y, PA0Y = 180, 260
L(420, PB6Y, 480, PB6Y); L(480, PB6Y, 480, PA0Y); L(480, PA0Y, 420, PA0Y)
DOT(480, PB6Y, 3); DOT(480, PA0Y, 3)
T(492, 212, "перемычка", 12, GREEN)
T(492, 228, "PB6 → PA0", 12, GREEN)

# ---- потенциометр ----
PA1Y = 360
L(420, PA1Y, 560, PA1Y)
ARROW(560, PA1Y, 600, PA1Y)                 # ползунок
R(600, 300, 22, 120)                        # резистивный элемент
T(640, 344, "потенциометр", 12)
T(640, 360, "10 кОм", 11, GREY)
L(611, 300, 611, 262); VCC(611, 262, "3V3")
L(611, 420, 611, 452); GND(611, 452)

# ---- светодиод + резистор ----
PB14Y = 500
L(420, PB14Y, 520, PB14Y)
d.polygon([(520, PB14Y - 14), (520, PB14Y + 14), (558, PB14Y)], fill=None, outline=INK, width=2)
L(558, PB14Y - 16, 558, PB14Y + 16)
ARROW(536, PB14Y - 22, 548, PB14Y - 34, RED, 2, 7)
ARROW(548, PB14Y - 16, 560, PB14Y - 28, RED, 2, 7)
T(520, PB14Y + 22, "LED", 11, GREY)
L(558, PB14Y, 600, PB14Y)
R(600, PB14Y - 12, 70, 24)
T(600, PB14Y + 30, "R = 330 Ом", 11, GREY)
L(670, PB14Y, 715, PB14Y); L(715, PB14Y, 715, PB14Y + 40)
GND(715, PB14Y + 40)

# ---- кнопка сброса (PC13) ----
PC13Y = 610
L(420, PC13Y, 520, PC13Y)
L(560, PC13Y, 630, PC13Y); L(630, PC13Y, 630, PC13Y + 40); GND(630, PC13Y + 40)
DOT(520, PC13Y); DOT(560, PC13Y)
L(522, PC13Y - 14, 558, PC13Y - 14)
L(540, PC13Y - 14, 540, PC13Y - 22)
L(520, PC13Y, 534, PC13Y - 8)
T(500, PC13Y + 20, "кнопка сброса (B1)", 11, GREY)

# ---- кнопка режима (PC0) ----
PC0Y = 700
L(420, PC0Y, 520, PC0Y)
L(560, PC0Y, 630, PC0Y); L(630, PC0Y, 630, PC0Y + 40); GND(630, PC0Y + 40)
DOT(520, PC0Y); DOT(560, PC0Y)
L(522, PC0Y - 14, 558, PC0Y - 14)
L(540, PC0Y - 14, 540, PC0Y - 22)
L(520, PC0Y, 534, PC0Y - 8)
T(500, PC0Y + 20, "кнопка режима", 11, GREY)

# ---- примечания ----
T(40, 770, "Обозначения:", 13, INK, True)
notes = [
    "• PA1 — ползунок потенциометра; 3V3 и GND — крайние выводы (потенциометр включён как делитель напряжения).",
    "• PB14 — выходной сигнал делителя, подключён к светодиоду через R = 330 Ом.",
    "• PC13 — встроенная кнопка B1 (активный ВЫСОКИЙ уровень, внутренняя подтяжка вниз).",
    "• PC0  — внешняя кнопка (активный НИЗКИЙ уровень, внутренняя подтяжка вверх).",
    "• PB6 (выход тестового сигнала ~100 Гц) соединяется с PA0 (вход счётчика) перемычкой.",
    "• Питание 3V3 и GND берутся с контактов NUCLEO-F429ZI.",
]
y = 794
for n in notes:
    T(40, y, n, 12, INK)
    y += 22

img.save(r"D:\phone\kursovaya_10\schematic_variant10.png")
print("saved", img.size)

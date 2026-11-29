#!/usr/bin/env python3
"""Genera los recursos gráficos originales V3 de BattleSync.

Todo se dibuja proceduralmente (PIL + SVG); no se descargan imágenes ni se usan
recursos de terceros. La paleta maestra es:

    #08080A  #18171C  #8C2332  #C6A15B  #7954A3  #4F9870  #E8DFC9

Uso:
    python scripts/generate_assets.py

El script también regenera ``resources/resources.qrc`` con un alias para cada
recurso creado y verifica las dimensiones de las spritesheets.
"""
from __future__ import annotations

import math
import random
from pathlib import Path

from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parent.parent
A = ROOT / "assets"
QRC = ROOT / "resources" / "resources.qrc"

SUBDIRS = (
    "characters",
    "characters/portraits",
    "bosses",
    "backgrounds",
    "icons",
    "effects",
    "spritesheets",
)
for _sub in SUBDIRS:
    (A / _sub).mkdir(parents=True, exist_ok=True)

# ---------------------------------------------------------------------------
# Paleta
# ---------------------------------------------------------------------------
VOID = "#08080A"
STONE = "#18171C"
BLOOD = "#8C2332"
GOLD = "#C6A15B"
ARCANE = "#7954A3"
NATURE = "#4F9870"
BONE = "#E8DFC9"


def _rgb(color: str) -> tuple[int, int, int]:
    return tuple(int(color[i : i + 2], 16) for i in (1, 3, 5))  # type: ignore[return-value]


def mix(a: str, b: str, t: float) -> str:
    """Mezcla dos colores de la paleta; mantiene todos los tonos derivados."""
    ca, cb = _rgb(a), _rgb(b)
    return "#%02X%02X%02X" % tuple(
        round(ca[i] * (1.0 - t) + cb[i] * t) for i in range(3)
    )


SHADOW = mix(VOID, STONE, 0.45)
STEEL = mix(BONE, STONE, 0.42)
STEEL_L = mix(BONE, STEEL, 0.55)
BLOOD_D = mix(BLOOD, VOID, 0.45)
BLOOD_L = mix(BLOOD, BONE, 0.38)
ARCANE_D = mix(ARCANE, VOID, 0.48)
ARCANE_L = mix(ARCANE, BONE, 0.48)
NATURE_D = mix(NATURE, VOID, 0.48)
NATURE_L = mix(NATURE, BONE, 0.42)
GOLD_D = mix(GOLD, STONE, 0.48)
BONE_D = mix(BONE, STONE, 0.42)
SKIN = mix(BONE, GOLD, 0.28)

HEROES = ("warrior", "mage", "archer", "assassin", "healer")
FRAME_ORDER = (
    "idle0",
    "idle1",
    "move0",
    "move1",
    "attack0",
    "attack1",
    "attack2",
    "damage",
    "defend",
    "heal0",
    "heal1",
    "waiting",
    "usingResource",
    "defeated",
)
assert len(FRAME_ORDER) == 14


# ---------------------------------------------------------------------------
# Lienzo de píxeles compartido entre SVG y PNG
# ---------------------------------------------------------------------------
class PixelCanvas:
    """Cuadrícula indexada por color; se renderiza a SVG (rects) o PIL."""

    def __init__(self, width: int, height: int) -> None:
        self.w = width
        self.h = height
        self.pixels: dict[tuple[int, int], str] = {}

    def inside(self, x: int, y: int) -> bool:
        return 0 <= x < self.w and 0 <= y < self.h

    def set(self, x: int, y: int, color: str) -> None:
        x, y = int(x), int(y)
        if self.inside(x, y):
            self.pixels[(x, y)] = color

    def rect(self, x: int, y: int, w: int, h: int, color: str) -> None:
        for yy in range(int(y), int(y + h)):
            for xx in range(int(x), int(x + w)):
                self.set(xx, yy, color)

    def hline(self, x0: int, x1: int, y: int, color: str) -> None:
        for xx in range(int(min(x0, x1)), int(max(x0, x1)) + 1):
            self.set(xx, y, color)

    def vline(self, x: int, y0: int, y1: int, color: str) -> None:
        for yy in range(int(min(y0, y1)), int(max(y0, y1)) + 1):
            self.set(x, yy, color)

    def line(self, x0: int, y0: int, x1: int, y1: int, color: str) -> None:
        """Bresenham, para diagonales nítidas."""
        x0, y0, x1, y1 = int(x0), int(y0), int(x1), int(y1)
        dx, dy = abs(x1 - x0), abs(y1 - y0)
        sx = 1 if x0 < x1 else -1
        sy = 1 if y0 < y1 else -1
        err = dx - dy
        while True:
            self.set(x0, y0, color)
            if x0 == x1 and y0 == y1:
                break
            e2 = 2 * err
            if e2 > -dy:
                err -= dy
                x0 += sx
            if e2 < dx:
                err += dx
                y0 += sy

    def ellipse(self, cx: int, cy: int, rx: int, ry: int, color: str) -> None:
        for yy in range(int(cy - ry), int(cy + ry) + 1):
            for xx in range(int(cx - rx), int(cx + rx) + 1):
                if ((xx - cx) / max(rx, 1)) ** 2 + ((yy - cy) / max(ry, 1)) ** 2 <= 1.0:
                    self.set(xx, yy, color)

    def poly(self, points: list[tuple[int, int]], color: str) -> None:
        """Relleno scanline con regla par-impar."""
        if not points:
            return
        ys = [p[1] for p in points]
        for yy in range(min(ys), max(ys) + 1):
            xs: list[float] = []
            for i, (x1, y1) in enumerate(points):
                x2, y2 = points[(i + 1) % len(points)]
                if (y1 <= yy < y2) or (y2 <= yy < y1):
                    xs.append(x1 + (yy - y1) * (x2 - x1) / (y2 - y1))
            xs.sort()
            for i in range(0, len(xs) - 1, 2):
                for xx in range(math.ceil(xs[i]), math.floor(xs[i + 1]) + 1):
                    self.set(xx, yy, color)

    def blit(self, other: "PixelCanvas", dx: int, dy: int) -> None:
        for (x, y), color in other.pixels.items():
            self.set(x + dx, y + dy, color)

    def svg_rects(self, scale: int) -> str:
        """Agrupa corridas horizontales para generar menos nodos SVG."""
        parts: list[str] = []
        for yy in range(self.h):
            xx = 0
            while xx < self.w:
                color = self.pixels.get((xx, yy))
                if color is None:
                    xx += 1
                    continue
                x2 = xx + 1
                while x2 < self.w and self.pixels.get((x2, yy)) == color:
                    x2 += 1
                parts.append(
                    f'<rect x="{xx * scale}" y="{yy * scale}" '
                    f'width="{(x2 - xx) * scale}" height="{scale}" fill="{color}"/>'
                )
                xx = x2
        return "\n".join(parts)

    def png(self, scale: int) -> Image.Image:
        img = Image.new("RGBA", (self.w * scale, self.h * scale), (0, 0, 0, 0))
        draw = ImageDraw.Draw(img)
        for (xx, yy), color in self.pixels.items():
            x0, y0 = xx * scale, yy * scale
            draw.rectangle((x0, y0, x0 + scale - 1, y0 + scale - 1), fill=color)
        return img


def thick_line(
    c: PixelCanvas,
    x0: int,
    y0: int,
    x1: int,
    y1: int,
    color: str,
    width: int = 2,
) -> None:
    if abs(x1 - x0) >= abs(y1 - y0):
        for oy in range(width):
            c.line(x0, y0 + oy, x1, y1 + oy, color)
    else:
        for ox in range(width):
            c.line(x0 + ox, y0, x1 + ox, y1, color)


def write_svg(
    path: Path,
    width: int,
    height: int,
    body: str,
    *,
    defs: str = "",
    extra: str = "",
) -> None:
    attrs = f'viewBox="0 0 {width} {height}" width="{width}" height="{height}"'
    if extra:
        attrs += " " + extra
    content = f'<svg xmlns="http://www.w3.org/2000/svg" {attrs}>\n'
    if defs:
        content += defs + "\n"
    content += body + "\n</svg>\n"
    path.write_text(content, encoding="utf-8")


# ---------------------------------------------------------------------------
# Héroes: cuerpo animado (48x56 -> 96x112)
# ---------------------------------------------------------------------------
def pose(frame: int) -> dict[str, object]:
    dy = {
        0: 0,
        1: 1,
        2: 0,
        3: 0,
        4: 0,
        5: -1,
        6: 0,
        7: 0,
        8: 0,
        9: 0,
        10: 0,
        11: 1,
        12: 0,
        13: 6,
    }[frame]
    return {
        "dy": dy,
        "leg": {2: -1, 3: 1}.get(frame, 0),
        "attack": {4: 0, 5: 1, 6: 2}.get(frame),
        "damage": frame == 7,
        "defend": frame == 8,
        "heal": 0 if frame == 9 else (1 if frame == 10 else None),
        "waiting": frame == 11,
        "resource": frame == 12,
        "defeated": frame == 13,
    }


def draw_legs(c: PixelCanvas, leg: int, primary: str, dark: str, trim: str) -> None:
    c.rect(19 - leg, 34, 4, 15, primary)
    c.rect(25 + leg, 34, 4, 15, primary)
    c.rect(18 - leg, 49, 6, 4, dark)
    c.rect(24 + leg, 49, 6, 4, dark)
    c.vline(20 - leg, 36, 47, trim)
    c.vline(26 + leg, 36, 47, trim)


def draw_sword(
    c: PixelCanvas,
    hx: int,
    hy: int,
    tx: int,
    ty: int,
    *,
    glow: bool = False,
) -> None:
    thick_line(c, hx, hy, tx, ty, STEEL, 2)
    thick_line(c, hx + 1, hy, tx + 1, ty, BONE, 1)
    if glow:
        thick_line(c, hx - 1, hy, tx - 1, ty, GOLD, 1)
    c.rect(hx - 1, hy + 1, 5, 2, GOLD)
    c.rect(hx + 1, hy + 3, 2, 4, SHADOW)


def draw_warrior(c: PixelCanvas, p: dict[str, object]) -> None:
    dy = int(p["dy"])
    leg = int(p["leg"])
    draw_legs(c, leg, STEEL, SHADOW, GOLD)

    c.rect(17, 16 + dy, 14, 17, STEEL)
    c.rect(16, 17 + dy, 3, 9, GOLD)
    c.rect(29, 17 + dy, 3, 9, GOLD)
    c.rect(20, 19 + dy, 8, 11, SHADOW)
    c.vline(23, 19 + dy, 29 + dy, BLOOD)
    c.vline(24, 19 + dy, 29 + dy, BLOOD_D)
    c.rect(18, 30 + dy, 12, 3, GOLD_D)
    c.rect(22, 31 + dy, 4, 2, BONE)

    c.rect(19, 6 + dy, 10, 9, SHADOW)
    c.rect(20, 7 + dy, 8, 6, STEEL)
    c.rect(21, 10 + dy, 6, 2, VOID)
    c.set(22, 10 + dy, BLOOD_L)
    c.set(26, 10 + dy, BLOOD_L)
    c.rect(21, 4 + dy, 6, 2, BLOOD)
    c.rect(23, 2 + dy, 2, 3, BLOOD_L)

    sx, sy = (7, 17 + dy) if p["defend"] else (9, 21 + dy)
    c.rect(sx + 1, sy, 7, 2, GOLD)
    c.rect(sx, sy + 2, 9, 10, GOLD)
    c.rect(sx + 1, sy + 3, 7, 8, BLOOD)
    c.rect(sx + 3, sy + 5, 3, 4, GOLD_D)
    c.rect(sx + 1, sy + 12, 7, 2, GOLD_D)

    attack = p["attack"]
    if attack == 0:
        draw_sword(c, 34, 30 + dy, 42, 6 + dy, glow=p["resource"] is True)
    elif attack == 1:
        draw_sword(c, 33, 28 + dy, 44, 21 + dy, glow=p["resource"] is True)
    elif attack == 2:
        draw_sword(c, 36, 22 + dy, 39, 44 + dy, glow=p["resource"] is True)
    else:
        hy = 18 + dy if p["defend"] else (36 + dy if p["damage"] else 34 + dy)
        draw_sword(c, 37, hy, 37, hy - (16 if p["defend"] else 25), glow=p["resource"] is True)

    if p["damage"]:
        for x, y in ((15, 14), (31, 12), (13, 23)):
            c.set(x, y + dy, BLOOD_L)
    if p["heal"] is not None:
        for x, y in ((12, 18), (34, 16), (11, 28)):
            c.set(x, y, GOLD)


def draw_mage(c: PixelCanvas, p: dict[str, object]) -> None:
    dy = int(p["dy"])
    leg = int(p["leg"])
    draw_legs(c, leg, ARCANE_D, SHADOW, GOLD_D)

    c.poly([(18, 16 + dy), (30, 16 + dy), (35, 50), (13, 50)], ARCANE_D)
    c.poly([(21, 16 + dy), (27, 16 + dy), (30, 48), (18, 48)], ARCANE)
    c.rect(21, 20 + dy, 6, 14, BLOOD_D)
    c.vline(24, 22 + dy, 46, GOLD)
    c.rect(18, 30 + dy, 12, 2, GOLD_D)

    c.poly([(19, 14 + dy), (24, 3 + dy), (29, 14 + dy)], ARCANE)
    c.rect(19, 7 + dy, 10, 8, ARCANE_D)
    c.rect(21, 10 + dy, 6, 4, VOID)
    c.set(22, 11 + dy, ARCANE_L)
    c.set(26, 11 + dy, ARCANE_L)

    c.rect(36, 12 + dy, 2, 40, GOLD_D)
    c.rect(35, 49, 4, 2, GOLD)
    r = 3 if p["attack"] is not None else 2
    if p["resource"] is True or p["heal"] == 1:
        r = 4
    c.rect(36 - r, 6 + dy - (r - 2), 2 * r, 2 * r, ARCANE)
    c.rect(36 - r + 1, 7 + dy - (r - 2), 2 * r - 2, 2 * r - 2, ARCANE_L)
    c.set(36, 8 + dy - (r - 2), BONE)

    attack = p["attack"]
    if attack == 0:
        for x, y in ((30, 2), (32, 1), (34, 2), (28, 5), (40, 5)):
            c.set(x, y + dy, ARCANE_L)
    elif attack == 1:
        for x, y in ((44, 4), (46, 6), (43, 9), (45, 12), (41, 14)):
            c.set(x, y + dy, GOLD)
    elif attack == 2:
        for x, y in ((28, 16), (32, 18), (36, 16), (40, 17), (26, 13)):
            c.set(x, y + dy, ARCANE_L)
    if p["damage"]:
        c.set(30, 12 + dy, BLOOD_L)
        c.set(16, 17 + dy, BLOOD_L)
    if p["heal"] is not None:
        for x, y in ((28, 18), (17, 22), (31, 34)):
            c.set(x, y, NATURE_L)


def draw_archer(c: PixelCanvas, p: dict[str, object]) -> None:
    dy = int(p["dy"])
    leg = int(p["leg"])
    draw_legs(c, leg, mix(NATURE, STEEL, 0.35), SHADOW, GOLD_D)

    c.poly([(17, 15 + dy), (31, 15 + dy), (33, 40), (15, 40)], NATURE_D)
    c.rect(19, 17 + dy, 10, 18, mix(NATURE, STONE, 0.35))
    c.vline(24, 18 + dy, 34 + dy, GOLD_D)
    c.rect(18, 32 + dy, 12, 3, GOLD)

    c.poly([(18, 14 + dy), (24, 5 + dy), (30, 14 + dy)], NATURE)
    c.rect(20, 8 + dy, 8, 8, NATURE_D)
    c.rect(22, 11 + dy, 5, 5, SKIN)
    c.set(24, 13 + dy, VOID)
    c.set(26, 13 + dy, VOID)

    # Arco a la izquierda, completamente dentro de la rejilla.
    bow = [(13, 11 + dy), (9, 18 + dy), (8, 27 + dy), (11, 36 + dy), (14, 42 + dy)]
    for a, b in zip(bow, bow[1:]):
        thick_line(c, a[0], a[1], b[0], b[1], GOLD_D, 2)
    c.line(14, 11 + dy, 14, 42 + dy, BONE)
    attack = p["attack"]
    if attack == 0:
        c.hline(13, 31, 26 + dy, BONE)
        c.set(32, 26 + dy, STEEL_L)
        c.set(31, 25 + dy, STEEL_L)
        c.set(31, 27 + dy, STEEL_L)
        c.set(15, 24 + dy, NATURE_L)
        c.set(15, 28 + dy, NATURE_L)
    elif attack == 1:
        c.hline(13, 40, 26 + dy, BONE)
        c.set(41, 26 + dy, STEEL_L)
        c.set(40, 25 + dy, STEEL_L)
        c.set(40, 27 + dy, STEEL_L)
        c.set(15, 24 + dy, NATURE_L)
        c.set(15, 28 + dy, NATURE_L)
        c.set(36, 22 + dy, GOLD)
        c.set(43, 30 + dy, GOLD)
    elif attack == 2:
        c.hline(13, 30, 34 + dy, BONE)
        c.set(31, 34 + dy, STEEL_L)
        c.set(30, 33 + dy, STEEL_L)
        c.set(30, 35 + dy, STEEL_L)
        c.set(15, 32 + dy, NATURE_L)
        c.set(15, 36 + dy, NATURE_L)

    # Aljaba a la espalda.
    c.rect(31, 12 + dy, 5, 18, SHADOW)
    c.rect(32, 13 + dy, 3, 16, BLOOD_D)
    for x in (32, 34):
        c.vline(x, 7 + dy, 13 + dy, BONE)
        c.set(x, 6 + dy, NATURE_L)

    if p["damage"]:
        c.set(17, 10 + dy, BLOOD_L)
        c.set(29, 20 + dy, BLOOD_L)
    if p["resource"] is True:
        c.set(9, 24 + dy, GOLD)
        c.set(11, 30 + dy, GOLD)


def draw_assassin(c: PixelCanvas, p: dict[str, object]) -> None:
    dy = int(p["dy"])
    leg = int(p["leg"])
    # Postura más baja y estrecha: silueta ágil.
    c.rect(19 - leg, 36, 4, 13, STONE)
    c.rect(25 + leg, 36, 4, 13, STONE)
    c.rect(17 - leg, 49, 6, 4, SHADOW)
    c.rect(24 + leg, 49, 6, 4, SHADOW)

    c.poly([(18, 16 + dy), (30, 16 + dy), (31, 38), (17, 38)], mix(STONE, ARCANE, 0.22))
    c.rect(20, 18 + dy, 8, 16, SHADOW)
    c.vline(20, 19 + dy, 33 + dy, BLOOD)
    c.rect(18, 31 + dy, 12, 2, GOLD_D)

    c.rect(19, 6 + dy, 10, 10, SHADOW)
    c.poly([(18, 13 + dy), (24, 4 + dy), (30, 13 + dy)], mix(STONE, ARCANE, 0.18))
    c.rect(21, 11 + dy, 6, 4, BLOOD_D)
    c.set(22, 12 + dy, BONE)
    c.set(26, 12 + dy, BONE)
    # Pañuelo al viento.
    c.hline(15, 19, 12 + dy, BLOOD)
    c.set(14, 11 + dy, BLOOD_D)

    blades: list[tuple[int, int, int, int]] = [
        (15, 30 + dy, 8, 22 + dy),
        (33, 30 + dy, 40, 22 + dy),
    ]
    if p["attack"] == 0:
        blades = [(16, 27 + dy, 9, 14 + dy), (32, 27 + dy, 39, 14 + dy)]
    elif p["attack"] == 1:
        blades = [(14, 32 + dy, 33, 20 + dy), (34, 32 + dy, 15, 20 + dy)]
    elif p["attack"] == 2:
        blades = [(17, 24 + dy, 31, 34 + dy), (31, 24 + dy, 17, 34 + dy)]
    for hx, hy, tx, ty in blades:
        thick_line(c, hx, hy, tx, ty, STEEL_L, 2)
        c.set(tx, ty, BONE)
        c.rect(hx - 1, hy, 3, 2, BLOOD)

    if p["damage"]:
        c.set(18, 9 + dy, BLOOD_L)
        c.set(30, 18 + dy, BLOOD_L)


def draw_healer(c: PixelCanvas, p: dict[str, object]) -> None:
    dy = int(p["dy"])
    leg = int(p["leg"])
    draw_legs(c, leg, BONE_D, SHADOW, NATURE)

    c.poly([(17, 16 + dy), (31, 16 + dy), (36, 50), (12, 50)], BONE_D)
    c.poly([(20, 16 + dy), (28, 16 + dy), (31, 48), (17, 48)], BONE)
    c.rect(22, 20 + dy, 4, 26, NATURE)
    c.rect(18, 30 + dy, 12, 2, GOLD)
    c.rect(23, 31 + dy, 2, 8, NATURE_L)

    c.poly([(18, 14 + dy), (24, 5 + dy), (30, 14 + dy)], BONE)
    c.rect(19, 8 + dy, 10, 8, BONE_D)
    c.rect(21, 11 + dy, 6, 4, SKIN)
    c.set(22, 12 + dy, NATURE_D)
    c.set(26, 12 + dy, NATURE_D)

    # Bastón cruz ritual.
    c.rect(36, 12 + dy, 2, 40, GOLD_D)
    c.rect(32, 18 + dy, 10, 2, GOLD)
    c.rect(35, 15 + dy, 4, 8, NATURE)
    c.rect(36, 16 + dy, 2, 6, NATURE_L)
    if p["defend"]:
        c.rect(31, 24 + dy, 12, 2, NATURE_L)

    attack = p["attack"]
    if attack == 0:
        c.rect(39, 8 + dy, 2, 4, NATURE_L)
        c.set(42, 10 + dy, NATURE_L)
    elif attack == 1:
        c.hline(39, 45, 20 + dy, NATURE_L)
        c.set(43, 19 + dy, BONE)
    elif attack == 2:
        c.vline(40, 34 + dy, 44 + dy, NATURE_L)
        c.set(41, 45 + dy, BONE)

    if p["heal"] is not None or p["resource"] is True:
        radius = 5 if p["heal"] == 1 else 4
        c.ellipse(24, 28 + dy, radius, 7, NATURE_L)
        for x, y in ((14, 20), (32, 18), (12, 34), (33, 38)):
            c.set(x, y + dy, NATURE_L)
    if p["damage"]:
        c.set(18, 10 + dy, BLOOD_L)
        c.set(31, 21 + dy, BLOOD_L)


def add_state_accents(c: PixelCanvas, frame: int) -> None:
    """Detalles de estado que distinguen defensa, curación, espera y recurso."""
    dy = pose(frame)["dy"]
    if frame == 8:  # defend: destello de guardia a la izquierda
        for x, y in ((5, 38), (5, 41), (6, 44)):
            c.set(x, int(y) + int(dy), STEEL_L)
    elif frame in (9, 10):  # heal0 / heal1: una o varias chispas
        sparks = ((4, 15), (6, 12)) if frame == 9 else ((4, 15), (6, 12), (3, 20), (7, 23))
        for x, y in sparks:
            c.set(x, y + int(dy), NATURE_L)
    elif frame == 11:  # waiting: peso cambiado, puntera brillante
        c.set(43, 48, GOLD_D)
        c.set(42, 51, GOLD_D)
    elif frame == 12:  # usingResource: runas doradas alrededor
        for x, y in ((4, 8), (7, 5), (43, 7), (45, 11)):
            c.set(x, y + int(dy), GOLD)


def draw_dropped(c: PixelCanvas, name: str) -> None:
    c.rect(8, 49, 32, 2, SHADOW)
    body_color = {
        "warrior": STEEL,
        "mage": ARCANE,
        "archer": NATURE_D,
        "assassin": STONE,
        "healer": BONE_D,
    }[name]
    head_color = {
        "warrior": SHADOW,
        "mage": ARCANE_D,
        "archer": NATURE,
        "assassin": SHADOW,
        "healer": BONE,
    }[name]
    c.rect(14, 41, 24, 8, body_color)
    c.rect(12, 43, 6, 6, SHADOW)
    c.rect(8, 42, 7, 6, head_color)
    c.rect(38, 43, 8, 5, SHADOW)
    c.rect(40, 47, 6, 3, SHADOW)
    c.set(10, 44, BLOOD_D)

    if name == "warrior":
        c.hline(17, 31, 53, STEEL_L)
        c.rect(16, 52, 3, 3, GOLD)
    elif name == "mage":
        c.rect(33, 48, 2, 9, GOLD_D)
        c.rect(31, 45, 6, 5, ARCANE_L)
    elif name == "archer":
        bow = [(35, 45), (39, 49), (39, 53), (35, 56)]
        for a, b in zip(bow, bow[1:]):
            c.line(a[0], a[1], b[0], b[1], GOLD_D)
        c.line(35, 45, 35, 56, BONE)
    elif name == "assassin":
        c.line(16, 54, 25, 50, STEEL_L)
        c.line(25, 54, 16, 50, STEEL_L)
        c.rect(15, 53, 3, 2, BLOOD)
    else:
        c.rect(33, 48, 2, 9, GOLD_D)
        c.rect(30, 45, 8, 2, NATURE)
        c.rect(33, 42, 2, 8, NATURE_L)


def draw_hero(name: str, frame: int) -> PixelCanvas:
    c = PixelCanvas(48, 56)
    p = pose(frame)
    if p["defeated"]:
        draw_dropped(c, name)
        return c
    {
        "warrior": draw_warrior,
        "mage": draw_mage,
        "archer": draw_archer,
        "assassin": draw_assassin,
        "healer": draw_healer,
    }[name](c, p)
    add_state_accents(c, frame)
    return c


# ---------------------------------------------------------------------------
# Retratos (64x64 -> 128x128)
# ---------------------------------------------------------------------------
def draw_portrait(name: str) -> PixelCanvas:
    c = PixelCanvas(64, 64)
    if name == "warrior":
        c.rect(8, 38, 48, 26, STEEL)
        c.rect(8, 38, 14, 20, GOLD_D)
        c.rect(42, 38, 14, 20, GOLD_D)
        c.rect(28, 33, 8, 7, SKIN)
        c.rect(21, 8, 22, 27, SHADOW)
        c.rect(23, 10, 18, 21, STEEL)
        c.rect(25, 20, 14, 5, VOID)
        c.set(27, 22, BLOOD_L)
        c.set(37, 22, BLOOD_L)
        c.rect(28, 30, 8, 3, BLOOD)
        c.rect(29, 2, 6, 7, BLOOD)
        c.rect(27, 6, 10, 3, BLOOD_L)
        c.rect(49, 12, 3, 28, STEEL_L)
        c.rect(47, 12, 7, 3, GOLD)
        c.rect(10, 44, 8, 14, BLOOD)
        c.rect(12, 47, 4, 8, GOLD_D)
    elif name == "mage":
        c.rect(9, 40, 46, 24, ARCANE_D)
        c.rect(28, 34, 8, 8, SKIN)
        c.poly([(32, 3), (20, 19), (44, 19)], ARCANE)
        c.rect(20, 17, 24, 19, ARCANE_D)
        c.rect(25, 21, 14, 11, VOID)
        c.set(28, 25, ARCANE_L)
        c.set(36, 25, ARCANE_L)
        c.vline(32, 34, 60, GOLD_D)
        c.rect(22, 40, 20, 3, GOLD)
        c.rect(50, 12, 8, 8, ARCANE)
        c.rect(52, 14, 4, 4, ARCANE_L)
        c.set(54, 16, BONE)
        c.rect(53, 20, 2, 40, GOLD_D)
    elif name == "archer":
        c.rect(9, 40, 46, 24, NATURE_D)
        c.rect(28, 34, 8, 8, SKIN)
        c.poly([(21, 12), (32, 5), (43, 12)], NATURE)
        c.rect(21, 12, 22, 22, NATURE_D)
        c.rect(25, 20, 14, 12, SKIN)
        c.set(28, 25, STONE)
        c.set(35, 25, STONE)
        c.rect(25, 30, 14, 3, BLOOD_D)
        bow = [(12, 10), (7, 22), (7, 42), (13, 56)]
        for a, b in zip(bow, bow[1:]):
            thick_line(c, a[0], a[1], b[0], b[1], GOLD_D, 2)
        c.line(13, 10, 13, 56, BONE)
        c.rect(50, 16, 5, 25, SHADOW)
        for x in (51, 53):
            c.vline(x, 10, 17, BONE)
            c.set(x, 9, NATURE_L)
    elif name == "assassin":
        c.rect(9, 39, 46, 25, mix(STONE, ARCANE, 0.25))
        c.rect(28, 34, 8, 8, BLOOD_D)
        c.poly([(20, 12), (32, 4), (44, 12)], SHADOW)
        c.rect(20, 12, 24, 22, STONE)
        c.rect(24, 21, 16, 12, BLOOD_D)
        c.rect(26, 23, 12, 4, SHADOW)
        c.set(28, 24, BONE)
        c.set(36, 24, BONE)
        c.rect(29, 31, 6, 3, BLOOD)
        c.line(12, 47, 23, 34, STEEL_L)
        c.line(52, 47, 41, 34, STEEL_L)
        c.rect(11, 46, 4, 3, BLOOD)
        c.rect(49, 46, 4, 3, BLOOD)
    else:  # healer
        c.rect(9, 40, 46, 24, BONE_D)
        c.rect(28, 34, 8, 8, SKIN)
        c.poly([(21, 12), (32, 5), (43, 12)], BONE)
        c.rect(21, 12, 22, 22, BONE)
        c.rect(25, 20, 14, 12, SKIN)
        c.set(28, 25, NATURE_D)
        c.set(36, 25, NATURE_D)
        c.rect(24, 31, 16, 3, NATURE)
        c.vline(32, 34, 60, NATURE)
        c.rect(51, 10, 3, 50, GOLD_D)
        c.rect(47, 20, 11, 3, NATURE)
        c.rect(51, 16, 3, 11, NATURE_L)
        for x, y in ((17, 20), (47, 14), (16, 34), (46, 38)):
            c.set(x, y, NATURE_L)
    return c


# ---------------------------------------------------------------------------
# Guardián: tres fases (75x90 -> 150x180)
# ---------------------------------------------------------------------------
def draw_boss(phase: int) -> tuple[PixelCanvas, str]:
    c = PixelCanvas(75, 90)
    if phase == 1:
        body, armor, edge, eye, glow = STONE, BLOOD_D, BLOOD, BLOOD_L, BLOOD
        blur = 5
    elif phase == 2:
        body, armor, edge, eye, glow = (
            mix(STONE, BLOOD, 0.35),
            BLOOD,
            mix(BLOOD, BONE, 0.45),
            BONE,
            mix(BLOOD, BONE, 0.25),
        )
        blur = 7
    else:
        body, armor, edge, eye, glow = (
            mix(VOID, ARCANE, 0.42),
            ARCANE_D,
            ARCANE_L,
            BONE,
            ARCANE,
        )
        blur = 9

    # Cuernos / corona.
    c.poly([(18, 20), (7, 2), (24, 13)], body)
    c.poly([(57, 20), (68, 2), (51, 13)], body)
    c.poly([(19, 17), (11, 6), (24, 13)], edge)
    c.poly([(56, 17), (64, 6), (51, 13)], edge)

    # Cabeza y hombros.
    c.poly([(28, 16), (47, 16), (52, 28), (37, 36), (23, 28)], body)
    c.rect(28, 22, 7, 3, eye)
    c.rect(41, 22, 7, 3, eye)
    c.rect(34, 29, 8, 4, armor)
    c.poly([(20, 32), (55, 32), (68, 48), (58, 62), (17, 62), (7, 48)], armor)
    c.rect(28, 36, 20, 21, body)
    c.rect(35, 38, 6, 17, edge)
    c.rect(37, 41, 2, 11, eye if phase != 1 else GOLD)

    # Brazos y garras.
    thick_line(c, 12, 44, 5, 67, body, 5)
    thick_line(c, 63, 44, 70, 67, body, 5)
    for x in (3, 6, 9):
        c.set(x, 70, edge)
    for x in (66, 69, 72):
        c.set(x, 70, edge)

    # Piernas.
    c.rect(22, 60, 12, 24, body)
    c.rect(41, 60, 12, 24, body)
    c.rect(19, 82, 17, 5, armor)
    c.rect(39, 82, 17, 5, armor)
    c.vline(27, 63, 80, edge)
    c.vline(48, 63, 80, edge)

    # Grietas / runas.
    c.line(25, 40, 30, 48, edge)
    c.line(30, 48, 27, 55, edge)
    c.line(50, 41, 45, 49, edge)
    c.line(45, 49, 49, 56, edge)

    if phase == 2:
        for x, y in ((12, 26), (62, 24), (16, 72), (58, 74), (37, 5)):
            c.rect(x, y, 2, 3, mix(BLOOD, BONE, 0.3))
    if phase == 3:
        for x, y in ((9, 18), (63, 16), (6, 52), (69, 54), (33, 3), (44, 6)):
            c.rect(x, y, 3, 3, ARCANE_L)
            c.set(x + 1, y - 1, edge)

    return c, glow


def write_boss(phase: int) -> None:
    c, glow = draw_boss(phase)
    body = c.svg_rects(2)
    defs = (
        '<defs><filter id="aura" x="-35%" y="-35%" width="170%" height="170%">'
        f'<feGaussianBlur stdDeviation="{blur_from_phase(phase)}"/>'
        "</filter></defs>"
    )
    pre = (
        f'<ellipse cx="75" cy="90" rx="52" ry="64" fill="{glow}" '
        'opacity="0.38" filter="url(#aura)"/>'
    )
    rim = mix(glow, BONE, 0.35)
    post = (
        f'<path d="M75 18 L75 56 M54 32 L37 43 M96 32 L113 43" '
        f'fill="none" stroke="{rim}" stroke-width="2" opacity="0.75"/>'
    )
    names = {1: "guardian.svg", 2: "guardian_phase2.svg", 3: "guardian_phase3.svg"}
    write_svg(
        A / "bosses" / names[phase],
        150,
        180,
        pre + "\n" + body + "\n" + post,
        defs=defs,
        extra='shape-rendering="crispEdges"',
    )


def blur_from_phase(phase: int) -> int:
    return {1: 5, 2: 7, 3: 9}[phase]


# ---------------------------------------------------------------------------
# Fondos
# ---------------------------------------------------------------------------
def build_menu() -> str:
    rnd = random.Random(0xC0FFEE)
    p: list[str] = []
    p.append(
        "<defs>"
        '<linearGradient id="sky" x1="0" y1="0" x2="0" y2="1">'
        f'<stop offset="0" stop-color="{VOID}"/>'
        f'<stop offset="0.52" stop-color="{mix(STONE, BLOOD, 0.35)}"/>'
        f'<stop offset="1" stop-color="{VOID}"/>'
        "</linearGradient>"
        '<filter id="haze" x="-30%" y="-30%" width="160%" height="160%">'
        '<feGaussianBlur stdDeviation="18"/>'
        "</filter>"
        '<filter id="torch" x="-80%" y="-80%" width="260%" height="260%">'
        '<feGaussianBlur stdDeviation="6"/>'
        "</filter>"
        "</defs>"
    )
    p.append('<rect width="1280" height="720" fill="url(#sky)"/>')
    p.append(
        f'<circle cx="640" cy="238" r="196" fill="{BLOOD}" '
        'opacity="0.22" filter="url(#haze)"/>'
    )
    p.append(
        f'<circle cx="640" cy="238" r="112" fill="none" '
        f'stroke="{GOLD_D}" stroke-width="4" opacity="0.35"/>'
    )

    # Agujas lejanas.
    for i in range(19):
        x = i * 74 - 30
        h = 150 + (i * 47) % 170
        p.append(
            f'<path d="M{x} 560 L{x + 22} {560 - h} L{x + 44} 560 Z" '
            f'fill="{STONE}" opacity="0.78"/>'
        )

    # Templo / castillo central y torres laterales.
    p.append(
        f'<path d="M490 560 V262 H790 V560 Z" fill="{STONE}" '
        f'stroke="{VOID}" stroke-width="8"/>'
    )
    for x in range(490, 791, 40):
        p.append(f'<rect x="{x}" y="244" width="22" height="22" fill="{STONE}"/>')
    for x, w in ((318, 92), (870, 92)):
        p.append(
            f'<path d="M{x} 560 V322 H{x + w} V560 Z" fill="{STONE}" '
            f'stroke="{VOID}" stroke-width="8"/>'
        )
        p.append(
            f'<path d="M{x - 8} 322 L{x + w // 2} 248 L{x + w + 8} 322 Z" '
            f'fill="{mix(STONE, VOID, 0.55)}"/>'
        )
        for wy in (366, 428, 490):
            p.append(
                f'<path d="M{x + w // 2 - 10} {wy + 26} V{wy} '
                f'Q{x + w // 2} {wy - 16} {x + w // 2 + 10} {wy} V{wy + 26} Z" '
                f'fill="{BLOOD_D}" opacity="0.85"/>'
            )
    for x in (548, 612, 676, 740):
        p.append(
            f'<path d="M{x} 348 V296 Q{x + 12} 278 {x + 24} 296 V348 Z" '
            f'fill="{BLOOD}" opacity="0.55"/>'
        )
        p.append(f'<line x1="{x + 12}" y1="284" x2="{x + 12}" y2="348" stroke="{VOID}" stroke-width="4"/>')

    # Suelo en primer plano.
    p.append(f'<rect y="560" width="1280" height="160" fill="{VOID}"/>')
    for y in (588, 624, 668, 710):
        p.append(
            f'<line x1="0" y1="{y}" x2="1280" y2="{y}" '
            f'stroke="{mix(STONE, BLOOD, 0.18)}" stroke-width="2" opacity="0.7"/>'
        )
    for i in range(20):
        x = i * 72
        p.append(
            f'<line x1="{x}" y1="560" x2="{x - 46}" y2="720" '
            f'stroke="{STONE}" stroke-width="2" opacity="0.55"/>'
        )

    # Puerta y silueta del jefe.
    p.append(
        f'<path d="M582 560 V456 Q640 402 698 456 V560 Z" '
        f'fill="{VOID}" stroke="{GOLD_D}" stroke-width="4" opacity="0.9"/>'
    )
    p.append(
        f'<path d="M640 404 L620 382 L606 390 L614 360 L630 370 '
        f'L640 340 L650 370 L666 360 L674 390 L660 382 Z" fill="{VOID}"/>'
    )
    p.append(
        f'<path d="M640 372 Q596 382 584 430 L570 470 L596 458 '
        f'L600 540 L640 526 L680 540 L684 458 L710 470 L696 430 '
        f'Q684 382 640 372 Z" fill="{VOID}" stroke="{BLOOD_D}" stroke-width="4"/>'
    )
    p.append(
        f'<circle cx="626" cy="394" r="3" fill="{BLOOD}"/>'
        f'<circle cx="654" cy="394" r="3" fill="{BLOOD}"/>'
    )

    # Antorchas.
    for x, y in ((178, 430), (432, 372), (848, 372), (1102, 430)):
        p.append(
            f'<rect x="{x - 5}" y="{y}" width="10" height="96" '
            f'fill="{STONE}" stroke="{VOID}" stroke-width="3"/>'
        )
        p.append(
            f'<path d="M{x} {y - 38} Q{x - 18} {y - 10} {x} {y + 6} '
            f'Q{x + 18} {y - 10} {x} {y - 38} Z" fill="{GOLD}" '
            f'opacity="0.35" filter="url(#torch)"/>'
        )
        p.append(
            f'<path d="M{x} {y - 32} Q{x - 11} {y - 10} {x} {y + 2} '
            f'Q{x + 11} {y - 10} {x} {y - 32} Z" fill="{GOLD}"/>'
        )
        p.append(
            f'<path d="M{x} {y - 20} Q{x - 6} {y - 6} {x} {y + 2} '
            f'Q{x + 6} {y - 6} {x} {y - 20} Z" fill="{BONE}" opacity="0.8"/>'
        )

    # Brasas.
    for _ in range(78):
        x = rnd.randrange(0, 1280)
        y = rnd.randrange(330, 715)
        r = rnd.choice((1, 1, 2, 2, 3))
        color = rnd.choice((GOLD, BLOOD, BONE))
        opacity = rnd.choice((0.18, 0.28, 0.42, 0.62))
        p.append(
            f'<circle cx="{x}" cy="{y}" r="{r}" fill="{color}" opacity="{opacity}"/>'
        )

    return "\n".join(p)


def build_arena() -> str:
    rnd = random.Random(0x5EED)
    p: list[str] = []
    p.append(
        "<defs>"
        '<linearGradient id="wall" x1="0" y1="0" x2="0" y2="1">'
        f'<stop offset="0" stop-color="{VOID}"/>'
        f'<stop offset="1" stop-color="{mix(STONE, BLOOD, 0.22)}"/>'
        "</linearGradient>"
        '<linearGradient id="floor" x1="0" y1="0" x2="0" y2="1">'
        f'<stop offset="0" stop-color="{mix(STONE, BLOOD, 0.16)}"/>'
        f'<stop offset="1" stop-color="{VOID}"/>'
        "</linearGradient>"
        '<radialGradient id="vignette">'
        f'<stop offset="0.55" stop-color="{VOID}" stop-opacity="0"/>'
        f'<stop offset="1" stop-color="{VOID}" stop-opacity="0.72"/>'
        "</radialGradient>"
        '<filter id="shadow" x="-40%" y="-80%" width="180%" height="260%">'
        '<feGaussianBlur stdDeviation="5"/>'
        "</filter>"
        "</defs>"
    )
    p.append('<rect width="960" height="540" fill="url(#wall)"/>')

    # Arcos góticos: arquitectura plana, sin objetos interactivos.
    for i in range(6):
        x = 24 + i * 156
        p.append(
            f'<path d="M{x} 334 V158 Q{x + 70} 76 {x + 140} 158 V334 Z" '
            f'fill="{VOID}" stroke="{STONE}" stroke-width="10"/>'
        )
        p.append(
            f'<path d="M{x + 14} 334 V166 Q{x + 70} 100 {x + 126} 166 V334 Z" '
            f'fill="{mix(STONE, ARCANE, 0.14)}" opacity="0.42"/>'
        )
        p.append(
            f'<path d="M{x + 70} 92 V334 M{x + 16} 208 H{x + 124}" '
            f'stroke="{VOID}" stroke-width="6" opacity="0.85"/>'
        )
        p.append(
            f'<path d="M{x + 42} 334 V196 Q{x + 70} 160 {x + 98} 196 V334" '
            f'fill="none" stroke="{GOLD_D}" stroke-width="2" opacity="0.25"/>'
        )
    for i in range(7):
        x = i * 156 + 10
        p.append(f'<rect x="{x}" y="120" width="20" height="220" fill="{STONE}"/>')
        p.append(f'<rect x="{x - 5}" y="116" width="30" height="10" fill="{mix(STONE, GOLD, 0.2)}"/>')
        p.append(f'<rect x="{x - 5}" y="330" width="30" height="12" fill="{mix(STONE, GOLD, 0.2)}"/>')

    # Ruinas laterales, integradas en la pared.
    p.append(
        f'<path d="M0 318 L0 140 Q58 78 116 140 L116 318 Z" '
        f'fill="none" stroke="{VOID}" stroke-width="14"/>'
    )
    p.append(
        f'<path d="M844 318 L844 140 Q902 78 960 140 L960 318 Z" '
        f'fill="none" stroke="{VOID}" stroke-width="14"/>'
    )

    # Suelo de piedra en perspectiva.
    p.append('<rect y="334" width="960" height="206" fill="url(#floor)"/>')
    for y in (358, 386, 420, 462, 512):
        p.append(
            f'<line x1="0" y1="{y}" x2="960" y2="{y}" '
            f'stroke="{mix(STONE, GOLD, 0.12)}" stroke-width="2" opacity="0.5"/>'
        )
    for i in range(-5, 17):
        x = i * 80
        p.append(
            f'<line x1="{480 + (x - 480) * 0.28}" y1="334" x2="{x}" y2="540" '
            f'stroke="{mix(STONE, GOLD, 0.12)}" stroke-width="2" opacity="0.38"/>'
        )
    for _ in range(24):
        x = rnd.randrange(0, 960)
        y = rnd.randrange(344, 536)
        ln = rnd.randrange(6, 22)
        p.append(
            f'<path d="M{x} {y} l{ln} {rnd.choice((-3, 2, 4))}" '
            f'stroke="{VOID}" stroke-width="2" opacity="0.5" fill="none"/>'
        )

    # Sombras de columnas, difusas y puramente decorativas.
    for x in (20, 176, 332, 488, 644, 800, 940):
        p.append(
            f'<ellipse cx="{x}" cy="344" rx="34" ry="9" fill="{VOID}" '
            'opacity="0.62" filter="url(#shadow)"/>'
        )
    p.append('<rect width="960" height="540" fill="url(#vignette)"/>')
    return "\n".join(p)


# ---------------------------------------------------------------------------
# Iconos
# ---------------------------------------------------------------------------
def icon_defs(gradient_id: str, top: str, bottom: str) -> str:
    return (
        f'<defs><linearGradient id="{gradient_id}" x1="0" y1="0" x2="0" y2="1">'
        f'<stop offset="0" stop-color="{top}"/>'
        f'<stop offset="1" stop-color="{bottom}"/>'
        "</linearGradient></defs>"
    )


ICONS: dict[str, tuple[str, str]] = {
    "potion": (
        icon_defs("p", BLOOD_L, BLOOD_D),
        f'<rect x="18" y="4" width="12" height="7" rx="2" fill="{GOLD}" stroke="{VOID}" stroke-width="2"/>'
        f'<path d="M15 11 H33 L38 27 Q40 40 24 42 Q8 40 10 27 Z" '
        f'fill="url(#p)" stroke="{VOID}" stroke-width="3"/>'
        f'<path d="M13 25 Q16 34 21 37" stroke="{BONE}" stroke-width="2" fill="none" opacity="0.7"/>'
        f'<circle cx="28" cy="27" r="3" fill="{BONE}" opacity="0.55"/>'
        f'<rect x="17" y="9" width="14" height="3" fill="{GOLD_D}"/>',
    ),
    "chest": (
        "",
        f'<rect x="3" y="19" width="42" height="25" rx="3" fill="{mix(GOLD, STONE, 0.45)}" '
        f'stroke="{VOID}" stroke-width="3"/>'
        f'<path d="M3 23 Q24 3 45 23 Z" fill="{GOLD_D}" stroke="{VOID}" stroke-width="3"/>'
        f'<rect x="4" y="23" width="40" height="4" fill="{GOLD}"/>'
        f'<rect x="20" y="21" width="8" height="14" rx="2" fill="{GOLD}" stroke="{VOID}" stroke-width="2"/>'
        f'<circle cx="24" cy="28" r="2" fill="{BLOOD}"/>'
        f'<rect x="7" y="30" width="4" height="9" fill="{GOLD}"/>'
        f'<rect x="37" y="30" width="4" height="9" fill="{GOLD}"/>',
    ),
    "healing_station": (
        "",
        f'<path d="M5 42 L10 28 H38 L43 42 Z" fill="{STONE}" stroke="{VOID}" stroke-width="3"/>'
        f'<rect x="11" y="10" width="26" height="20" rx="3" fill="{NATURE_D}" '
        f'stroke="{VOID}" stroke-width="3"/>'
        f'<rect x="21" y="13" width="6" height="14" fill="{NATURE_L}"/>'
        f'<rect x="17" y="17" width="14" height="6" fill="{NATURE_L}"/>'
        f'<circle cx="24" cy="20" r="10" fill="none" stroke="{GOLD}" '
        f'stroke-width="2" opacity="0.65"/>',
    ),
    "skill_warrior": (
        "",
        f'<path d="M27 5 L43 5 L43 21 L20 44 L11 35 Z" fill="{STEEL}" stroke="{VOID}" stroke-width="3"/>'
        f'<path d="M27 5 V21 H43" fill="none" stroke="{BONE}" stroke-width="2"/>'
        f'<path d="M8 30 Q4 38 9 44 Q16 47 20 40 Z" fill="{BLOOD}" stroke="{GOLD}" stroke-width="2"/>',
    ),
    "skill_mage": (
        icon_defs("m", ARCANE_L, ARCANE_D),
        f'<circle cx="24" cy="24" r="17" fill="url(#m)" stroke="{GOLD}" stroke-width="2"/>'
        f'<path d="M24 7 L28 20 L41 24 L28 28 L24 41 L20 28 L7 24 L20 20 Z" fill="{BONE}"/>'
        f'<circle cx="24" cy="24" r="4" fill="{ARCANE}"/>',
    ),
    "skill_archer": (
        "",
        f'<path d="M14 5 Q42 24 14 43" stroke="{GOLD}" stroke-width="5" fill="none"/>'
        f'<line x1="14" y1="5" x2="14" y2="43" stroke="{BONE}" stroke-width="2"/>'
        f'<line x1="8" y1="24" x2="41" y2="24" stroke="{NATURE_L}" stroke-width="3"/>'
        f'<path d="M41 24 L34 19 M41 24 L34 29" stroke="{BONE}" stroke-width="2" fill="none"/>',
    ),
    "skill_assassin": (
        "",
        f'<path d="M8 40 L35 8 L41 13 L14 45 Z" fill="{STEEL_L}" stroke="{VOID}" stroke-width="2"/>'
        f'<path d="M40 40 L13 8 L7 13 L34 45 Z" fill="{STEEL}" stroke="{VOID}" stroke-width="2"/>'
        f'<circle cx="24" cy="24" r="4" fill="{BLOOD}" stroke="{GOLD}" stroke-width="2"/>',
    ),
    "skill_healer": (
        icon_defs("h", NATURE_L, NATURE_D),
        f'<circle cx="24" cy="24" r="19" fill="url(#h)" stroke="{GOLD}" stroke-width="2"/>'
        f'<rect x="20" y="9" width="8" height="30" rx="2" fill="{BONE}"/>'
        f'<rect x="9" y="20" width="30" height="8" rx="2" fill="{BONE}"/>'
        f'<circle cx="24" cy="24" r="4" fill="{NATURE}"/>',
    ),
    "shield": (
        "",
        f'<path d="M24 3 L43 11 V27 Q43 39 24 45 Q5 39 5 27 V11 Z" '
        f'fill="{BLOOD_D}" stroke="{GOLD}" stroke-width="3"/>'
        f'<path d="M24 9 V39 M12 20 H36" stroke="{GOLD}" stroke-width="3" opacity="0.8"/>'
        f'<circle cx="24" cy="24" r="5" fill="{STEEL}"/>',
    ),
    "clock": (
        "",
        f'<circle cx="24" cy="24" r="19" fill="{STONE}" stroke="{GOLD}" stroke-width="3"/>'
        f'<circle cx="24" cy="24" r="14" fill="none" stroke="{BONE_D}" stroke-width="2"/>'
        f'<path d="M24 11 V24 L34 29" stroke="{BONE}" stroke-width="3" fill="none"/>'
        f'<circle cx="24" cy="24" r="2" fill="{BLOOD_L}"/>',
    ),
    "nav_play": (
        "",
        f'<path d="M14 7 L41 24 L14 41 Z" fill="{NATURE}" stroke="{GOLD}" '
        f'stroke-width="3" stroke-linejoin="round"/>'
        f'<path d="M18 14 L33 24 L18 34 Z" fill="{BONE}" opacity="0.85"/>',
    ),
    "nav_lab": (
        "",
        f'<path d="M19 5 H29 V18 L39 37 Q41 43 34 43 H14 Q7 43 9 37 L19 18 Z" '
        f'fill="{STONE}" stroke="{GOLD}" stroke-width="3"/>'
        f'<path d="M13 32 H35 L38 39 H10 Z" fill="{ARCANE}"/>'
        f'<circle cx="21" cy="27" r="2" fill="{ARCANE_L}"/>'
        f'<circle cx="27" cy="35" r="2" fill="{BONE}" opacity="0.7"/>',
    ),
    "nav_history": (
        "",
        f'<path d="M6 10 H42 V38 H6 Z" fill="{BONE_D}" stroke="{GOLD}" stroke-width="3"/>'
        f'<path d="M12 17 H36 M12 24 H30 M12 31 H34" stroke="{STONE}" stroke-width="3"/>'
        f'<path d="M33 12 A13 13 0 1 0 40 24" fill="none" stroke="{BLOOD_L}" '
        f'stroke-width="3" stroke-linecap="round"/>'
        f'<path d="M33 6 V13 H40" fill="none" stroke="{BLOOD_L}" stroke-width="3"/>',
    ),
    "nav_settings": (
        "",
        f'<path d="M20 3 H28 L30 9 L36 12 L42 9 L46 16 L41 21 V27 L46 32 '
        f'L42 39 L36 36 L30 39 L28 45 H20 L18 39 L12 36 L6 39 L2 32 '
        f'L7 27 V21 L2 16 L6 9 L12 12 L18 9 Z" fill="{STONE}" '
        f'stroke="{GOLD}" stroke-width="2"/>'
        f'<circle cx="24" cy="24" r="9" fill="{BLOOD_D}" stroke="{GOLD}" stroke-width="2"/>'
        f'<circle cx="24" cy="24" r="3" fill="{BONE}"/>',
    ),
    "nav_credits": (
        "",
        f'<path d="M24 5 Q8 14 8 28 Q8 40 24 45 Q40 40 40 28 Q40 14 24 5 Z" '
        f'fill="none" stroke="{NATURE}" stroke-width="3"/>'
        f'<path d="M13 16 L9 22 M13 30 L10 35 M35 16 L39 22 M35 30 L38 35" '
        f'stroke="{NATURE_L}" stroke-width="2"/>'
        f'<path d="M24 13 L27 21 L35 24 L27 27 L24 35 L21 27 L13 24 L21 21 Z" fill="{GOLD}"/>',
    ),
    "nav_exit": (
        "",
        f'<path d="M5 7 H24 V41 H5 Z" fill="{STONE}" stroke="{GOLD}" stroke-width="3"/>'
        f'<path d="M28 24 H43 M36 17 L43 24 L36 31" fill="none" '
        f'stroke="{BLOOD_L}" stroke-width="4" stroke-linecap="round" stroke-linejoin="round"/>'
        f'<circle cx="18" cy="24" r="2" fill="{GOLD}"/>',
    ),
}


def build_logo() -> str:
    """Monograma BS angular;Sin texto convertido en paths."""
    p: list[str] = []
    p.append(
        f'<path d="M16 20 H300 L584 20 M16 150 H300 L584 150" '
        f'stroke="{GOLD_D}" stroke-width="3" opacity="0.7"/>'
    )
    p.append(
        f'<path d="M300 6 L352 58 L300 128 L248 58 Z" fill="{STONE}" '
        f'stroke="{GOLD}" stroke-width="4"/>'
    )
    p.append(
        f'<path d="M300 16 L338 56 L300 116 L262 56 Z" fill="none" '
        f'stroke="{BLOOD}" stroke-width="2" opacity="0.8"/>'
    )
    # B estilizada.
    p.append(
        f'<path d="M272 32 H294 Q308 32 308 44 Q308 53 298 56 '
        f'Q310 59 310 70 Q310 84 294 84 H272 Z M282 40 V52 H293 '
        f'Q299 52 299 46 Q299 40 293 40 Z M282 60 V76 H294 '
        f'Q300 76 300 68 Q300 60 294 60 Z" fill="{BONE}"/>'
    )
    # S estilizada, entrelazada con la B.
    p.append(
        f'<path d="M331 32 H349 Q361 32 361 42 Q361 50 348 53 '
        f'L334 56 Q332 58 340 60 L350 63 Q361 66 361 74 '
        f'Q361 84 347 84 H325 V75 H345 Q351 75 351 70 '
        f'Q351 66 343 64 L331 61 Q317 57 320 46 '
        f'Q322 36 333 35 L341 34 V41 L331 41 Z" fill="{GOLD}"/>'
    )
    p.append(
        f'<path d="M268 94 H332 M276 102 H324" stroke="{BLOOD_L}" '
        f'stroke-width="3" opacity="0.8"/>'
    )
    return "\n".join(p)


# ---------------------------------------------------------------------------
# Efectos (64x64)
# ---------------------------------------------------------------------------
EFFECTS: dict[str, tuple[str, str]] = {
    "slash": (
        "",
        f'<path d="M5 46 Q30 30 54 6" stroke="{BONE}" stroke-width="8" '
        f'fill="none" stroke-linecap="round"/>'
        f'<path d="M9 52 Q36 34 58 12" stroke="{BLOOD_L}" stroke-width="3" '
        f'fill="none" stroke-linecap="round" opacity="0.9"/>'
        f'<path d="M8 40 Q14 34 18 34" stroke="{GOLD}" stroke-width="2" fill="none"/>',
    ),
    "magic": (
        "",
        f'<circle cx="32" cy="32" r="20" fill="{ARCANE}" opacity="0.55"/>'
        f'<circle cx="32" cy="32" r="12" fill="{ARCANE_L}" opacity="0.85"/>'
        f'<circle cx="32" cy="32" r="5" fill="{BONE}"/>'
        f'<path d="M32 4 V17 M32 47 V60 M4 32 H17 M47 32 H60" '
        f'stroke="{ARCANE_L}" stroke-width="3"/>'
        f'<path d="M14 14 L20 20 M50 14 L44 20 M14 50 L20 44 M50 50 L44 44" '
        f'stroke="{GOLD}" stroke-width="2" opacity="0.8"/>',
    ),
    "arrow": (
        "",
        f'<line x1="4" y1="32" x2="47" y2="32" stroke="{BONE_D}" stroke-width="4"/>'
        f'<path d="M47 32 L36 23 M47 32 L36 41" stroke="{NATURE_L}" '
        f'stroke-width="3" fill="none"/>'
        f'<path d="M7 32 L14 27 M7 32 L14 37" stroke="{GOLD}" stroke-width="2" fill="none"/>',
    ),
    "heal": (
        "",
        f'<circle cx="32" cy="32" r="23" fill="{NATURE}" opacity="0.28"/>'
        f'<circle cx="32" cy="32" r="23" fill="none" stroke="{NATURE_L}" '
        f'stroke-width="2" opacity="0.75"/>'
        f'<rect x="27" y="13" width="10" height="38" rx="3" fill="{BONE}"/>'
        f'<rect x="13" y="27" width="38" height="10" rx="3" fill="{BONE}"/>'
        f'<rect x="30" y="16" width="4" height="32" fill="{NATURE_L}"/>'
        f'<rect x="16" y="30" width="32" height="4" fill="{NATURE_L}"/>',
    ),
    "projectile": (
        "",
        f'<circle cx="30" cy="30" r="16" fill="{ARCANE}" opacity="0.35"/>'
        f'<path d="M6 40 L30 30 L54 20 L34 34 Z" fill="{ARCANE_L}"/>'
        f'<circle cx="30" cy="30" r="6" fill="{BONE}"/>'
        f'<path d="M14 46 H24 M40 14 H50" stroke="{GOLD}" stroke-width="2" opacity="0.7"/>',
    ),
    "ember": (
        "",
        f'<path d="M30 56 Q12 40 22 18 Q24 28 31 22 Q32 10 40 4 '
        f'Q44 30 30 56 Z" fill="{BLOOD}"/>'
        f'<path d="M30 52 Q21 40 28 28 Q30 34 35 30 Q36 40 30 52 Z" fill="{GOLD}"/>'
        f'<circle cx="24" cy="12" r="2" fill="{BONE}" opacity="0.8"/>'
        f'<circle cx="46" cy="18" r="2" fill="{BLOOD_L}" opacity="0.8"/>',
    ),
    "ring": (
        "",
        f'<circle cx="32" cy="32" r="24" fill="none" stroke="{BLOOD_L}" '
        f'stroke-width="4" opacity="0.95"/>'
        f'<circle cx="32" cy="32" r="18" fill="none" stroke="{GOLD}" '
        f'stroke-width="2" opacity="0.55"/>'
        f'<rect x="29" y="4" width="6" height="6" fill="{BONE}"/>'
        f'<rect x="29" y="54" width="6" height="6" fill="{BONE}"/>',
    ),
    "shield": (
        "",
        f'<path d="M32 4 L56 13 V32 Q56 48 32 60 Q8 48 8 32 V13 Z" '
        f'fill="{STEEL}" stroke="{GOLD}" stroke-width="3"/>'
        f'<path d="M32 12 V52 M18 28 H46" stroke="{BONE}" stroke-width="3" opacity="0.65"/>'
        f'<circle cx="32" cy="32" r="6" fill="{BLOOD}"/>',
    ),
    "critical": (
        "",
        f'<path d="M32 3 L39 21 L58 16 L47 32 L58 48 L39 43 '
        f'L32 61 L25 43 L6 48 L17 32 L6 16 L25 21 Z" fill="{GOLD}"/>'
        f'<path d="M32 12 L37 28 L52 24 L43 34 L52 44 L37 40 '
        f'L32 56 L27 40 L12 44 L21 34 L12 24 L27 28 Z" fill="{BLOOD}"/>'
        f'<rect x="29" y="23" width="6" height="14" fill="{BONE}"/>'
        f'<rect x="29" y="40" width="6" height="6" fill="{BONE}"/>',
    ),
    "phase": (
        "",
        f'<circle cx="32" cy="32" r="23" fill="{BLOOD_D}"/>'
        f'<path d="M32 9 A23 23 0 0 1 32 55 Z" fill="{ARCANE}"/>'
        f'<path d="M32 6 Q27 20 35 32 Q27 44 32 58" fill="none" '
        f'stroke="{BONE}" stroke-width="3"/>'
        f'<circle cx="32" cy="32" r="27" fill="none" stroke="{GOLD}" '
        f'stroke-width="2" opacity="0.7"/>',
    ),
    "dodge": (
        "",
        f'<path d="M8 50 L30 12 M20 52 L42 14 M32 54 L54 16" '
        f'stroke="{STEEL}" stroke-width="4" opacity="0.55" stroke-linecap="round"/>'
        f'<path d="M38 52 L58 16" stroke="{BONE}" stroke-width="3" '
        f'stroke-linecap="round"/>'
        f'<circle cx="54" cy="14" r="5" fill="{NATURE_L}" opacity="0.8"/>',
    ),
    "resource": (
        "",
        f'<rect x="15" y="8" width="34" height="48" rx="6" fill="{STONE}" '
        f'stroke="{GOLD}" stroke-width="3"/>'
        f'<rect x="20" y="26" width="24" height="25" rx="3" fill="{GOLD}"/>'
        f'<rect x="22" y="4" width="20" height="7" rx="2" fill="{GOLD_D}"/>'
        f'<rect x="24" y="32" width="5" height="14" fill="{BONE}" opacity="0.85"/>'
        f'<circle cx="33" cy="35" r="5" fill="none" stroke="{BONE}" '
        f'stroke-width="2" opacity="0.8"/>',
    ),
    "danger": (
        "",
        f'<path d="M32 5 L60 56 H4 Z" fill="{BLOOD}" stroke="{GOLD}" '
        f'stroke-width="3" stroke-linejoin="round"/>'
        f'<path d="M32 18 V39" stroke="{BONE}" stroke-width="6" stroke-linecap="round"/>'
        f'<circle cx="32" cy="48" r="3" fill="{BONE}"/>',
    ),
}


# ---------------------------------------------------------------------------
# Escritura de recursos
# ---------------------------------------------------------------------------
def write_characters() -> None:
    for name in HEROES:
        body = draw_hero(name, 0).svg_rects(2)
        write_svg(
            A / "characters" / f"{name}.svg",
            96,
            112,
            body,
            extra='shape-rendering="crispEdges"',
        )
        portrait = draw_portrait(name).svg_rects(2)
        write_svg(
            A / "characters" / "portraits" / f"{name}.svg",
            128,
            128,
            portrait,
            extra='shape-rendering="crispEdges"',
        )


def write_spritesheets() -> None:
    for name in HEROES:
        sheet = Image.new("RGBA", (14 * 96, 112), (0, 0, 0, 0))
        for index, _label in enumerate(FRAME_ORDER):
            frame = draw_hero(name, index).png(2)
            assert frame.size == (96, 112)
            sheet.paste(frame, (index * 96, 0), frame)
        assert sheet.size == (1344, 112)
        sheet.save(A / "spritesheets" / f"{name}.png", format="PNG", optimize=True)


def write_icons() -> None:
    for name, (defs, body) in ICONS.items():
        write_svg(A / "icons" / f"{name}.svg", 48, 48, body, defs=defs)
    write_svg(A / "icons" / "logo.svg", 600, 170, build_logo())


def write_effects() -> None:
    for name, (defs, body) in EFFECTS.items():
        write_svg(A / "effects" / f"{name}.svg", 64, 64, body, defs=defs)


def write_backgrounds() -> None:
    write_svg(
        A / "backgrounds" / "menu.svg",
        1280,
        720,
        build_menu(),
        extra='preserveAspectRatio="xMidYMid slice"',
    )
    write_svg(
        A / "backgrounds" / "arena.svg",
        960,
        540,
        build_arena(),
        extra='preserveAspectRatio="xMidYMid slice"',
    )


def write_qrc() -> None:
    assets = sorted(p for p in A.rglob("*") if p.is_file())
    lines = [
        "<RCC>",
        '    <qresource prefix="/">',
        "        <file>styles/dark.qss</file>",
    ]
    for path in assets:
        alias = path.relative_to(ROOT).as_posix()
        lines.append(f'        <file alias="{alias}">../{alias}</file>')
    lines += ["    </qresource>", "</RCC>", ""]
    QRC.write_text("\n".join(lines), encoding="utf-8")


def verify() -> None:
    for path in sorted((A / "spritesheets").glob("*.png")):
        with Image.open(path) as img:
            if img.size != (1344, 112):
                raise RuntimeError(f"Spritesheet inválida: {path} -> {img.size}")
            if img.mode != "RGBA":
                raise RuntimeError(f"Spritesheet sin alfa: {path} -> {img.mode}")
    ring = (A / "effects" / "ring.svg").read_text(encoding="utf-8")
    if 'cx="32" cy="32" r="24"' not in ring:
        raise RuntimeError("ring.svg no usa cx=32 cy=32 r=24")
    for path in sorted(A.rglob("*.svg")):
        text = path.read_text(encoding="utf-8")
        if 'stdDeviation="#' in text:
            raise RuntimeError(f"stdDeviation con color en {path}")
        if "</text>" in text or "<text" in text:
            raise RuntimeError(f"Etiqueta <text> no permitida en {path}")


def main() -> None:
    write_characters()
    for phase in (1, 2, 3):
        write_boss(phase)
    write_backgrounds()
    write_icons()
    write_effects()
    write_spritesheets()
    write_qrc()
    verify()
    count = len([p for p in A.rglob("*") if p.is_file()])
    print(f"Recursos V3 generados y verificados: {count}")


if __name__ == "__main__":
    main()

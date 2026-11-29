#!/usr/bin/env python3
"""Genera recursos SVG originales para BattleSync (pixel art procedural).

Todos los recursos son creados por este script; no se usan imágenes de terceros.
Uso: python scripts/generate_assets.py
"""
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
A = ROOT / "assets"
(A / "characters").mkdir(parents=True, exist_ok=True)
(A / "bosses").mkdir(parents=True, exist_ok=True)
(A / "backgrounds").mkdir(parents=True, exist_ok=True)
(A / "icons").mkdir(parents=True, exist_ok=True)
(A / "effects").mkdir(parents=True, exist_ok=True)


def svg(header, body):
    return f'<svg xmlns="http://www.w3.org/2000/svg" {header}>\n{body}\n</svg>\n'


def pixels(path, rows, palette, scale=4, glow=None):
    w = len(rows[0]) * scale
    h = len(rows) * scale
    body = []
    if glow:
        body.append(f'<defs><filter id="g"><feGaussianBlur stdDeviation="{glow}"/></filter></defs>')
        body.append(f'<ellipse cx="{w//2}" cy="{h//2}" rx="{w//2}" ry="{h//2}" fill="{glow}" opacity="0.35" filter="url(#g)"/>')
    for y, row in enumerate(rows):
        for x, ch in enumerate(row):
            if ch in palette:
                body.append(f'<rect x="{x*scale}" y="{y*scale}" width="{scale}" height="{scale}" fill="{palette[ch]}"/>')
    (path).write_text(svg(f'viewBox="0 0 {w} {h}" width="{w}" height="{h}" shape-rendering="crispEdges"', "\n".join(body)), encoding="utf-8")


HERO_ROWS = [
    "................",
    ".....aaaaaa.....",
    "....abbbbbba....",
    "....abbbbbba....",
    "....adddddda....",
    "....adededa.....",
    "....adddddda....",
    ".....cccccc.....",
    "...ccggggggcc...",
    "..ccgghhhhggcc..",
    "..ccgghhhhggcc..",
    "...ccggggggcc...",
    ".....gg..gg.....",
    ".....gg..gg.....",
    ".....ll..ll.....",
    "....llll.llll...",
    "....llll.llll...",
    "................",
]

HEROES = {
    "warrior": dict(pal=dict(a="#120d10", b="#8a8f9c", c="#c8a44a", g="#5d6675", h="#8e2430", d="#d9a878", e="#2b1016", l="#3c3340"), weapon='<rect x="122" y="20" width="8" height="56" fill="#c9cdd6"/><rect x="118" y="64" width="16" height="6" fill="#c8a44a"/>'),
    "mage": dict(pal=dict(a="#120d10", b="#6c3fa8", c="#b98be8", g="#4b2b7a", h="#8a5cc4", d="#d9a878", e="#2b1016", l="#2d1d49"), weapon='<rect x="126" y="24" width="6" height="52" fill="#8a5b32"/><circle cx="129" cy="18" r="9" fill="#a86cf2" opacity="0.9"/>'),
    "archer": dict(pal=dict(a="#120d10", b="#3f6b45", c="#9ac06b", g="#2f5638", h="#5f8a4a", d="#d9a878", e="#2b1016", l="#243528"), weapon='<path d="M126 16 Q150 48 126 80" stroke="#a87c42" stroke-width="5" fill="none"/><line x1="126" y1="16" x2="126" y2="80" stroke="#d8d2b8" stroke-width="2"/>'),
    "assassin": dict(pal=dict(a="#0d0b10", b="#252334", c="#6c2740", g="#34303f", h="#7a2233", d="#b98b6a", e="#c43d4d", l="#1c1a24"), weapon='<rect x="122" y="34" width="6" height="34" fill="#cfd6dd" transform="rotate(24 125 51)"/><rect x="118" y="30" width="14" height="5" fill="#7a2233" transform="rotate(24 125 51)"/>'),
    "healer": dict(pal=dict(a="#12100e", b="#d8cfae", c="#6fae7a", g="#42694f", h="#9ad6a2", d="#d9a878", e="#2b1016", l="#2f4434"), weapon='<rect x="126" y="22" width="5" height="52" fill="#9a7546"/><rect x="119" y="15" width="19" height="5" fill="#9a7546"/><rect x="121" y="11" width="15" height="5" fill="#9a7546"/><rect x="126" y="1" width="5" height="15" fill="#79d68a"/>'),
}

for name, cfg in HEROES.items():
    p = A / "characters" / f"{name}.svg"
    pixels(p, HERO_ROWS, cfg["pal"], 4)
    txt = p.read_text(encoding="utf-8")
    p.write_text(txt.replace("</svg>", cfg["weapon"] + "\n</svg>"), encoding="utf-8")

BOSS_ROWS = [
    "......aa......aa......",
    ".....aaaa....aaaa.....",
    "......aacc....ccaa....",
    ".......cccccccc.......",
    "......cchhhhhhcc......",
    ".....cchhhhhhhhcc.....",
    "......ccddddddcc......",
    "......cdeeeedecc......",
    "......cddddddddc......",
    ".......ccddddcc.......",
    "....cccccccccccc......",
    "...ccggggggggggcc.....",
    "..ccgghgggggghggcc....",
    "..ccggggggggggggcc....",
    "..ccgggggccccggggcc...",
    "...ccggggggggggcc.....",
    "....cccccccccccc......",
    ".....ccgg....ggcc.....",
    ".....ccgg....ggcc.....",
    ".....cggg....gggc.....",
    "....ccggg....gggcc....",
    "....ccggg....gggcc....",
    ".....aaa......aaa.....",
]
boss_pal = dict(a="#160d15", c="#33202c", h="#5b2331", e="#ff3b47", d="#6e2a37", g="#241923")
pixels(A / "bosses" / "guardian.svg", BOSS_ROWS, boss_pal, 5, glow="#8e1224")

# Fondo de menú: catedral oscura con vidrieras y niebla.
menu = [
    '<defs><linearGradient id="sky" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#050409"/><stop offset="0.55" stop-color="#170c16"/><stop offset="1" stop-color="#080509"/></linearGradient>',
    '<linearGradient id="win" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#5b1b2d"/><stop offset="1" stop-color="#1b0d1c"/></linearGradient></defs>',
    '<rect width="1280" height="720" fill="url(#sky)"/>',
    '<circle cx="640" cy="250" r="190" fill="#7a1b2b" opacity="0.16"/>',
]
for cx in (170, 430, 850, 1110):
    menu.append(f'<path d="M{cx-45} 470 L{cx-45} 150 Q{cx} 90 {cx+45} 150 L{cx+45} 470 Z" fill="url(#win)" stroke="#36202b" stroke-width="8"/>')
    menu.append(f'<line x1="{cx}" y1="120" x2="{cx}" y2="470" stroke="#241420" stroke-width="7"/>')
    menu.append(f'<line x1="{cx-45}" y1="300" x2="{cx+45}" y2="300" stroke="#241420" stroke-width="7"/>')
    for i in range(5):
        menu.append(f'<circle cx="{cx-25+i*13}" cy="{210+(i%2)*38}" r="4" fill="#c55353" opacity="0.5"/>')
menu += [
    '<rect y="470" width="1280" height="250" fill="#0a070b"/>',
    '<path d="M0 470 L1280 470" stroke="#6b4a2e" stroke-width="4" opacity="0.5"/>',
]
for i in range(16):
    menu.append(f'<line x1="{i*90}" y1="470" x2="{(i-5)*90}" y2="720" stroke="#241520" stroke-width="2"/>')
for i in range(26):
    y = 480 + (i * 37) % 230
    menu.append(f'<ellipse cx="{(i*173)%1280}" cy="{y}" rx="120" ry="16" fill="#b73c4a" opacity="0.05"/>')
(A / "backgrounds" / "menu.svg").write_text(svg('viewBox="0 0 1280 720" width="1280" height="720" preserveAspectRatio="xMidYMid slice"', "\n".join(menu)), encoding="utf-8")

# Fondo de arena: mazmorra con losas, runas y altar.
arena = [
    '<defs><linearGradient id="wall" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#120b14"/><stop offset="1" stop-color="#24131c"/></linearGradient>',
    '<radialGradient id="floor"><stop offset="0" stop-color="#3a2027"/><stop offset="1" stop-color="#0b070c"/></radialGradient></defs>',
    '<rect width="960" height="540" fill="url(#wall)"/>',
    '<rect y="250" width="960" height="290" fill="url(#floor)"/>',
    '<ellipse cx="480" cy="380" rx="330" ry="150" fill="none" stroke="#7a4a3c" stroke-width="3" opacity="0.55"/>',
    '<ellipse cx="480" cy="380" rx="250" ry="110" fill="none" stroke="#b08a4a" stroke-width="2" opacity="0.35"/>',
]
for i in range(8):
    x = 40 + i * 125
    arena.append(f'<rect x="{x}" y="40" width="70" height="210" fill="#1a0f18" stroke="#3a2430" stroke-width="3"/>')
    arena.append(f'<rect x="{x+12}" y="70" width="46" height="120" fill="#4d1b28" opacity="0.35"/>')
for i in range(12):
    y = 270 + i * 23
    arena.append(f'<line x1="0" y1="{y}" x2="960" y2="{y}" stroke="#3d2530" stroke-width="1" opacity="0.4"/>')
for i in range(14):
    x = i * 75
    arena.append(f'<line x1="{x}" y1="250" x2="{x-70 if i%2 else x+70}" y2="540" stroke="#3d2530" stroke-width="1" opacity="0.3"/>')
for a in range(0, 360, 45):
    import math
    x = 480 + 300 * math.cos(math.radians(a))
    y = 380 + 135 * math.sin(math.radians(a))
    arena.append(f'<circle cx="{x:.0f}" cy="{y:.0f}" r="7" fill="#9a6a3c" opacity="0.5"/>')
(A / "backgrounds" / "arena.svg").write_text(svg('viewBox="0 0 960 540" width="960" height="540" preserveAspectRatio="xMidYMid slice"', "\n".join(arena)), encoding="utf-8")

# Iconos y efectos.
icons = {
    "potion": '<defs><linearGradient id="p" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#e34d6a"/><stop offset="1" stop-color="#6e1230"/></linearGradient></defs><rect x="11" y="4" width="10" height="7" rx="2" fill="#b9a878"/><path d="M9 11 H23 L26 30 Q26 38 16 38 Q6 38 6 30 Z" fill="url(#p)" stroke="#2a101c" stroke-width="2"/><circle cx="13" cy="24" r="3" fill="#ff9ab0" opacity="0.8"/>',
    "chest": '<rect x="3" y="16" width="42" height="26" rx="3" fill="#5b3a22" stroke="#22130d" stroke-width="3"/><path d="M3 22 Q24 2 45 22 Z" fill="#7a5230" stroke="#22130d" stroke-width="3"/><rect x="20" y="19" width="8" height="14" rx="2" fill="#d8b34e"/><rect x="4" y="27" width="40" height="4" fill="#c8a44a"/>',
    "healing_station": '<rect x="7" y="30" width="34" height="14" fill="#2f4a39" stroke="#14241b" stroke-width="2"/><rect x="13" y="8" width="22" height="24" rx="3" fill="#3f6b50" stroke="#14241b" stroke-width="2"/><rect x="21" y="2" width="6" height="8" fill="#8fdd9e"/><rect x="17" y="14" width="14" height="4" fill="#8fdd9e"/><rect x="22" y="9" width="4" height="14" fill="#8fdd9e"/>',
    "skill_warrior": '<path d="M8 40 L38 8 L42 12 L12 44 Z" fill="#c9cdd6"/><rect x="5" y="41" width="12" height="5" fill="#c8a44a"/>',
    "skill_mage": '<circle cx="24" cy="24" r="15" fill="#4b2b7a" stroke="#a86cf2" stroke-width="3"/><path d="M24 8 L28 20 L40 24 L28 28 L24 40 L20 28 L8 24 L20 20 Z" fill="#c08cff"/>',
    "skill_archer": '<path d="M14 6 Q42 24 14 42" stroke="#a87c42" stroke-width="4" fill="none"/><line x1="14" y1="6" x2="14" y2="42" stroke="#e0d8b8" stroke-width="2"/><line x1="8" y1="24" x2="40" y2="24" stroke="#9ac06b" stroke-width="3"/>',
    "skill_assassin": '<path d="M8 38 L36 10 L41 15 L13 43 Z" fill="#cfd6dd"/><path d="M6 42 L12 36" stroke="#c43d4d" stroke-width="4"/>',
    "skill_healer": '<circle cx="24" cy="24" r="17" fill="#2c5b3c" stroke="#9ad6a2" stroke-width="3"/><rect x="21" y="11" width="6" height="26" fill="#9ad6a2"/><rect x="11" y="21" width="26" height="6" fill="#9ad6a2"/>',
    "shield": '<path d="M24 4 L42 11 V26 Q42 38 24 44 Q6 38 6 26 V11 Z" fill="#5d6675" stroke="#c8a44a" stroke-width="3"/>',
    "clock": '<circle cx="24" cy="24" r="18" fill="#241923" stroke="#c8a44a" stroke-width="3"/><line x1="24" y1="24" x2="24" y2="12" stroke="#e0cfae" stroke-width="3"/><line x1="24" y1="24" x2="34" y2="28" stroke="#e0cfae" stroke-width="3"/>',
}
for name, body in icons.items():
    (A / "icons" / f"{name}.svg").write_text(svg('viewBox="0 0 48 48" width="48" height="48"', body), encoding="utf-8")

logo = [
    '<defs><linearGradient id="g" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#f0d99b"/><stop offset="1" stop-color="#b07c3c"/></linearGradient></defs>',
    '<path d="M20 70 H580 M20 82 H580" stroke="#8a5a34" stroke-width="2" opacity="0.7"/>',
    '<path d="M300 8 L325 34 L300 60 L275 34 Z" fill="#7c1c2c" stroke="#c8a44a" stroke-width="2"/>',
    '<circle cx="300" cy="34" r="7" fill="#e6c675"/>',
    '<text x="300" y="126" text-anchor="middle" font-family="Georgia,serif" font-size="76" font-weight="bold" fill="url(#g)" letter-spacing="4">BATTLESYNC</text>',
    '<text x="300" y="156" text-anchor="middle" font-family="Georgia,serif" font-size="22" fill="#b9868b" letter-spacing="6">CONCURRENT BOSS BATTLE</text>',
    '<path d="M40 140 L4 112 M560 140 L596 112" stroke="#8a5a34" stroke-width="3"/>',
]
(A / "icons" / "logo.svg").write_text(svg('viewBox="0 0 600 170" width="600" height="170"', "\n".join(logo)), encoding="utf-8")

effects = {
    "slash": '<path d="M6 42 Q34 26 52 6" stroke="#ffe0a0" stroke-width="7" fill="none" stroke-linecap="round"/><path d="M10 48 Q38 32 58 10" stroke="#c43d4d" stroke-width="3" fill="none" opacity="0.8"/>',
    "magic": '<circle cx="32" cy="32" r="20" fill="#8b4fd6" opacity="0.55"/><circle cx="32" cy="32" r="10" fill="#d7b4ff"/><path d="M32 2 V62 M2 32 H62" stroke="#b98be8" stroke-width="2"/>',
    "arrow": '<line x1="4" y1="32" x2="46" y2="32" stroke="#e0d8b8" stroke-width="4"/><path d="M46 32 L36 24 M46 32 L36 40" stroke="#9ac06b" stroke-width="3" fill="none"/>',
    "heal": '<circle cx="32" cy="32" r="22" fill="#3f8f58" opacity="0.35"/><rect x="27" y="14" width="10" height="36" rx="3" fill="#9ad6a2"/><rect x="14" y="27" width="36" height="10" rx="3" fill="#9ad6a2"/>',
    "projectile": '<circle cx="24" cy="24" r="12" fill="#a86cf2" opacity="0.5"/><circle cx="24" cy="24" r="6" fill="#e4ccff"/>',
    "ember": '<path d="M24 44 Q8 30 20 12 Q22 22 28 18 Q30 8 36 6 Q40 28 24 44 Z" fill="#e05a3a" opacity="0.85"/>',
    "ring": '<circle cx="48" cy="48" r="40" fill="none" stroke="#ff5b63" stroke-width="6" opacity="0.8"/>',
}
for name, body in effects.items():
    (A / "effects" / f"{name}.svg").write_text(svg('viewBox="0 0 64 64" width="64" height="64"', body), encoding="utf-8")

print("Recursos generados:", sum(len(list(p.glob('*.svg'))) for p in A.iterdir() if p.is_dir()))

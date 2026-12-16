"""Render Sofle keymap layers (qmk c2json output) to SVG files.

Usage: python3 gen_svg.py <keymap.json> <keyboard.json> <out_dir>
"""
import json
import os
import sys
from html import escape

keymap_path, kb_path, out_dir = sys.argv[1:4]
layers = json.load(open(keymap_path))["layers"]
geom = json.load(open(kb_path))["layouts"]["LAYOUT"]["layout"]
assert all(len(l) == len(geom) for l in layers), "layer length != layout length"

NAMES = ["QWERTY", "COLEMAK", "LOWER", "RAISE", "ADJUST"]
FILES = ["qwerty", "colemak", "lower", "raise", "adjust"]
NOTES = {
    0: "Encoder: cuộn chuột dọc. Nút encoder trái: Mute. Giữ LOWER + RAISE = ADJUST.",
    1: "Encoder: cuộn chuột dọc. Nút encoder trái: Mute. Giữ LOWER + RAISE = ADJUST.",
    2: "Encoder: cuộn chuột ngang. ` góc trái trên: giữ LOWER + đúng một Ctrl trái + ấn = BOOT (bootloader).",
    3: "Encoder: cuộn chuột dọc. Tổ hợp Ctrl tự đổi sang Cmd khi bật chế độ Mac.",
    4: "Encoder: âm lượng. BOOT = vào bootloader. Mac/Win = đổi Ctrl và GUI.",
}
ENCODER_IDX = {42, 43}

LABELS = {
    "KC_ESC": "Esc", "KC_TAB": "Tab", "KC_CAPS": "Caps", "KC_BSPC": "Bksp", "KC_ENT": "Enter",
    "KC_SPC": "Space", "KC_DEL": "Del", "KC_INS": "Ins", "KC_PSCR": "PrtSc", "KC_APP": "Menu",
    "KC_LSFT": "Shift", "KC_RSFT": "Shift", "KC_LCTL": "Ctrl", "KC_RCTL": "Ctrl",
    "KC_LGUI": "GUI", "KC_RGUI": "GUI", "KC_LALT": "Alt", "KC_RALT": "AltGr",
    "KC_QUOT": "'", "KC_SCLN": ";", "KC_COMM": ",", "KC_DOT": ".", "KC_SLSH": "/",
    "KC_BSLS": "\\", "KC_GRV": "`", "KC_MINS": "-", "KC_EQL": "=", "KC_LBRC": "[", "KC_RBRC": "]",
    "KC_EXLM": "!", "KC_AT": "@", "KC_HASH": "#", "KC_DLR": "$", "KC_PERC": "%", "KC_CIRC": "^",
    "KC_AMPR": "&", "KC_ASTR": "*", "KC_LPRN": "(", "KC_RPRN": ")", "KC_PIPE": "|", "KC_PLUS": "+",
    "KC_LCBR": "{", "KC_RCBR": "}", "KC_COLN": ":",
    "KC_UP": "↑", "KC_DOWN": "↓", "KC_LEFT": "←", "KC_RGHT": "→", "KC_PGUP": "PgUp", "KC_PGDN": "PgDn",
    "KC_MUTE": "Mute", "KC_VOLD": "Vol-", "KC_VOLU": "Vol+", "KC_MPRV": "Prev", "KC_MPLY": "Play",
    "KC_MNXT": "Next",
    "TL_LOWR": "LOWER", "TL_UPPR": "RAISE", "QK_BOOT": "BOOT", "CG_TOGG": "Mac/Win",
    "PDF(_QWERTY)": "QWERTY", "PDF(_COLEMAK)": "COLEMAK",
    "LGUI(KC_SPC)": "Lang|GUI+Spc",
    "C(KC_Z)": "Undo", "C(KC_X)": "Cut", "C(KC_C)": "Copy", "C(KC_V)": "Paste",
    "C(KC_BSPC)": "Del word",
    "KC_PRVWD": "Word ←", "KC_NXTWD": "Word →", "KC_LSTRT": "Line start", "KC_LEND": "Line end",
}
# (layer, key index) -> nhãn phụ ở góc trên trái (shift / combo)
EXTRA = {(2, 0): "Ctrl: BOOT", (2, 35): "Shift: \\"}

COLORS = {
    "normal": ("#f4f4f5", "#27272a"),
    "mod": ("#dbe4f0", "#1e3a5f"),
    "layer": ("#fde68a", "#713f12"),
    "danger": ("#fecaca", "#7f1d1d"),
    "trans": ("#fafafa", "#a1a1aa"),
    "none": ("#e4e4e7", "#a1a1aa"),
}
MODS = {"KC_LSFT", "KC_RSFT", "KC_LCTL", "KC_RCTL", "KC_LGUI", "KC_RGUI", "KC_LALT", "KC_RALT"}


def label(code):
    if code in LABELS:
        return LABELS[code]
    if code.startswith("KC_"):
        return code[3:]
    return code


def style(code):
    if code == "KC_TRNS":
        return "trans"
    if code == "KC_NO":
        return "none"
    if code in MODS:
        return "mod"
    if code in ("TL_LOWR", "TL_UPPR", "PDF(_QWERTY)", "PDF(_COLEMAK)", "CG_TOGG"):
        return "layer"
    if code == "QK_BOOT":
        return "danger"
    return "normal"


U, PAD, TOP = 58, 20, 56
max_x = max(k["x"] + k.get("w", 1) for k in geom)
max_y = max(k["y"] + k.get("h", 1) for k in geom)
W = int(max_x * U + PAD * 2)
H = int(max_y * U + TOP + PAD + 28)

os.makedirs(out_dir, exist_ok=True)
for li, layer in enumerate(layers):
    out = [
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}" '
        'font-family="Helvetica, Arial, sans-serif">',
        f'<rect width="{W}" height="{H}" rx="12" fill="#ffffff"/>',
        f'<text x="{PAD}" y="36" font-size="22" font-weight="700" fill="#18181b">{li}: {NAMES[li]}</text>',
    ]
    for i, (code, k) in enumerate(zip(layer, geom)):
        x, y = PAD + k["x"] * U, TOP + k["y"] * U
        w, h = k.get("w", 1) * U - 4, k.get("h", 1) * U - 4
        fill, ink = COLORS[style(code)]
        if i in ENCODER_IDX:
            r = min(w, h) / 2
            cx, cy = x + w / 2, y + h / 2
            out.append(f'<circle cx="{cx}" cy="{cy}" r="{r}" fill="{fill}" stroke="#71717a" stroke-width="1.5"/>')
        else:
            out.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="7" fill="{fill}" '
                       'stroke="#71717a" stroke-width="1.5"/>')
        text = "▽" if code == "KC_TRNS" else ("" if code == "KC_NO" else label(code))
        lines = text.split("|") if "|" in text and len(text) > 1 else (
            text.split(" ") if len(text) > 6 and " " in text else [text])
        fs = 19 if max(len(s) for s in lines) == 1 else 15 if max(len(s) for s in lines) <= 4 else (12 if max(len(s) for s in lines) <= 6 else 10)
        start = y + h / 2 - (len(lines) - 1) * (fs + 1) / 2 + fs * 0.35
        for n, s in enumerate(lines):
            out.append(f'<text x="{x + w / 2}" y="{start + n * (fs + 1)}" font-size="{fs}" '
                       f'text-anchor="middle" fill="{ink}">{escape(s)}</text>')
        if (li, i) in EXTRA:
            out.append(f'<text x="{x + 4}" y="{y + 11}" font-size="8.5" fill="#b91c1c">'
                       f'{escape(EXTRA[(li, i)])}</text>')
    out.append(f'<text x="{PAD}" y="{H - 14}" font-size="12" fill="#52525b">{escape(NOTES[li])}</text>')
    out.append("</svg>")
    with open(os.path.join(out_dir, FILES[li] + ".svg"), "w") as f:
        f.write("\n".join(out) + "\n")
    print("wrote", FILES[li] + ".svg")

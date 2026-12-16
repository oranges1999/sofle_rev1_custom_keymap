# Sofle rev1 custom keymap

![QWERTY](docs/layout/qwerty.svg)
![COLEMAK](docs/layout/colemak.svg)
![LOWER](docs/layout/lower.svg)
![RAISE](docs/layout/raise.svg)
![ADJUST](docs/layout/adjust.svg)

Chú thích: ▽ = trong suốt (dùng phím của layer bên dưới), ô xám = không gán phím, ô tròn = nút bấm encoder.

Tạo lại ảnh sau khi sửa `keymap.c` (chạy trong thư mục `qmk_firmware`):

```
qmk c2json -kb sofle/rev1 -km sofle_rev1_custom_keymap keyboards/sofle/keymaps/sofle_rev1_custom_keymap/keymap.c -o /tmp/keymap.json
python3 keyboards/sofle/keymaps/sofle_rev1_custom_keymap/docs/layout/gen_svg.py /tmp/keymap.json keyboards/sofle/rev1/keyboard.json keyboards/sofle/keymaps/sofle_rev1_custom_keymap/docs/layout
```

Features:

- Symmetric modifiers (CMD/Super, Alt/Opt, Ctrl, Shift)
- Various modes, can be switched (using Adjust layer and the selected one is stored in EEPROM.
- Modes for Qwerty and Colemak support
- Modes for Mac vs Linux/Win support -> different order of modifiers and different action shortcuts on the "UPPER" layer (the red one in the image). Designed to simplify transtions when switching between operating systems often.
- The OLED on master half shows selected mode and caps lock state and is rotated.
- Encoders scroll the mouse wheel (horizontal on LOWER, volume on ADJUST). Left encoder press: Mute.

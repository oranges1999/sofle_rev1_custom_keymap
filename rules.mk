TRI_LAYER_ENABLE = yes
ENCODER_MAP_ENABLE = yes
MOUSEKEY_ENABLE = yes
OLED_ENABLE = yes
OLED_DRIVER = ssd1306
SRC += oled_cyberdeck.c
# Keymap không dùng Space Cadet (SC_*) hay Grave Escape (QK_GESC): tắt để bớt flash.
SPACE_CADET_ENABLE = no
GRAVE_ESC_ENABLE = no

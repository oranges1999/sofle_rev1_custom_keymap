// Copyright 2024 Santosh Kumar (@santosh)
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#define TRI_LAYER_LOWER_LAYER 2
#define TRI_LAYER_UPPER_LAYER 3
#define TRI_LAYER_ADJUST_LAYER 4

#define OLED_DISPLAY_128X32

// Tắt cơ chế tự tắt/tự bật màn khi gõ của QMK: oled_cyberdeck.c tự bật/tắt từng màn.
// Màn trái chỉ sáng khi đổi layer, Caps Lock hoặc Mac/Win. Màn phải ngủ rồi tắt
// theo thời gian ngừng gõ.
#define OLED_TIMEOUT 0

// Đồng bộ mốc gõ phím từ master sang nửa phải, để màn phải biết bạn đang gõ ở nửa trái.
#define SPLIT_ACTIVITY_ENABLE
// Độ sáng OLED cả 2 màn (mặc định 255): 128 vẫn đủ nhìn, điểm ảnh mòn chậm hơn, đỡ ám màn
// ở màn phải (ảnh gần như đứng yên).
#define OLED_BRIGHTNESS 128
// Bớt flash cho hoạt ảnh màn phải (ATmega32U4 chỉ có 28672 byte):
// keymap không dùng phím one-shot (OSM/OSL), và chỉ có 5 layer (vừa 8 bit).
#define NO_ACTION_ONESHOT
#define LAYER_STATE_8BIT

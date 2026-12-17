# Sofle Rev1 — Cyberdeck OLED

Bàn phím: `sofle/rev1` (split Pro Micro/ATmega32U4, 2x OLED I2C SSD1306 128x32).
Nửa trái là master, nửa phải là slave.

Build: `qmk compile -kb sofle/rev1 -km sofle_rev1_custom_keymap` — OK, 28038/28672 bytes (97%, còn 634 byte: thêm gì cũng phải cân nhắc).
Nạp: `qmk flash -kb sofle/rev1 -km sofle_rev1_custom_keymap`, nạp cả 2 nửa.

Phiên bản hiển thị: v1.2.1 (`oled_cyberdeck.c`, biến `header` trong `render_left_main`).

## Boot — 5 giai đoạn tuần tự (chỉ nửa trái)

| `t` (ms)    | Nội dung                                                             |
| ----------- | -------------------------------------------------------------------- |
| 0 – 900     | Dòng 0 gõ ra `CYBERDECK`, 100ms mỗi ký tự                            |
| 900 – 2000  | Dòng 1 gõ ra `INITIATING`, 110ms mỗi ký tự                           |
| 2000 – 3500 | Dòng 2 chạy thanh progress 0 → 21 (chia làm tròn lên để đạt đủ 21)   |
| 3500 – 3600 | Xoá cả 4 dòng                                                        |
| 3600 – 5000 | Dòng 1 nháy `SYSTEM ONLINE` bằng cách đảo `invert`, nửa chu kỳ 350ms |
| 5000        | Vào `PHASE_MAIN`, ghi `main_start`                                   |

Hằng số: `BOOT_T1_MS`, `BOOT_T2_MS`, `BOOT_T3_MS`, `BOOT_T4_MS`, `BOOT_TOTAL_MS`, `BOOT_BLINK_MS`.

## Màn trái — load tuần tự rồi hiển thị trạng thái

Sau boot, 4 dòng hiện ra lần lượt theo `tm = now - main_start`: dòng 0 trong [0, 400), dòng 1 trong [400, 650), dòng 2 trong [650, 900), dòng 3 trong [900, 1150). Dòng chưa tới lượt thì để trống.

```
CYBERDECK // v1.2.1
LAYER:    QWERTY
CAPSLOCK: OFF
MODE:     WIN
```

Nhãn pad tới cột `INFO_LABEL_W` (10), value decode từng ký tự. Cả 4 dòng đều không có tiền tố `> `.

Caps lock bật thì **đảo màu cả dòng** `CAPSLOCK:` (tham số `invert` của `oled_write_info_line`).

Hàm `info_reveal(tm, from, to, since_change)` gộp hai nguồn animation vào một quy tắc: trong cửa sổ load thì chạy theo `tm`; qua cửa sổ đó thì chạy theo `since_change` khi layer/caps/mode đổi; ngoài ra trả `REVEAL_DONE`. Trả `REVEAL_HIDDEN` nghĩa là dòng chưa tới lượt.

Hằng số: `MAIN_L0_MS`, `MAIN_L1_MS`, `MAIN_L2_MS`, `MAIN_L3_MS`.

## Màn phải — chân dung thở

Nửa phải chỉ hiện một ảnh 128x32 (cận cảnh đôi mắt), không boot, không glitch. Ảnh nằm trong `portrait.h` (mảng `portrait[512]` trong PROGMEM, cùng bố cục với buffer OLED: 4 page x 128 cột, bit 0 là hàng trên của page). Cùng file có `eye_frames[EYE_FRAMES][2][4][EYE_W]`: các khung mắt từ nhắm (0) tới gần mở (3), chỉ lưu vùng 2 mắt (cột `EYE_X0[e]` .. +`EYE_W`-1), ngoài vùng đó giống hệt `portrait`; `frame_byte(f, i)` ghép lại, khung `EYE_OPEN` là nguyên `portrait`. File này sinh bằng script từ ảnh gốc, đừng sửa tay.

Hiệu ứng thở trong `render_right_portrait`: mỗi chu kỳ `BREATH_PERIOD_MS` (3600ms), trong `BREATH_IN_MS` (1500ms) đầu cả ảnh nhích lên 1px, còn lại về vị trí gốc. Ảnh phủ kín màn nên lúc nhích lên hàng dưới cùng được giữ nguyên (không để trống một vạch đen). Chớp mắt: mỗi `BLINK_PERIOD_MS` (4700ms, cố ý không chia hết cho chu kỳ thở) chạy bảng `blink_seq` dài `BLINK_MS` (300ms): mở nửa, nhắm, hé, mở nửa, gần mở (sụp nhanh, mở chậm hơn; mỗi khung ≥ 50ms vì QMK chỉ gọi `oled_task_user` mỗi `OLED_UPDATE_INTERVAL` 50ms trên bàn split), vẫn áp dụng nhích 1px nếu đang hít vào. Nhịp chớp thứ n (`now / BLINK_PERIOD_MS`) chớp 2 lần nếu bit `n % 8` của `BLINK_TWICE_MASK` (0x25, 3/8 số lần, không đều) bật: lần sau bắt đầu sau `BLINK_AGAIN_MS` (400ms). Thỉnh thoảng nháy mắt thay cho một lần chớp (`wink_seq`): nhịp thứ n với `n % WINK_EVERY == WINK_AT` (khoảng 2,5 phút một lần), bên nháy đổi mỗi lần (`SWAP_EYES`), mắt kia hơi nheo. Buffer chỉ ghi lại khi đổi pha thở hoặc đổi khung mắt.

Thỉnh thoảng vắng mặt (`render_right_away`): lần gõ phím đầu tiên khi chưa hẹn thì hẹn `away_at` sau 15-30 phút (trộn mốc gõ phím bằng phép nhân để ra số ngẫu nhiên). Tới hẹn mà đang thức (không ngủ, không vừa bị đánh thức, đã thức ít nhất `AWAY_AFTER_MS`) thì glitch `AWAY_GLITCH_MS` trên chân dung rồi vẽ bong bóng chat (viền ghi thẳng byte vào buffer, đuôi theo bảng `away_tail`, chữ tiếng Anh không dấu trong `away_text`, không ghi giờ quay lại, chọn việc theo `now % 3`), vắng `away_ms` (3, 2 hoặc 5 phút tuỳ việc), rồi quay lại bằng hoạt ảnh thức dậy (`right_asleep = true`). `last_state = AWAY_DRAWN` (0xFE) đánh dấu bong bóng đã vẽ. Màn trái `OLED_ROTATION_0`, màn phải `OLED_ROTATION_180`.

Hoạt ảnh lúc cắm điện (`render_right_boot`, `RB_TOTAL_MS` 4s, chạy 1 lần, cờ `rb_done`): `die_frame` nặng nhẹ dần trên khung nhắm, hiện sạch, `apply_jerk`, nằm im, rồi mở mắt chậm kiểu ngái ngủ theo bảng `rb_seq` (mốc ms, khung): hé, mở nửa, sụp lại, mở nửa, gần mở, mở, rồi từ `RB_BLINK_AT` chớp 2 cái bằng đúng `blink_seq` của nhịp chớp thường. Các khung vẽ sẵn offline, không dựng hình lúc chạy: mi trên (khối nét mi, chùm mi đuôi mắt, nét mi khoé trong) co lại và trượt xuống theo mí tới đường mi cong của khung nhắm, mi dưới trượt lên theo mí dưới (khung nhắm thì nhập vào đường mi, tránh trông như quầng thâm), tròng đen đứng yên và chỉ lộ giữa 2 mí, trái tim dời xuống đúng bằng quãng mí đã hạ và ẩn ở khung hé.

## Glitch toàn màn

`oled_apply_glitch()` chạy sau mỗi lần render ở `PHASE_MAIN`, chỉ trên màn trái: cứ `GLITCH_PERIOD_MS` (2500ms) lại burst `GLITCH_BURST_MS` (300ms). Mỗi frame trong burst:

- 4 band ngang dịch độc lập 0-6px trái/phải, tạo đường xé giữa các band
- ~1/8 frame nhân đôi band (frame jump)
- ~1/10 band bị dropout hoàn toàn — tạo tương phản để frame jump nổi rõ cả trên màn có 4 dòng text đều nhau
- ~1/4 frame phủ noise bar dọc

Tinh chỉnh cường độ: sửa `GLITCH_PERIOD_MS`, `GLITCH_BURST_MS`, `% 7`, `% 10` trong `oled_apply_glitch()`.

## Test host

`./tests/run.sh` biên dịch thẳng `oled_cyberdeck.c` bằng `gcc` với bộ stub QMK trong `tests/quantum.h`, rồi chạy assert trong `tests/test_line.c`. Không framework, không phụ thuộc phần cứng.

Chạy được vì `rules.mk` chỉ khai báo `SRC += oled_cyberdeck.c` nên QMK không đụng tới `tests/`.

**Giới hạn quan trọng:** stub định nghĩa `pgm_read_byte` thành phép dereference thường, nên bộ test **không phát hiện được việc quên `pgm_read_byte`**. Code đọc thẳng con trỏ PROGMEM sẽ pass trên host và trả về rác trên AVR. Phải tự soát bằng mắt khi thêm code đọc chuỗi.

Các assert đã được kiểm bằng mutation testing — tất cả đều làm test fail: xoá con trỏ decode, caps không đảo màu, ảnh thở không lấy bit từ page bên dưới, lấy sai page bên dưới, không bao giờ nhích ảnh.

Khi chạy mutation, nhắm bằng **nguyên khối code** chứ đừng nhắm một dòng lẻ: nhiều lời gọi `oled_write_line_plain(PSTR(""), n, false)` giống hệt nhau nằm ở `render_boot` và `render_left_main`, nên thay "lần xuất hiện đầu tiên" rất dễ trúng nhầm hàm và tưởng nhầm là assert không bắt được.

## Lưu ý

- KHÔNG tự `git commit` khi chưa được yêu cầu.
- Không dùng `wait_ms()` hay bất kỳ hàm chặn nào trong đường render, chỉ `timer_read32()` và so mốc. Chặn đường render sẽ làm trễ quét phím.
- Không sửa driver OLED trong `drivers/oled/`.
- Chuỗi hằng phải nằm trong PROGMEM và đọc bằng `pgm_read_byte()`.
- `LINE_COLS` là 21. Mọi dòng ghi ra OLED phải đúng 21 ký tự cộng `'\0'` ở `buf[21]`.
- Bớt flash: `SPACE_CADET_ENABLE = no`, `GRAVE_ESC_ENABLE = no` (rules.mk), `NO_ACTION_ONESHOT`, `LAYER_STATE_8BIT` (config.h). Keymap không dùng SC_*, QK_GESC, OSM/OSL và chỉ có 5 layer; thêm phím loại đó hoặc layer thứ 9 thì phải bỏ dòng tương ứng. Không tắt `MAGIC_ENABLE`: CG_TOGG và việc đổi Ctrl/GUI (Mac/Win) cần nó.
- `OLED_BRIGHTNESS 128` trong `config.h` (cả 2 màn, mặc định 255): đỡ ám màn ở màn phải.
- `OLED_TIMEOUT 0` + `SPLIT_ACTIVITY_ENABLE` trong `config.h`: QMK không tự bật/tắt màn, `oled_task_user_impl` tự lo. Màn trái sáng `LEFT_ON_MS` (10s) sau boot và sau mỗi lần đổi layer / Caps Lock / Mac-Win (`left_signature`), gõ phím thường không làm sáng. Màn phải dựa vào `last_input_activity_elapsed()` (SPLIT_ACTIVITY_ENABLE đồng bộ mốc gõ phím của cả hai nửa): ngừng gõ `RIGHT_SLEEP_MS` (30s) thì buồn ngủ rồi ngủ luôn theo `sleep_seq` (tính theo idle: sụp dần, nhắm, hé ra mở nửa lừ đừ, sụp lại, từ `SLEEP_CLOSE_MS` nhắm hẳn), gõ lại thì thức dậy, chọn theo `now % 3` lúc gõ (`wake_kind`): mở 2 mắt như nửa sau một lần chớp (từ `BLINK_OPEN_AT` của `blink_seq`), hoặc hé 1 mắt (trái hay phải màn) rồi mới mở cả 2 theo `peek_seq` (`PEEK_MS`). Khung trộn 2 mắt khác nhau ghi bằng `EYES(l, r)` (bit `EYES_MIXED`), khung nhỏ hơn 0x40 là cả 2 mắt cùng khung, `RIGHT_OFF_MS` (2 phút) thì tắt. Lúc màn tắt không được ghi buffer, vì driver tự bật màn mỗi khi buffer bị ghi; sáng lại thì `last_state = 0xFF` để vẽ lại cả chân dung.
- Hiệu ứng bật/tắt màn trái (`left_mode`: LEFT_ON / LEFT_FADE / LEFT_OFF / LEFT_WAKE). Tắt: `FADE_MS` (600ms) glitch nặng dần kiểu Cyberpunk 2077 (`die_frame`: band xé lệch tới ~22px, nửa số band xé đôi ngang thân chữ (nửa trên/dưới lệch khác nhau), kèm bóng ma, tối đa 3 khối hỏng đảo màu/nhiễu/xoá/chép, nháy cả màn, thỉnh thoảng khựng giữ frame 30..79ms), rồi cắt phụt bằng `oled_off()`. Bật (đang tắt mà đổi trạng thái): `WAKE_GLITCH_MS` (400ms) glitch nặng nhẹ dần (`die_frame`, ngược pha tắt, cũng có khựng), `WAKE_SHOW_MS` (150ms) hiện sạch, rồi `WAKE_JERK_MS` (100ms) cả màn lệch `JERK_DX`/`JERK_DY` (`apply_jerk`), rồi bình thường (glitch định kỳ như cũ, lần đầu sau `GLITCH_PERIOD_MS`). Đang tắt dở mà đổi trạng thái thì hiện lại ngay.
- Chuỗi `header` hiện dài đúng 19 ký tự, khớp với hằng `19` hardcode trong lời gọi `oled_write_line_type` ở `render_left_main`. Nếu bump version làm đổi độ dài (ví dụ `v1.10.0`), phải sửa hằng đó theo. Test `test_man_trai_header_va_caps` ghim nguyên chuỗi header nên nó sẽ bắt được, nhớ sửa cả test khi bump version.
- Không hàm ghi dòng nào có tiền tố `> `, nên `oled_write_line_plain(PSTR(""), n, false)` cho ra dòng trống thật sự.

## Cần kiểm khi nạp

1. Boot ~5s, các giai đoạn nối tiếp chứ không chồng nhau.
2. Thanh bar boot chạy đủ 21/21 rồi mới xoá màn.
3. Màn trái đổ ra 4 dòng lần lượt trong ~1.15s.
4. Màn phải hiện ngay chân dung, đúng chiều (không lộn ngược), không có boot hay glitch.
5. Ảnh nhích lên 1px rồi về chỗ cũ, chu kỳ ~3.6s, không nháy vạch đen ở mép dưới.
6. Mắt chớp nhanh (~0,15s) khoảng mỗi 4,7s, chân dung đúng chiều và nằm giữa màn.
7. Gõ liên tục không trễ phím.
8. Màn trái tắt 10s sau boot; gõ phím thường không làm sáng; đổi layer / Caps Lock / Mac-Win thì sáng 10s. Màn phải: ngừng gõ 30s thì nhắm mắt, 2 phút thì tắt, gõ phím ở nửa nào cũng làm mở mắt / sáng lại.
9. Màn trái lúc tắt: glitch nặng dần như bị hỏng (xé lệch, chữ bị xé đôi, khối hỏng, nháy, khựng) rồi tắt phụt. Lúc bật: glitch nặng nhẹ dần, hiện sạch, giật lệch 1 nhịp, rồi bình thường. Gõ trong lúc hiệu ứng chạy không trễ phím.
10. Cắm điện: màn phải glitch, hiện mắt nhắm, giật, rồi mở mắt chậm (hé, mở nửa, sụp lại, mở hẳn), chớp 2 cái, khoảng 4s rồi vào thở/chớp thường; lông mi trên và dưới đi theo mí (không đứng yên một chỗ), tóc mái phía trên mắt không bị mất khi nhắm.

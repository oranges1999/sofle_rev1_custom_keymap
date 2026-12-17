// SPDX-License-Identifier: GPL-2.0-or-later
#include "quantum.h"
#include "portrait.h"

#define LINE_COLS 21

static uint32_t prng_state = 0xC0FFEE42;

static uint32_t prng_next(void) {
    prng_state ^= prng_state << 13;
    prng_state ^= prng_state >> 17;
    prng_state ^= prng_state << 5;
    return prng_state;
}

static char glitch_char(void) {
    static const char charset[] PROGMEM = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789+#@!";
    return pgm_read_byte(&charset[prng_next() % (sizeof(charset) - 1)]);
}

static uint8_t vstrlen(const char *text) {
    uint8_t n = 0;
    while (pgm_read_byte(&text[n]) != '\0') n++;
    return n;
}

static void oled_write_line_final(uint8_t line, char *buf, bool invert) {
    oled_set_cursor(0, line);
    oled_write(buf, invert);
}

// Ghi đầy đủ 1 dòng 21 ký tự (không gọi oled_clear mỗi frame để giảm tải I2C).
// Không có tiền tố '> ' (màn phải cũ từng dùng tiền tố này cho dòng lệnh).
// Truyền PSTR("") để ghi một dòng trống thật sự.
static void oled_write_line_plain(const char *text, uint8_t line, bool invert) {
    char buf[LINE_COLS + 1];
    uint8_t len = vstrlen(text);
    for (uint8_t i = 0; i < LINE_COLS; i++) {
        buf[i] = (i < len) ? pgm_read_byte(&text[i]) : ' ';
    }
    buf[LINE_COLS] = '\0';
    oled_write_line_final(line, buf, invert);
}

// Quy tắc decode dùng chung: idx < reveal là ký tự thật, idx == reveal là ký
// tự rác đang giải mã (đóng vai trò con trỏ), còn lại (kể cả vượt quá len) để trống.
static char decode_char(const char *text, uint8_t idx, uint8_t len, uint8_t reveal) {
    if (idx >= len) return ' ';
    if (idx < reveal) return pgm_read_byte(&text[idx]);
    if (idx == reveal) return glitch_char();
    return ' ';
}

// Decode từng ký tự: xem decode_char(). Ký tự rác ở vị trí reveal đóng vai trò con trỏ.
// Không có tiền tố '> '.
static void oled_write_line_type(const char *text, uint8_t line, uint8_t reveal, bool invert) {
    char    buf[LINE_COLS + 1];
    uint8_t len = vstrlen(text);
    for (uint8_t i = 0; i < LINE_COLS; i++) {
        buf[i] = decode_char(text, i, len, reveal);
    }
    buf[LINE_COLS] = '\0';
    oled_write_line_final(line, buf, invert);
}

// Info line: "LABEL:" pad tới INFO_LABEL_W, rồi value (glitch reveal). Các dòng LAYER/CAPSLOCK/MODE đồng đều.
#define INFO_LABEL_W 10

static void oled_write_info_line(uint8_t line, const char *label, const char *value, uint8_t reveal, bool invert) {
    char buf[LINE_COLS + 1];
    uint8_t i = 0;
    for (; i < INFO_LABEL_W; i++) {
        char c = pgm_read_byte(&label[i]);
        if (c == '\0') break;
        buf[i] = c;
    }
    for (; i < INFO_LABEL_W; i++) {
        buf[i] = ' ';
    }
    uint8_t vlen = vstrlen(value);
    for (; i < LINE_COLS; i++) {
        uint8_t k = i - INFO_LABEL_W;
        buf[i]    = decode_char(value, k, vlen, reveal);
    }
    buf[LINE_COLS] = '\0';
    oled_write_line_final(line, buf, invert);
}

// Thanh progress 21 ký tự, không có tiền tố "> ".
static void oled_write_bar_line(uint8_t line, uint8_t fill) {
    char buf[LINE_COLS + 1];
    for (uint8_t i = 0; i < LINE_COLS; i++) {
        buf[i] = (i < fill) ? '#' : '-';
    }
    buf[LINE_COLS] = '\0';
    oled_write_line_final(line, buf, false);
}

oled_rotation_t oled_init_user(oled_rotation_t rotation) {
    if (is_keyboard_master()) {
        return OLED_ROTATION_0;
    }
    return OLED_ROTATION_180;
}

enum cyber_phase { PHASE_BOOT, PHASE_MAIN };

static enum cyber_phase phase = PHASE_BOOT;

static uint32_t boot_start = 0;
static uint32_t main_start = 0;

#define BOOT_T1_MS    900  // xong "CYBERDECK"
#define BOOT_T2_MS   2000  // xong "INITIATING"
#define BOOT_T3_MS   3500  // thanh progress đầy
#define BOOT_T4_MS   3600  // hết khoảng xoá màn
#define BOOT_TOTAL_MS 5000 // hết nhấp nháy SYSTEM ONLINE, vào màn chính
#define BOOT_BLINK_MS 350  // nửa chu kỳ nhấp nháy SYSTEM ONLINE

static void render_boot(uint32_t now) {
    uint32_t t = now - boot_start;

    if (t < BOOT_T3_MS) {
        // Giai đoạn gõ chữ rồi chạy thanh progress.
        oled_write_line_type(PSTR("CYBERDECK"), 0, (uint8_t)(t / 100), false);

        if (t >= BOOT_T1_MS) {
            oled_write_line_type(PSTR("INITIATING"), 1, (uint8_t)((t - BOOT_T1_MS) / 110), false);
        } else {
            oled_write_line_plain(PSTR(""), 1, false);
        }

        if (t >= BOOT_T2_MS) {
            uint32_t bt = t - BOOT_T2_MS;
            // Chia làm tròn lên: bt chỉ tới 1499 nên chia thường sẽ chốt ở 20,
            // thanh bar không bao giờ đầy trước lúc xoá màn.
            uint16_t span = BOOT_T3_MS - BOOT_T2_MS;
            uint8_t  fill = (uint8_t)((bt * LINE_COLS + span - 1) / span);
            oled_write_bar_line(2, fill);
        } else {
            oled_write_line_plain(PSTR(""), 2, false);
        }

        oled_write_line_plain(PSTR(""), 3, false);
        return;
    }

    // Xoá màn rồi nhấp nháy SYSTEM ONLINE bằng cách đảo invert.
    oled_write_line_plain(PSTR(""), 0, false);
    oled_write_line_plain(PSTR(""), 2, false);
    oled_write_line_plain(PSTR(""), 3, false);

    if (t < BOOT_T4_MS) {
        oled_write_line_plain(PSTR(""), 1, false);
    } else {
        bool inv = (((t - BOOT_T4_MS) / BOOT_BLINK_MS) & 1) == 0;
        oled_write_line_type(PSTR("SYSTEM ONLINE"), 1, 13, inv);
    }
}

#define MAIN_L0_MS  400  // xong dòng 0 (header)
#define MAIN_L1_MS  650  // xong dòng 1 (LAYER)
#define MAIN_L2_MS  900  // xong dòng 2 (CAPSLOCK)
#define MAIN_L3_MS 1150  // xong dòng 3 (MODE)

#define REVEAL_HIDDEN 0xFF
#define REVEAL_DONE   LINE_COLS

// Reveal của một dòng info. Trong cửa sổ load đầu tiên thì chạy theo tm; qua
// cửa sổ đó thì chạy theo animation khi giá trị đổi; ngoài ra hiện đầy.
// Trả REVEAL_HIDDEN nghĩa là dòng chưa tới lượt, phải để trống.
static uint8_t info_reveal(uint32_t tm, uint16_t from, uint16_t to, uint32_t since_change) {
    if (tm < from) return REVEAL_HIDDEN;
    if (tm < to) return (uint8_t)((tm - from) * 8 / (to - from));
    if (since_change < 300) return (uint8_t)(since_change / 40);
    return REVEAL_DONE;
}

static void render_left_main(uint32_t now) {
    static const char layer_names[][8] PROGMEM = {"QWERTY", "COLEMAK", "LOWER", "RAISE", "ADJUST"};
    static const char header[] PROGMEM         = "CYBERDECK // v1.2.1";

    uint32_t tm = now - main_start;

    // Dòng 0: header, decode trong cửa sổ load đầu tiên.
    if (tm < MAIN_L0_MS) {
        oled_write_line_type(header, 0, (uint8_t)(tm * 19 / MAIN_L0_MS), false);
    } else {
        oled_write_line_plain(header, 0, false);
    }

    uint8_t layer = get_highest_layer(layer_state);
    if (layer > 4) layer = 4;
    static uint8_t  last_layer = 0xFF;
    static uint32_t layer_anim = 0;
    if (layer != last_layer) {
        last_layer = layer;
        layer_anim = now;
    }

    bool            caps      = host_keyboard_led_state().caps_lock;
    static bool     last_caps = false;
    static uint32_t caps_anim = 0;
    if (caps != last_caps) {
        last_caps = caps;
        caps_anim = now;
    }

    bool            mac       = keymap_config.swap_lctl_lgui;
    static bool     last_mac  = false;
    static uint32_t mode_anim = 0;
    if (mac != last_mac) {
        last_mac  = mac;
        mode_anim = now;
    }

    uint8_t r1 = info_reveal(tm, MAIN_L0_MS, MAIN_L1_MS, now - layer_anim);
    if (r1 == REVEAL_HIDDEN) {
        oled_write_line_plain(PSTR(""), 1, false);
    } else {
        oled_write_info_line(1, PSTR("LAYER:"), layer_names[layer], r1, false);
    }

    uint8_t r2 = info_reveal(tm, MAIN_L1_MS, MAIN_L2_MS, now - caps_anim);
    if (r2 == REVEAL_HIDDEN) {
        oled_write_line_plain(PSTR(""), 2, false);
    } else {
        // Caps lock bật thì đảo màu cả dòng cho dễ liếc thấy.
        oled_write_info_line(2, PSTR("CAPSLOCK:"), caps ? PSTR("ON") : PSTR("OFF"), r2, caps);
    }

    uint8_t r3 = info_reveal(tm, MAIN_L2_MS, MAIN_L3_MS, now - mode_anim);
    if (r3 == REVEAL_HIDDEN) {
        oled_write_line_plain(PSTR(""), 3, false);
    } else {
        oled_write_info_line(3, PSTR("MODE:"), mac ? PSTR("MAC") : PSTR("WIN"), r3, false);
    }
}

// ---- Màn phải: chân dung + hiệu ứng thở ----
// Cả ảnh nhích lên 1px khi hít vào rồi về chỗ cũ khi thở ra. Ảnh phủ kín màn nên
// khi nhích lên, hàng dưới cùng giữ nguyên thay vì để trống một vạch đen.
#define BREATH_PERIOD_MS 3600
#define BREATH_IN_MS     1500 // thời gian ảnh ở vị trí nhích lên trong mỗi chu kỳ
// Chu kỳ chớp không chia hết cho chu kỳ thở, nên lúc chớp rơi vào pha thở khác nhau mỗi lần.
#define BLINK_PERIOD_MS 4700
#define BLINK_MS        300 // thời gian một lần chớp, từ lúc bắt đầu sụp mí tới lúc mở hẳn
#define BLINK_AGAIN_MS  400 // chớp 2 lần: lần sau bắt đầu chừng này sau lần đầu
// Nhịp chớp thứ n chớp 2 lần nếu bit (n % 8) bật: 3/8 số lần, không đều nhau cho đỡ máy móc.
#define BLINK_TWICE_MASK 0x25
// Ngừng gõ (phím hoặc encoder ở nửa nào cũng tính) RIGHT_SLEEP_MS thì buồn ngủ rồi ngủ,
// RIGHT_OFF_MS thì tắt màn phải.
#define RIGHT_SLEEP_MS 30000
#define RIGHT_OFF_MS   120000

#define EYE_CLOSED 0          // khung nhắm hẳn trong eye_frames
#define EYE_OPEN   EYE_FRAMES // mắt mở: nguyên portrait
// Khung f nhỏ hơn 0x40: cả 2 mắt cùng khung f. EYES(l, r): mắt bên trái màn khung l, mắt
// bên phải màn khung r (mỗi bên 3 bit).
#define EYES_MIXED 0x40
#define EYES(l, r) (EYES_MIXED | (l) | ((r) << 3))
#define SWAP_EYES(f) EYES(((f) >> 3) & 7, (f) & 7) // đổi khung 2 mắt cho nhau (f phải là khung trộn)

// Byte thứ i của khung mắt f: trong vùng 2 mắt lấy từ eye_frames, ngoài vùng lấy portrait.
static uint8_t frame_byte(uint8_t f, uint16_t i) {
    uint8_t x = i % 128;
    for (uint8_t e = 0; e < 2; e++) {
        uint8_t fe = (f & EYES_MIXED) ? (e ? (f >> 3) & 7 : f & 7) : f;
        if (fe < EYE_FRAMES && x >= EYE_X0[e] && x < EYE_X0[e] + EYE_W) return pgm_read_byte(&eye_frames[fe][e][i / 128][x - EYE_X0[e]]);
    }
    return pgm_read_byte(&portrait[i]);
}

static uint8_t portrait_byte(uint8_t f, uint16_t i, uint8_t lift) {
    uint8_t b = frame_byte(f, i);
    if (!lift) return b;
    // Bit 0 là hàng trên cùng của page, nên nhích ảnh lên = dịch phải 1 bit,
    // bit 7 lấy từ hàng đầu của page bên dưới (page cuối thì giữ hàng của chính nó).
    uint8_t below = (i < 384) ? (frame_byte(f, i + 128) & 1) : (b >> 7);
    return (b >> 1) | (below << 7);
}

// Bảng (mốc kết thúc ms, khung) theo thứ tự thời gian: khung giữ tới mốc kết thúc của nó,
// quá mốc cuối là mắt mở.
static uint8_t seq_frame(const uint16_t (*seq)[2], uint8_t n, uint32_t t) {
    for (uint8_t k = 0; k < n; k++) {
        if (t < seq[k][0]) return seq[k][1];
    }
    return EYE_OPEN;
}

// Một lần chớp: sụp nhanh (mở nửa, nhắm), mở chậm hơn (hé, mở nửa, gần mở). Mỗi khung
// ít nhất 50ms vì QMK chỉ gọi oled_task_user mỗi OLED_UPDATE_INTERVAL (50ms trên bàn split).
#define BLINK_OPEN_AT 150 // trong blink_seq: hết khung nhắm, bắt đầu mở
static const uint16_t blink_seq[][2] = {{50, 2}, {BLINK_OPEN_AT, EYE_CLOSED}, {200, 1}, {250, 2}, {BLINK_MS, 3}};
#define BLINK_STEPS (sizeof(blink_seq) / sizeof(blink_seq[0]))

// Buồn ngủ rồi ngủ luôn (tính từ lúc ngừng gõ đủ RIGHT_SLEEP_MS): mí sụp dần tới nhắm, nhắm
// một lúc, hé ra mở nửa lừ đừ, rồi sụp lại; từ SLEEP_CLOSE_MS nhắm hẳn.
#define SLEEP_CLOSE_MS 3300
static const uint16_t sleep_seq[][2] = {
    {250, 3}, {550, 2}, {900, 1}, {1900, EYE_CLOSED}, {2200, 1}, {2900, 2}, {SLEEP_CLOSE_MS, 1},
};

// Thức dậy kiểu hé 1 mắt (mắt bên trái màn; bên phải thì đảo 2 mắt): hé nhìn một lúc
// rồi mở cả 2, mắt kia chậm hơn một khung. Tính từ lúc thức dậy.
#define PEEK_MS 650
static const uint16_t peek_seq[][2] = {
    {500, EYES(1, EYE_CLOSED)}, {550, EYES(2, 1)}, {600, EYES(3, 2)}, {PEEK_MS, EYES(EYE_OPEN, 3)},
};

// Thỉnh thoảng nháy mắt thay cho một lần chớp: nhịp chớp thứ n với n % WINK_EVERY ==
// WINK_AT (khoảng 2,5 phút một lần), bên nháy đổi mỗi lần; mắt kia hơi nheo.
#define WINK_EVERY 32
#define WINK_AT    13
static const uint16_t wink_seq[][2] = {
    {50, EYES(3, 2)}, {350, EYES(3, EYE_CLOSED)}, {400, EYES(3, 1)}, {450, EYES(EYE_OPEN, 2)}, {500, EYES(EYE_OPEN, 3)},
};

static uint8_t  last_state   = 0xFF;  // 0xFF = buộc vẽ lại cả ảnh ở lần gọi tới
static bool     right_asleep = false; // đang ngủ, để biết lúc gõ lại thì thức dậy
static uint32_t woke_at      = 0;     // lúc thức dậy
static uint8_t  wake_kind    = 0;     // 0: mở 2 mắt, 1: hé mắt trái màn trước, 2: hé mắt phải màn trước

static void render_right_portrait(uint32_t now, uint32_t idle) {
    uint8_t lift = (now % BREATH_PERIOD_MS) < BREATH_IN_MS;
    uint8_t f;
    if (idle >= RIGHT_SLEEP_MS) { // ngủ: vẫn thở
        right_asleep = true;
        uint32_t t   = idle - RIGHT_SLEEP_MS;
        f            = t < SLEEP_CLOSE_MS ? seq_frame(sleep_seq, sizeof(sleep_seq) / sizeof(sleep_seq[0]), t) : EYE_CLOSED;
    } else {
        if (right_asleep) {
            right_asleep = false;
            woke_at      = now;
            wake_kind    = now % 3; // lúc gõ phím do người quyết, coi như ngẫu nhiên
        }
        uint32_t n = now / BLINK_PERIOD_MS, w = now - woke_at, t = now % BLINK_PERIOD_MS;
        if (((BLINK_TWICE_MASK >> (n % 8)) & 1) && t >= BLINK_AGAIN_MS) t -= BLINK_AGAIN_MS;
        if (w < BLINK_MS - BLINK_OPEN_AT) t = BLINK_OPEN_AT + w; // vừa thức: mở mắt như nửa sau một lần chớp (kiểu hé 1 mắt thì bị peek_seq đè)
        f = seq_frame(blink_seq, BLINK_STEPS, t);
        if (n % WINK_EVERY == WINK_AT && w >= PEEK_MS) { // vừa thức thì để hoạt ảnh thức dậy chạy hết
            f = seq_frame(wink_seq, sizeof(wink_seq) / sizeof(wink_seq[0]), now % BLINK_PERIOD_MS);
            if (((n / WINK_EVERY) & 1) && (f & EYES_MIXED)) f = SWAP_EYES(f);
        }
        if (wake_kind && w < PEEK_MS) {
            f = seq_frame(peek_seq, sizeof(peek_seq) / sizeof(peek_seq[0]), w);
            if (wake_kind == 2) f = SWAP_EYES(f);
        }
    }
    uint8_t state = lift | (f << 1);
    if (state == last_state) return; // chỉ ghi lại buffer khi đổi pha thở hoặc đổi khung mắt
    last_state = state;
    for (uint16_t i = 0; i < sizeof(portrait); i++) {
        oled_write_raw_byte(portrait_byte(f, i, lift), i);
    }
}

// ---- Full-screen glitch + tearing (định kỳ) ----
static uint32_t next_glitch = 0;
static uint32_t glitch_end  = 0;

#define GLITCH_PERIOD_MS 2500
#define GLITCH_BURST_MS  300

static void oled_apply_glitch(void) {
    uint32_t now = timer_read32();
    if (now >= next_glitch) {
        glitch_end = now + GLITCH_BURST_MS;
        next_glitch = now + GLITCH_PERIOD_MS;
    }
    if (now >= glitch_end) return;

    uint8_t shift[4];
    for (uint8_t p = 0; p < 4; p++) {
        shift[p] = prng_next() % 7; // 0..6 px
    }

    bool jump      = ((prng_next() & 7) == 0); // ~1/8 frame: nhân đôi band
    int8_t jump_off = (prng_next() & 1) ? 1 : -1; // +1 hoặc -1 band

    for (uint8_t p = 0; p < 4; p++) {
        uint8_t band[128];
        oled_buffer_reader_t r = oled_read_raw(p * 128);

        uint8_t n    = shift[p];
        bool    left = (n > 0) && (prng_next() & 1);
        for (uint8_t i = 0; i < 128; i++) {
            if (left) {
                band[i] = (i + n < 128) ? r.current_element[i + n] : 0;
            } else {
                band[i] = (i >= n) ? r.current_element[i - n] : 0;
            }
        }

        if (jump) {
            uint8_t src = (p + jump_off + 4) % 4;
            oled_buffer_reader_t s = oled_read_raw(src * 128);
            uint8_t sn = shift[src];
            for (uint8_t i = 0; i < 128; i++) {
                band[i] = (i >= sn) ? s.current_element[i - sn] : 0;
            }
        }

        // ~1/10 band: dropout cả band. Tạo tương phản band trống/band đầy nên
        // frame jump và noise bar nổi rõ cả trên màn có 4 dòng text đều nhau.
        if ((prng_next() % 10) == 0) {
            for (uint8_t i = 0; i < 128; i++) band[i] = 0;
        }

        if ((prng_next() & 3) == 0) { // ~1/4 frame: noise bar
            uint8_t start = prng_next() % 100;
            uint8_t width = 2 + (prng_next() % 8);
            for (uint8_t i = 0; i < width && (start + i) < 128; i++) {
                band[start + i] = prng_next();
            }
        }

        oled_set_cursor(0, p);
        oled_write_raw((const char *)band, 128);
    }
}

#define LEFT_ON_MS 10000 // màn trái sáng bao lâu sau mỗi lần đổi trạng thái
#define FADE_MS       600 // hết giờ: cả màn glitch nặng dần như bị hỏng rồi cắt phụt
#define WAKE_GLITCH_MS 400 // đang tắt mà đổi trạng thái: glitch nặng nhẹ dần...
#define WAKE_SHOW_MS   150 // ...hiện sạch một chút...
#define WAKE_JERK_MS   100 // ...rồi cả màn giật lệch 1 nhịp, sau đó hiện bình thường
#define JERK_DX       6   // px lệch ngang lúc giật
#define JERK_DY       3   // px lệch dọc lúc giật (< 8)

enum left_mode { LEFT_ON, LEFT_FADE, LEFT_OFF, LEFT_WAKE };

static uint8_t  left_sig  = 0;
static uint32_t left_wake = 0; // mốc đổi trạng thái gần nhất
static uint8_t  left_mode = LEFT_ON;
static uint32_t left_t0   = 0; // mốc bắt đầu LEFT_FADE / LEFT_WAKE

// Một frame glitch nặng (pha tắt và pha bật), k = độ nặng 0..255:
// - cả 4 band xé lệch ngang, biên độ tăng theo k; khoảng nửa số band bị xé đôi giữa
//   chừng dòng chữ (nửa trên và nửa dưới lệch khác nhau), kèm bóng ma (OR với chính
//   band lệch vài px, thay cho tách màu RGB trên màn 1 màu);
// - các khối bị hỏng: đảo màu / nhiễu / xoá / chép từ band khác, số khối tăng theo k;
// - nháy cả màn: đảo màu hoặc tối đen 1 frame, càng về cuối càng hay.
__attribute__((noinline)) static void die_frame(uint8_t k) {
    const uint8_t *buf = oled_read_raw(0).current_element;
    for (uint8_t p = 0; p < 4; p++) {
        uint8_t band[128];
        // Độ lệch có dấu cho nửa trên / nửa dưới của band, tới ~±22 px.
        int8_t  up    = (int8_t)(prng_next() % (2 + k / 12)) * ((prng_next() & 1) ? 1 : -1);
        int8_t  down  = (prng_next() & 1) ? (int8_t)(prng_next() % (2 + k / 12)) * ((prng_next() & 1) ? 1 : -1) : up;
        uint8_t mask  = (1 << (2 + prng_next() % 5)) - 1; // xé ở hàng 2..6 của band (bit 0 ở trên)
        bool    ghost = (prng_next() & 0xFF) < k / 2;
        for (uint8_t x = 0; x < 128; x++) {
            int16_t su = x - up, sd = x - down;
            uint8_t vu = (su >= 0 && su < 128) ? buf[p * 128 + su] : 0;
            uint8_t vd = (sd >= 0 && sd < 128) ? buf[p * 128 + sd] : 0;
            band[x]    = (vu & mask) | (vd & ~mask);
        }
        if (ghost) {
            for (uint8_t x = 127; x >= 3; x--) band[x] |= band[x - 3];
        }
        for (uint8_t x = 0; x < 128; x++) oled_write_raw_byte(band[x], p * 128 + x);
    }

    for (uint8_t b = 0; b < k / 64; b++) { // tới 3 khối
        uint8_t p = prng_next() & 3, x0 = prng_next() % 120, w = 6 + prng_next() % 28, mode = prng_next() & 3;
        uint8_t src = prng_next() & 3, sx = prng_next() % 100;
        for (uint8_t x = x0; x < x0 + w && x < 128; x++) {
            uint16_t i = p * 128 + x;
            uint8_t  v = buf[i];
            if (mode == 0) v = ~v;
            if (mode == 1) v = prng_next();
            if (mode == 2) v = 0;
            if (mode == 3) v = buf[src * 128 + (sx + x - x0) % 128];
            oled_write_raw_byte(v, i);
        }
    }

    if ((prng_next() & 0xFF) < k / 5) { // cuối pha: ~1/5 số frame bị nháy
        bool inv = prng_next() & 1;
        for (uint16_t i = 0; i < 512; i++) oled_write_raw_byte(inv ? ~buf[i] : 0, i);
    }
}

// Cả màn lệch sang phải JERK_DX px và xuống JERK_DY px. Đi từ page dưới lên để page
// phía trên chưa bị ghi đè khi lấy các hàng tràn xuống.
static void apply_jerk(void) {
    const uint8_t *buf = oled_read_raw(0).current_element;
    for (int8_t p = 3; p >= 0; p--) {
        uint8_t band[128];
        for (uint8_t x = 0; x < 128; x++) {
            if (x < JERK_DX) {
                band[x] = 0;
                continue;
            }
            uint8_t sx    = x - JERK_DX;
            uint8_t above = p > 0 ? buf[(p - 1) * 128 + sx] : 0;
            band[x]       = (buf[p * 128 + sx] << JERK_DY) | (above >> (8 - JERK_DY));
        }
        for (uint8_t x = 0; x < 128; x++) {
            oled_write_raw_byte(band[x], p * 128 + x);
        }
    }
}

// Gói các giá trị màn trái hiển thị vào 1 byte để phát hiện thay đổi. Layer < 64.
static uint8_t left_signature(void) {
    return get_highest_layer(layer_state) | (host_keyboard_led_state().caps_lock << 6) | (keymap_config.swap_lctl_lgui << 7);
}

// ---- Màn phải: hoạt ảnh lúc cắm điện ----
// Glitch nặng nhẹ dần trên khung nhắm mắt, hiện sạch, giật 1 nhịp, nằm im một lúc, rồi
// mở mắt chậm kiểu ngái ngủ (hé, mở nửa, sụp lại, mở hẳn), chớp 2 cái, vào chế độ thường.
// Mỗi bước là một khung vẽ sẵn trong eye_frames, không dựng hình lúc chạy.
#define RB_GLITCH_END 400
#define RB_SHOW_END   550
#define RB_JERK_END   650
#define RB_TOTAL_MS   4000

static uint32_t rb_start = 0;
static bool     rb_done  = false;

#define RB_BLINK_AT    3300 // từ đây chớp 2 cái giống hệt nhịp chớp thường, cái sau kết thúc đúng RB_TOTAL_MS

// Mở mắt ngái ngủ: (mốc kết thúc ms, khung), xem seq_frame.
static const uint16_t rb_seq[][2] = {
    {1100, EYE_CLOSED}, {1400, 1}, {1900, 2}, {2200, 1}, {2450, 2}, {2700, 3},
};

static uint8_t rb_frame(uint32_t t) {
    if (t < RB_BLINK_AT) return seq_frame(rb_seq, sizeof(rb_seq) / sizeof(rb_seq[0]), t);
    return seq_frame(blink_seq, BLINK_STEPS, (t - RB_BLINK_AT) % BLINK_AGAIN_MS);
}

static void render_right_boot(uint32_t t) {
    uint8_t f = rb_frame(t);
    for (uint16_t i = 0; i < 512; i++) oled_write_raw_byte(frame_byte(f, i), i);
    if (t < RB_GLITCH_END) {
        die_frame((uint8_t)(255 - t * 191 / RB_GLITCH_END));
    } else if (t >= RB_SHOW_END && t < RB_JERK_END) {
        apply_jerk();
    }
}

// ---- Màn phải: thỉnh thoảng vắng mặt ----
// Đang thức, cứ 15-30 phút (ngẫu nhiên) nhân vật glitch biến mất, để lại bong bóng chat nói
// đi đâu; vắng 2-5 phút tuỳ việc, rồi quay lại kiểu thức dậy (wake_kind).
#define AWAY_GAP_MS    900000UL // 15 phút, cộng thêm ngẫu nhiên tới 15 phút nữa
#define AWAY_AFTER_MS  60000     // chỉ đi khi đã thức ít nhất chừng này, không bỏ đi ngay lúc bạn vừa quay lại
#define AWAY_GLITCH_MS 400
#define AWAY_DRAWN     0xFE // last_state: bong bóng đã vẽ
// Mỗi việc 2 dòng, đã thêm dấu cách để căn giữa trong 19 ô (cột 1..19). Font không có dấu
// tiếng Việt; \x03 là trái tim trong glcdfont.
static const char away_text[3][2][20] PROGMEM = {
    {" brb, coffee run!", "  don't miss me \x03"},
    {"  stretchy time!", "  back soon (^o^)"},
    {" so sleepy... zzz", " nap time, shh! \x03"},
};
static const uint32_t away_ms[3] = {180000, 120000, 300000}; // vắng bao lâu, theo việc: 3, 2, 5 phút (không ghi ra màn)
// Trang cuối (hàng 24-31) của các cột 10..19: viền dưới (hàng 26) hở chỗ cột 14..18 và đuôi
// bong bóng (2 cạnh liền nét) chỉ xuống góc dưới trái, mũi ở (11, 30).
static const uint8_t away_tail[10] PROGMEM = {0x04, 0x64, 0x54, 0x2C, 0x20, 0x10, 0x10, 0x08, 0x08, 0x04};
static uint32_t      away_at = 0; // chưa vắng: mốc hẹn đi (0 = chưa hẹn); đang vắng: lúc đi
static bool          away_on = false;
static uint8_t       away_i  = 0;

// true nếu màn đang dành cho cảnh vắng mặt (đã vẽ xong), false thì vẽ chân dung như thường.
static bool render_right_away(uint32_t now, uint32_t idle) {
    if (!away_on) {
        if (!away_at) {
            // Hẹn lúc bạn gõ phím: mốc đó do người quyết, trộn lên thành 0..15 phút ngẫu nhiên.
            if (idle < 100) away_at = now + AWAY_GAP_MS + (now * 2654435761UL) % AWAY_GAP_MS;
            return false;
        }
        if (now < away_at || idle >= RIGHT_SLEEP_MS || right_asleep || now - woke_at < AWAY_AFTER_MS) return false; // vừa gõ đánh thức thì thức dậy trước đã
        away_on = true;
        away_at = now;
        away_i  = now % 3;
    }
    uint32_t t = now - away_at;
    if (t >= away_ms[away_i]) { // quay lại: thức dậy như lúc gõ sau khi ngủ, hẹn lần sau ở lần gõ tới
        away_on      = false;
        away_at      = 0;
        right_asleep = true;
        last_state   = 0xFF;
        return false;
    }
    if (t < AWAY_GLITCH_MS) { // biến mất: glitch nặng dần trên chân dung
        for (uint16_t i = 0; i < 512; i++) oled_write_raw_byte(pgm_read_byte(&portrait[i]), i);
        die_frame(64 + t * 191 / AWAY_GLITCH_MS);
        last_state = 0xFF;
        return true;
    }
    if (last_state != AWAY_DRAWN) { // bong bóng: viền hàng 4 và 26, cạnh cột 4 và 123, bo góc
        last_state = AWAY_DRAWN;
        oled_clear();
        for (uint8_t x = 4; x < 124; x++) {
            bool edge = x == 4 || x == 123;
            oled_write_raw_byte(edge ? 0xE0 : 0x10, x);
            if (edge) {
                oled_write_raw_byte(0xFF, 128 + x);
                oled_write_raw_byte(0xFF, 256 + x);
            }
            oled_write_raw_byte(edge ? 0x03 : (x >= 10 && x < 20) ? pgm_read_byte(&away_tail[x - 10]) : 0x04, 384 + x);
        }
        for (uint8_t l = 0; l < 2; l++) {
            oled_set_cursor(1, 1 + l);
            oled_write_P(away_text[away_i][l], false);
        }
    }
    return true;
}

static void oled_task_user_impl(void) {
    uint32_t now = timer_read32();

    // Bật/tắt màn do code này tự lo (OLED_TIMEOUT 0). Lúc màn tắt thì không ghi buffer,
    // vì driver tự bật lại màn mỗi khi buffer bị ghi.

    // Màn phải chỉ hiện chân dung: không boot, không glitch.
    if (!is_keyboard_master()) {
        // SPLIT_ACTIVITY_ENABLE đồng bộ mốc gõ phím từ master, nên tính cả phím nửa trái.
        uint32_t idle = last_input_activity_elapsed();
        if (idle >= RIGHT_OFF_MS) {
            oled_off();
            last_state = 0xFF; // sáng lại thì vẽ lại cả ảnh
            return;
        }
        oled_on();
        if (!rb_done) {
            if (rb_start == 0) rb_start = now ? now : 1;
            if (now - rb_start < RB_TOTAL_MS) {
                render_right_boot(now - rb_start);
                return;
            }
            rb_done    = true;
            last_state = 0xFF; // hết hoạt ảnh: vẽ lại cả chân dung
        }
        if (!render_right_away(now, idle)) render_right_portrait(now, idle);
        return;
    }

    if (phase == PHASE_BOOT) {
        if (boot_start == 0) boot_start = now;
        if (now - boot_start >= BOOT_TOTAL_MS) {
            phase      = PHASE_MAIN;
            main_start = now;
            left_sig   = left_signature();
            left_wake  = now; // boot xong vẫn sáng thêm LEFT_ON_MS
            left_mode  = LEFT_ON;
            oled_clear();
        } else {
            render_boot(now);
        }
        return;
    }

    // Màn trái chỉ sáng khi đổi layer, Caps Lock hoặc Mac/Win; gõ phím thường không tính.
    uint8_t sig = left_signature();
    if (sig != left_sig) {
        left_sig  = sig;
        left_wake = now;
        if (left_mode == LEFT_OFF) {
            left_mode = LEFT_WAKE;
            left_t0   = now;
            oled_on();
        } else if (left_mode == LEFT_FADE) {
            left_mode = LEFT_ON; // đang tan mà đổi trạng thái: hiện lại ngay
        }
    }
    if (left_mode == LEFT_WAKE && now - left_t0 >= WAKE_GLITCH_MS + WAKE_SHOW_MS + WAKE_JERK_MS) {
        left_mode   = LEFT_ON;
        next_glitch = now + GLITCH_PERIOD_MS; // lúc tắt mốc glitch đã trôi qua: đừng glitch ngay sau cú giật
    }
    if (left_mode == LEFT_ON && now - left_wake >= LEFT_ON_MS) {
        left_mode = LEFT_FADE;
        left_t0   = now;
    }
    if (left_mode == LEFT_FADE && now - left_t0 >= FADE_MS) {
        left_mode = LEFT_OFF;
        oled_off();
    }
    if (left_mode == LEFT_OFF) return;

    uint32_t t = now - left_t0;
    // Lúc glitch nặng (tắt, hoặc đầu pha bật) có lúc khựng: giữ nguyên frame hỏng trước
    // đó 30..79ms rồi mới nhảy tiếp.
    static uint32_t freeze_until = 0;
    if (left_mode == LEFT_FADE || (left_mode == LEFT_WAKE && t < WAKE_GLITCH_MS)) {
        if (now < freeze_until) return;
        if ((prng_next() & 7) == 0) freeze_until = now + 30 + prng_next() % 50;
    }

    oled_clear();
    render_left_main(now);
    if (left_mode == LEFT_ON) {
        oled_apply_glitch();
    } else if (left_mode == LEFT_FADE) {
        die_frame((uint8_t)(64 + t * 191 / FADE_MS)); // vào pha đã nặng sẵn, nặng tới cuối
    } else if (t < WAKE_GLITCH_MS) {
        die_frame((uint8_t)(255 - t * 191 / WAKE_GLITCH_MS)); // ngược pha tắt: nặng rồi nhẹ dần
    } else if (t >= WAKE_GLITCH_MS + WAKE_SHOW_MS) {
        apply_jerk();
    }
}

bool oled_task_user(void) {
    oled_task_user_impl();
    return false; // ngăn board-level oled_task_kb (sofle.c) vẽ text/QMK logo mặc định
}

// Test host cho logic dựng buffer của oled_cyberdeck.c.
// Chạy bằng tests/run.sh.
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "../oled_cyberdeck.c"

// So dòng đã ghi ra màn với chuỗi mong đợi. Chuỗi mong đợi được tự đệm khoảng
// trắng cho đủ 21 cột, khỏi phải đếm dấu cách bằng mắt.
static void expect_line(uint8_t line, const char *want) {
    char padded[22];
    assert(strlen(want) <= 21);
    memset(padded, ' ', 21);
    padded[21] = '\0';
    memcpy(padded, want, strlen(want));
    if (strcmp(stub_screen[line], padded) != 0) {
        printf("dòng %u sai\n  muốn : \"%s\"\n  nhận : \"%s\"\n", line, padded, stub_screen[line]);
        assert(0);
    }
}

static void test_type_reveal_zero(void) {
    oled_write_line_type(PSTR("ABC"), 0, 0, false);
    assert(stub_screen[0][0] != ' '); // ký tự rác đang giải mã, ngay cột 0
    assert(stub_screen[0][1] == ' ');
    assert(strlen(stub_screen[0]) == 21);

    // != ' ' là chưa đủ: ký tự thật ('A') cũng != ' '. Lấy mẫu nhiều lần để
    // chứng minh vị trí con trỏ thật sự là rác, không phải ký tự thật của chuỗi.
    bool saw_non_real = false;
    for (int i = 0; i < 8; i++) {
        oled_write_line_type(PSTR("ABC"), 0, 0, false);
        if (stub_screen[0][0] != 'A') saw_non_real = true;
    }
    assert(saw_non_real);
}

static void test_type_reveal_giua(void) {
    oled_write_line_type(PSTR("ABCDE"), 1, 2, false);
    assert(strncmp(stub_screen[1], "AB", 2) == 0);
    assert(stub_screen[1][2] != ' '); // rác tại vị trí 2 của chuỗi
    assert(stub_screen[1][3] == ' ');
    assert(strlen(stub_screen[1]) == 21);

    // Ký tự tại con trỏ phải là rác, không phải ký tự thật của chuỗi.
    bool saw_non_real = false;
    for (int i = 0; i < 8; i++) {
        oled_write_line_type(PSTR("ABCDE"), 1, 2, false);
        if (stub_screen[1][2] != 'C') saw_non_real = true;
    }
    assert(saw_non_real);
}

static void test_type_reveal_bang_do_dai(void) {
    oled_write_line_type(PSTR("ABCDE"), 2, 5, false);
    expect_line(2, "ABCDE");
}

static void test_type_reveal_vuot_do_dai(void) {
    oled_write_line_type(PSTR("ABCDE"), 3, 99, false);
    expect_line(3, "ABCDE");
}

static void test_type_chuoi_dai_bi_cat(void) {
    oled_write_line_type(PSTR("ABCDEFGHIJKLMNOPQRSTUVWXYZ"), 0, 99, false);
    expect_line(0, "ABCDEFGHIJKLMNOPQRSTU");
}

static void test_info_line_day_du(void) {
    oled_write_info_line(1, PSTR("LAYER:"), PSTR("QWERTY"), 6, false);
    expect_line(1, "LAYER:    QWERTY");
}

static void test_info_line_dang_decode(void) {
    oled_write_info_line(2, PSTR("MODE:"), PSTR("WIN"), 1, false);
    assert(strncmp(stub_screen[2], "MODE:     W", 11) == 0);
    assert(stub_screen[2][11] != ' '); // rác tại vị trí 1 của value
    assert(stub_screen[2][12] == ' ');
    assert(strlen(stub_screen[2]) == 21);

    // Ký tự tại con trỏ phải là rác, không phải ký tự thật 'I' của "WIN".
    bool saw_non_real = false;
    for (int i = 0; i < 8; i++) {
        oled_write_info_line(2, PSTR("MODE:"), PSTR("WIN"), 1, false);
        if (stub_screen[2][11] != 'I') saw_non_real = true;
    }
    assert(saw_non_real);
}

static void test_info_reveal(void) {
    // Chưa tới lượt dòng này thì báo ẩn.
    assert(info_reveal(0, 400, 650, 999999) == REVEAL_HIDDEN);
    assert(info_reveal(399, 400, 650, 999999) == REVEAL_HIDDEN);

    // Trong cửa sổ load thì reveal chạy từ 0 lên.
    assert(info_reveal(400, 400, 650, 999999) == 0);
    assert(info_reveal(649, 400, 650, 999999) == 7);

    // Qua cửa sổ load, giá trị vừa đổi thì chạy animation đổi giá trị.
    assert(info_reveal(5000, 400, 650, 0) == 0);
    assert(info_reveal(5000, 400, 650, 200) == 5);

    // Qua cửa sổ load, giá trị không đổi lâu rồi thì hiện đầy.
    assert(info_reveal(5000, 400, 650, 300) == REVEAL_DONE);
    assert(info_reveal(5000, 400, 650, 999999) == REVEAL_DONE);
}

// Màn trái: dòng 0 không còn tiền tố "> ", và caps lock bật thì đảo màu cả dòng.
static void test_man_trai_header_va_caps(void) {
    stub_timer                   = 700000;
    main_start                   = stub_timer - 5000; // qua hẳn cửa sổ load
    layer_state                  = 0;
    keymap_config.swap_lctl_lgui = false;

    stub_led.caps_lock = false;
    render_left_main(stub_timer);

    // Header bắt đầu ngay cột 0, không có dấu nhắc.
    expect_line(0, "CYBERDECK // v1.2.1");
    assert(strncmp(stub_screen[2], "CAPSLOCK: OFF", 13) == 0);
    assert(!stub_invert[2]);

    // Bật caps: đổi giá trị nên chạy animation decode, cho qua hẳn rồi mới kiểm.
    stub_led.caps_lock = true;
    render_left_main(stub_timer);
    stub_timer += 400;
    render_left_main(stub_timer);

    assert(strncmp(stub_screen[2], "CAPSLOCK: ON", 12) == 0);
    assert(stub_invert[2]); // cả dòng đảo màu

    // Không đảo lây sang dòng khác.
    assert(!stub_invert[0]);
    assert(!stub_invert[1]);
    assert(!stub_invert[3]);

    // Tắt caps thì hết đảo màu.
    stub_led.caps_lock = false;
    render_left_main(stub_timer);
    stub_timer += 400;
    render_left_main(stub_timer);
    assert(!stub_invert[2]);
}

// Màn phải: ảnh thở. Lúc thở ra buffer phải đúng nguyên ảnh; lúc hít vào cả ảnh
// nhích lên 1 hàng và hàng dưới cùng được giữ, không bị để trống.
static bool px(const uint8_t *buf, uint8_t x, uint8_t y) {
    return (buf[(y / 8) * 128 + x] >> (y % 8)) & 1;
}

static bool portrait_px(uint8_t x, uint8_t y) {
    return ((uint8_t)portrait[(y / 8) * 128 + x] >> (y % 8)) & 1;
}

static void test_man_phai_tho(void) {
    stub_master = false;
    rb_done     = true; // hoạt ảnh lúc cắm điện test riêng

    // Thở ra: đúng nguyên ảnh.
    stub_timer = BREATH_PERIOD_MS * 10 + BREATH_IN_MS; // ngay sau pha hít vào
    oled_task_user();
    for (uint16_t i = 0; i < 512; i++) {
        assert(stub_raw[i] == (uint8_t)portrait[i]);
    }

    // Hít vào: hàng y trên màn là hàng y+1 của ảnh, hàng 31 giữ hàng 31.
    stub_timer = BREATH_PERIOD_MS * 11; // đầu chu kỳ
    oled_task_user();
    for (uint8_t x = 0; x < 128; x++) {
        for (uint8_t y = 0; y < 32; y++) {
            assert(px(stub_raw, x, y) == portrait_px(x, y < 31 ? y + 1 : 31));
        }
    }

    // Chớp mắt lúc thở ra (9400ms: 9400 % 3600 = 2200, cả lần chớp nằm trong pha thở ra):
    // đúng từng khung (mở nửa, nhắm, hé, mở nửa, gần mở), hết BLINK_MS thì mở lại.
    const uint16_t chop[][2] = {{0, 2}, {60, EYE_CLOSED}, {149, EYE_CLOSED}, {160, 1}, {210, 2}, {260, 3}, {BLINK_MS, EYE_OPEN}};
    for (uint8_t k = 0; k < sizeof(chop) / sizeof(chop[0]); k++) {
        stub_timer = BLINK_PERIOD_MS * 2 + chop[k][0];
        oled_task_user();
        for (uint16_t i = 0; i < 512; i++) assert(stub_raw[i] == frame_byte(chop[k][1], i));
    }
    bool khac = false;
    for (uint16_t i = 0; i < 512; i++) khac |= frame_byte(EYE_CLOSED, i) != (uint8_t)portrait[i];
    assert(khac);

    // Nhịp thứ 2 (bit 2 của BLINK_TWICE_MASK bật): chớp thêm lần nữa sau BLINK_AGAIN_MS.
    const uint16_t lan2[][2] = {{BLINK_AGAIN_MS - 1, EYE_OPEN}, {BLINK_AGAIN_MS, 2}, {BLINK_AGAIN_MS + 60, EYE_CLOSED}, {BLINK_AGAIN_MS + 260, 3}, {BLINK_AGAIN_MS + BLINK_MS, EYE_OPEN}};
    for (uint8_t k = 0; k < sizeof(lan2) / sizeof(lan2[0]); k++) {
        stub_timer = BLINK_PERIOD_MS * 2 + lan2[k][0];
        oled_task_user();
        for (uint16_t i = 0; i < 512; i++) assert(stub_raw[i] == frame_byte(lan2[k][1], i));
    }
    // Nhịp thứ 1 (bit 1 tắt): chỉ chớp 1 lần. 5160 % 3600 = 1560 là pha thở ra.
    stub_timer = BLINK_PERIOD_MS + BLINK_AGAIN_MS + 60;
    oled_task_user();
    for (uint16_t i = 0; i < 512; i++) assert(stub_raw[i] == (uint8_t)portrait[i]);

    // Chớp lúc hít vào: khung nhắm mắt cũng nhích lên 1px.
    stub_timer = BLINK_PERIOD_MS + 100; // 4800 % 3600 = 1200 là pha hít vào, đang nhắm
    oled_task_user();
    for (uint8_t x = 0; x < 128; x++) {
        for (uint8_t y = 0; y < 31; y++) {
            assert(px(stub_raw, x, y) == ((frame_byte(EYE_CLOSED, ((y + 1) / 8) * 128 + x) >> ((y + 1) % 8)) & 1));
        }
    }

    // Ngừng gõ RIGHT_SLEEP_MS: buồn ngủ rồi ngủ theo sleep_seq (thời gian tính theo idle):
    // sụp dần, nhắm, hé ra mở nửa, sụp lại, từ SLEEP_CLOSE_MS nhắm hẳn.
    // 5700ms: ngoài nhịp chớp (nhịp 1 chỉ chớp 1 lần), 5700 % 3600 = 2100 là pha thở ra.
    stub_timer = BLINK_PERIOD_MS + 1000;
    const uint32_t ngu[][2] = {{0, 3}, {300, 2}, {600, 1}, {1000, EYE_CLOSED}, {1899, EYE_CLOSED}, {2000, 1},
                               {2300, 2}, {2899, 2}, {3000, 1}, {SLEEP_CLOSE_MS - 1, 1}, {SLEEP_CLOSE_MS, EYE_CLOSED}, {80000, EYE_CLOSED}};
    for (uint8_t k = 0; k < sizeof(ngu) / sizeof(ngu[0]); k++) {
        stub_idle = RIGHT_SLEEP_MS + ngu[k][0];
        oled_task_user();
        assert(!stub_oled_off);
        for (uint16_t i = 0; i < 512; i++) assert(stub_raw[i] == frame_byte(ngu[k][1], i));
    }
    // Gõ lại: mở mắt như nửa sau một lần chớp (hé, mở nửa, gần mở, mở), rồi thức bình thường.
    const uint16_t day[][2] = {{0, 1}, {50, 2}, {100, 3}, {BLINK_MS - BLINK_OPEN_AT, EYE_OPEN}, {1000, EYE_OPEN}};
    for (uint8_t k = 0; k < sizeof(day) / sizeof(day[0]); k++) {
        stub_timer = BLINK_PERIOD_MS + 1000 + day[k][0];
        stub_idle  = day[k][0]; // gõ 1 lần lúc 5700 rồi thôi
        oled_task_user();
        for (uint16_t i = 0; i < 512; i++) assert(stub_raw[i] == frame_byte(day[k][1], i));
    }

    // Thức dậy kiểu hé 1 mắt: chọn theo lúc gõ (now % 3; 5700 ở trên là 0 = mở 2 mắt).
    // 5701: hé mắt trái màn, mắt phải màn còn nhắm; 5702: ngược lại. Rồi mở cả 2, mắt kia
    // chậm một khung, hết PEEK_MS là mắt mở bình thường.
    for (uint8_t ben = 1; ben <= 2; ben++) {
        stub_idle = RIGHT_SLEEP_MS + SLEEP_CLOSE_MS;
        oled_task_user();
        const uint16_t he[][3] = {{0, 1, EYE_CLOSED}, {499, 1, EYE_CLOSED}, {500, 2, 1}, {600, EYE_OPEN, 3}, {PEEK_MS, EYE_OPEN, EYE_OPEN}};
        for (uint8_t k = 0; k < sizeof(he) / sizeof(he[0]); k++) {
            stub_timer = BLINK_PERIOD_MS + 1000 + ben + he[k][0];
            stub_idle  = he[k][0];
            oled_task_user();
            for (uint16_t i = 0; i < 512; i++) {
                bool trai = i % 128 < 64; // mắt bên trái màn
                assert(stub_raw[i] == frame_byte(trai == (ben == 1) ? he[k][1] : he[k][2], i));
            }
        }
    }

    // Ngừng gõ RIGHT_OFF_MS: tắt màn và không ghi buffer (ghi là driver tự bật lại màn).
    stub_timer = BLINK_PERIOD_MS + 1000;
    stub_idle  = RIGHT_SLEEP_MS + SLEEP_CLOSE_MS;
    oled_task_user();
    stub_idle = RIGHT_OFF_MS;
    memset(stub_raw, 0xAA, sizeof(stub_raw));
    oled_task_user();
    assert(stub_oled_off);
    for (uint16_t i = 0; i < 512; i++) {
        assert(stub_raw[i] == 0xAA);
    }
    // Gõ lại: màn sáng, vẽ lại cả ảnh, thức dậy như trên.
    stub_idle = 0;
    oled_task_user();
    assert(!stub_oled_off);
    for (uint16_t i = 0; i < 512; i++) assert(stub_raw[i] == frame_byte(1, i));
    stub_timer += BLINK_MS - BLINK_OPEN_AT;
    oled_task_user();
    for (uint16_t i = 0; i < 512; i++) {
        assert(stub_raw[i] == (uint8_t)portrait[i]);
    }

    // Màn phải không được chạy boot hay glitch: dữ liệu ảnh không bị text ghi đè.
    assert(phase == PHASE_BOOT);
}

// Màn trái: sáng LEFT_ON_MS sau boot và sau mỗi lần đổi layer / Caps Lock / Mac-Win,
// hết giờ thì nhòe FADE_MS rồi tắt. Gõ phím thường không liên quan (code không đọc
// moc gõ phím ở master). Đang tắt mà đổi trạng thái thì glitch nặng, hiện, giật, rồi bình thường.
static void test_man_trai_bat_tat(void) {
    stub_master                  = true;
    stub_oled_off                = false;
    stub_idle                    = 0;
    layer_state                  = 0;
    stub_led.caps_lock           = false;
    keymap_config.swap_lctl_lgui = false;
    phase                        = PHASE_BOOT;
    boot_start                   = 1000;

    stub_timer = boot_start + BOOT_TOTAL_MS; // boot vừa xong
    oled_task_user();
    assert(phase == PHASE_MAIN && !stub_oled_off && left_mode == LEFT_ON);
    stub_timer += LEFT_ON_MS - 1;
    oled_task_user();
    assert(left_mode == LEFT_ON);

    // Hết giờ: glitch nặng trong FADE_MS, màn vẫn bật; xong thì tắt hẳn.
    stub_timer += 1;
    uint32_t f0 = stub_timer;
    oled_task_user();
    assert(left_mode == LEFT_FADE && !stub_oled_off);
    // Buffer phải bị phá: chạy nhiều frame trên nền toàn sáng, phần lớn frame không còn
    // nguyên (stub chỉ ghi text vào stub_screen, nên mọi thay đổi stub_raw là do glitch).
    int hong = 0;
    for (int n = 0; n < 40; n++) {
        memset(stub_raw, 0xFF, sizeof(stub_raw));
        stub_timer = f0 + 10 + n * 14;
        oled_task_user();
        assert(!stub_oled_off);
        int on = 0;
        for (uint16_t i = 0; i < 512; i++) on += __builtin_popcount(stub_raw[i]);
        if (on < 4096) hong++;
    }
    assert(hong >= 20);
    stub_timer = f0 + FADE_MS;
    oled_task_user();
    assert(left_mode == LEFT_OFF && stub_oled_off);

    // Lúc tắt không ghi gì ra màn.
    memset(stub_screen, 'x', sizeof(stub_screen));
    stub_timer += 10000;
    oled_task_user();
    assert(stub_oled_off && stub_screen[0][0] == 'x');

    // Đang tắt mà đổi trạng thái: bật màn, glitch, hiện sạch, giật, rồi bình thường; sau đó vẫn
    // sáng đủ LEFT_ON_MS tính từ lúc đổi. Thử cả 3 loại thay đổi.
    for (int k = 0; k < 3; k++) {
        if (k == 0) layer_state = 1u << 2;
        if (k == 1) stub_led.caps_lock = true;
        if (k == 2) keymap_config.swap_lctl_lgui = true;
        uint32_t t0 = stub_timer;
        oled_task_user();
        assert(!stub_oled_off && left_mode == LEFT_WAKE);
        assert(stub_screen[0][0] != 'x'); // đã vẽ lại
        // Pha glitch: phần lớn frame bị phá (nền toàn sáng, stub không ghi text vào stub_raw).
        int hong = 0;
        for (int n = 0; n < 20; n++) {
            memset(stub_raw, 0xFF, sizeof(stub_raw));
            stub_timer = t0 + 10 + n * 19;
            oled_task_user();
            int on = 0;
            for (uint16_t i = 0; i < 512; i++) on += __builtin_popcount(stub_raw[i]);
            if (on < 4096) hong++;
        }
        assert(hong >= 10 && left_mode == LEFT_WAKE);
        // Pha hiện sạch: không đụng buffer.
        memset(stub_raw, 0xFF, sizeof(stub_raw));
        stub_timer = t0 + WAKE_GLITCH_MS;
        oled_task_user();
        for (uint16_t i = 0; i < 512; i++) assert(stub_raw[i] == 0xFF);
        stub_timer = t0 + WAKE_GLITCH_MS + WAKE_SHOW_MS; // pha giật: cả màn lệch
        memset(stub_raw, 0, sizeof(stub_raw));
        stub_raw[10] = 0x01; // pixel (10, 0)
        oled_task_user();
        assert(left_mode == LEFT_WAKE && px(stub_raw, 10 + JERK_DX, JERK_DY) && !px(stub_raw, 10, 0));
        stub_timer = t0 + WAKE_GLITCH_MS + WAKE_SHOW_MS + WAKE_JERK_MS;
        oled_task_user();
        assert(left_mode == LEFT_ON && next_glitch == stub_timer + GLITCH_PERIOD_MS);
        stub_timer = t0 + LEFT_ON_MS;
        oled_task_user();
        assert(left_mode == LEFT_FADE);
        stub_timer += FADE_MS;
        oled_task_user();
        assert(stub_oled_off);
        memset(stub_screen, 'x', sizeof(stub_screen));
    }

    // Đang tắt dở mà đổi trạng thái: hiện lại ngay, không chạy glitch bật.
    layer_state = 0;
    oled_task_user();
    stub_timer += WAKE_GLITCH_MS + WAKE_SHOW_MS + WAKE_JERK_MS + LEFT_ON_MS;
    oled_task_user();
    assert(left_mode == LEFT_FADE);
    stub_led.caps_lock = false;
    oled_task_user();
    assert(left_mode == LEFT_ON && !stub_oled_off);
}

// Xé chữ: chạy nhiều frame pha tắt trên 1 cột sáng dọc kín band 0; phải có frame mà
// nửa trên và nửa dưới của cột nằm ở 2 vị trí x khác nhau.
static void test_xe_chu(void) {
    bool xe = false;
    for (int n = 0; n < 200 && !xe; n++) {
        memset(stub_raw, 0, sizeof(stub_raw));
        stub_raw[64] = 0xFF;
        die_frame(63); // k < 64: không có khối hỏng, khỏi nhầm khối nhiễu là chữ bị xé
        int top = -1, bot = -1;
        for (int x = 0; x < 128; x++) {
            if (stub_raw[x] & 0x01) top = x;
            if (stub_raw[x] & 0x80) bot = x;
        }
        if (top >= 0 && bot >= 0 && top != bot && !(stub_raw[top] & 0x80)) xe = true;
    }
    assert(xe);
}

// Giật: cả màn lệch phải JERK_DX và xuống JERK_DY, hàng tràn qua ranh giới page.
static void test_jerk(void) {
    memset(stub_raw, 0, sizeof(stub_raw));
    stub_raw[0 * 128 + 10] = 0x80; // pixel (10, 7)
    apply_jerk();
    assert(px(stub_raw, 10 + JERK_DX, 7 + JERK_DY));
    int on = 0;
    for (uint16_t i = 0; i < 512; i++) on += __builtin_popcount(stub_raw[i]);
    assert(on == 1);
}

// Màn phải lúc cắm điện: chạy đúng thứ tự khung vẽ sẵn (nhắm, hé, mở nửa, sụp, ...);
// ngoài vùng mắt luôn y nguyên ảnh; hết RB_TOTAL_MS thì vào chân dung thường.
static bool ngoai_mat(uint8_t x) {
    return x < EYE_X0[0] || (x >= EYE_X0[0] + EYE_W && x < EYE_X0[1]) || x >= EYE_X0[1] + EYE_W;
}

static void expect_frame(uint8_t f) {
    for (uint16_t i = 0; i < 512; i++) assert(stub_raw[i] == frame_byte(f, i));
}

static void test_man_phai_boot(void) {
    // Các khung khác nhau từng đôi, và chỉ khác trong vùng mắt.
    for (uint8_t a = 0; a <= EYE_OPEN; a++) {
        for (uint8_t b = a + 1; b <= EYE_OPEN; b++) {
            bool khac = false;
            for (uint16_t i = 0; i < 512; i++) {
                if (ngoai_mat(i % 128)) assert(frame_byte(a, i) == frame_byte(b, i));
                khac |= frame_byte(a, i) != frame_byte(b, i);
            }
            assert(khac);
        }
    }

    // Cột biên của vùng mắt đều thật sự được dùng: khung nhắm khác ảnh mở ở cột đầu, cột cuối
    // vùng trái và cột cuối vùng phải (cột đầu vùng phải là khoé mắt trong, đứng yên).
    const uint8_t bien[3] = {EYE_X0[0], EYE_X0[0] + EYE_W - 1, EYE_X0[1] + EYE_W - 1};
    for (uint8_t k = 0; k < 3; k++) {
        bool khac = false;
        for (uint8_t p = 0; p < 4; p++) khac |= frame_byte(EYE_CLOSED, p * 128 + bien[k]) != (uint8_t)portrait[p * 128 + bien[k]];
        assert(khac);
    }

    stub_master = false;
    stub_idle   = 0;
    rb_done     = false;
    rb_start    = 0;
    stub_timer  = 50000; // hết hoạt ảnh lúc 54000: pha hít vào, ngoài nhịp chớp
    oled_task_user();
    assert(!rb_done && rb_start == 50000);

    // Mỗi moc đúng khung: hiện sạch mắt nhắm (ngay trước pha giật), rồi hé, mở nửa, sụp
    // lại, mở nửa, gần mở, mở, chớp.
    const uint16_t moc[][2] = {
        {RB_SHOW_END - 1, EYE_CLOSED}, {1000, EYE_CLOSED}, {1200, 1}, {1600, 2}, {2000, 1},
        {2300, 2}, {2600, 3}, {3000, EYE_OPEN}, {3310, 2}, {3400, EYE_CLOSED}, {3460, 1},
        {3510, 2}, {3560, 3}, {3650, EYE_OPEN}, {3710, 2}, {3800, EYE_CLOSED}, {3990, 3},
    };
    for (uint8_t k = 0; k < sizeof(moc) / sizeof(moc[0]); k++) {
        stub_timer = 50000 + moc[k][0];
        oled_task_user();
        assert(!rb_done);
        expect_frame(moc[k][1]);
    }

    // Hết hoạt ảnh đúng lúc hít vào. Giả sử trước đó last_state đã là "hít vào, mở mắt":
    // vẫn phải vẽ lại, vì buffer đang là khung hoạt ảnh chưa nhích.
    last_state = 1;
    stub_timer = 50000 + RB_TOTAL_MS;
    oled_task_user();
    assert(rb_done);
    for (uint16_t i = 0; i < 512; i++) assert(stub_raw[i] == portrait_byte(EYE_OPEN, i, 1));
    stub_master = true;
}

// Nháy mắt: nhịp chớp thứ WINK_AT (rồi cứ WINK_EVERY nhịp) thay lần chớp bằng nháy 1 mắt,
// mắt kia hơi nheo; lần sau đổi bên. Nhịp khác vẫn chớp cả 2 mắt.
static void test_man_phai_nhay_mat(void) {
    stub_master   = false;
    stub_oled_off = false;
    rb_done       = true;
    right_asleep  = false;
    woke_at       = 0;
    stub_idle     = 0;
    // (ms tính từ đầu nhịp, khung mắt nheo, khung mắt nháy)
    const uint16_t nhay[][3] = {{0, 3, 2}, {100, 3, EYE_CLOSED}, {360, 3, 1}, {410, EYE_OPEN, 2}, {460, EYE_OPEN, 3}, {500, EYE_OPEN, EYE_OPEN}};
    for (uint8_t lan = 0; lan < 2; lan++) {
        uint32_t t0 = (uint32_t)(WINK_AT + lan * WINK_EVERY) * BLINK_PERIOD_MS;
        for (uint8_t k = 0; k < sizeof(nhay) / sizeof(nhay[0]); k++) {
            stub_timer   = t0 + nhay[k][0];
            oled_task_user();
            uint8_t lift = (stub_timer % BREATH_PERIOD_MS) < BREATH_IN_MS;
            uint8_t f    = lan ? EYES(nhay[k][2], nhay[k][1]) : EYES(nhay[k][1], nhay[k][2]);
            for (uint16_t i = 0; i < 512; i++) assert(stub_raw[i] == portrait_byte(f, i, lift));
        }
    }
    // Nhịp liền sau: chớp thường cả 2 mắt.
    stub_timer   = (uint32_t)(WINK_AT + 1) * BLINK_PERIOD_MS + 100;
    oled_task_user();
    uint8_t lift = (stub_timer % BREATH_PERIOD_MS) < BREATH_IN_MS;
    for (uint16_t i = 0; i < 512; i++) assert(stub_raw[i] == portrait_byte(EYE_CLOSED, i, lift));
}

// Vắng mặt: gõ phím lúc chưa hẹn thì hẹn trong 15-30 phút; tới hẹn mà đang thức (và đã thức
// ít nhất AWAY_AFTER_MS) thì glitch, rồi bong bóng chat của việc away_i, vắng đúng
// away_min phút, rồi quay lại kiểu thức dậy và hẹn lần sau ở lần gõ tới.
static void test_man_phai_vang(void) {
    stub_master   = false;
    stub_oled_off = false;
    rb_done       = true;
    right_asleep  = false;
    woke_at       = 0;
    away_at       = 0;
    away_on       = false;
    stub_timer    = 100000;
    stub_idle     = 0;
    oled_task_user();
    assert(away_at >= 100000 + AWAY_GAP_MS && away_at < 100000 + 2 * AWAY_GAP_MS);

    // Tới hẹn nhưng đang ngủ, hoặc vừa thức dậy chưa đủ AWAY_AFTER_MS: chưa đi.
    uint32_t hen = away_at;
    stub_timer   = hen;
    stub_idle    = RIGHT_SLEEP_MS;
    oled_task_user();
    assert(!away_on);
    stub_idle = 0;
    oled_task_user();
    assert(!away_on && woke_at == hen);
    stub_timer = hen + AWAY_AFTER_MS - 1;
    oled_task_user();
    assert(!away_on);

    for (uint8_t viec = 0; viec < 3; viec++) {
        uint32_t t0 = hen + AWAY_AFTER_MS;
        t0 += (viec + 3 - t0 % 3) % 3; // việc chọn theo now % 3
        away_at      = t0;
        woke_at      = t0 - AWAY_AFTER_MS;
        right_asleep = false;
        stub_idle    = 0;
        bool khac    = false;
        for (uint32_t dt = 0; dt < AWAY_GLITCH_MS; dt += 50) {
            stub_timer = t0 + dt;
            oled_task_user();
            for (uint16_t i = 0; i < 512; i++) khac |= stub_raw[i] != (uint8_t)portrait[i];
        }
        assert(away_on && away_i == viec && away_at == t0);
        assert(khac); // glitch làm vỡ ảnh

        stub_timer = t0 + AWAY_GLITCH_MS;
        memset(stub_raw, 0, sizeof(stub_raw)); // oled_clear của stub không xoá buffer
        oled_task_user();
        for (uint8_t l = 0; l < 2; l++) assert(strncmp(&stub_screen[1 + l][1], away_text[viec][l], strlen(away_text[viec][l])) == 0);
        // Viền: hàng 4 và 26 từ cột 5..122, cạnh cột 4 và 123 từ hàng 5..25, 4 góc bo (tắt),
        // viền dưới hở cột 14..18 cho đuôi, mũi đuôi ở (11, 30).
        for (uint8_t x = 0; x < 128; x++) {
            assert(px(stub_raw, x, 4) == (x >= 5 && x <= 122));
            assert(px(stub_raw, x, 26) == ((x >= 5 && x <= 13) || (x >= 19 && x <= 122)));
        }
        for (uint8_t y = 0; y < 32; y++) {
            assert(px(stub_raw, 4, y) == (y >= 5 && y <= 25));
            assert(px(stub_raw, 123, y) == (y >= 5 && y <= 25));
        }
        assert(px(stub_raw, 13, 27) && px(stub_raw, 18, 27) && px(stub_raw, 11, 30) && px(stub_raw, 12, 30) && !px(stub_raw, 15, 27));
        // Đã vẽ thì không ghi lại mỗi lần gọi (đỡ tải I2C).
        memset(stub_raw, 0xAA, sizeof(stub_raw));
        stub_timer += 1000;
        oled_task_user();
        for (uint16_t i = 0; i < 512; i++) assert(stub_raw[i] == 0xAA);

        uint32_t het = t0 + (viec == 0 ? 180000 : viec == 1 ? 120000 : 300000); // 3, 2, 5 phút
        stub_timer   = het - 1;
        stub_idle    = 5000; // ngừng gõ một lúc vẫn còn vắng
        oled_task_user();
        assert(away_on);

        // Hết giờ: quay lại, chạy hoạt ảnh thức dậy (wake_kind theo now % 3).
        stub_timer = het;
        stub_idle  = 0;
        oled_task_user();
        assert(!away_on && !away_at && woke_at == het);
        uint8_t kieu = het % 3, f = kieu == 0 ? 1 : kieu == 1 ? EYES(1, EYE_CLOSED) : EYES(EYE_CLOSED, 1);
        uint8_t lift = (het % BREATH_PERIOD_MS) < BREATH_IN_MS;
        for (uint16_t i = 0; i < 512; i++) assert(stub_raw[i] == portrait_byte(f, i, lift));
        stub_timer = het + 50;
        oled_task_user();
        assert(away_at >= het + 50 + AWAY_GAP_MS);
    }
}

int main(void) {
    test_type_reveal_zero();
    test_type_reveal_giua();
    test_type_reveal_bang_do_dai();
    test_type_reveal_vuot_do_dai();
    test_type_chuoi_dai_bi_cat();
    test_info_line_day_du();
    test_info_line_dang_decode();
    test_info_reveal();
    test_man_trai_header_va_caps();
    test_man_phai_tho();
    test_man_phai_boot();
    test_man_phai_nhay_mat();
    test_man_phai_vang();
    test_man_trai_bat_tat();
    test_jerk();
    test_xe_chu();
    printf("tất cả test qua\n");
    return 0;
}

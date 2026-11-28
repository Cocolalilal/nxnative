// Unit tests for Mac PC-style keyboard & mouse mapping (kbd_mouse_mac.h): presets, dual Play/Menu layers,
// mouse-look smoothing with deadzone boost and velocity decay, mouse-to-gyro aiming, classic Shift+Arrow fallback,
// game auto-detection, and controls.tsv round-trip persistence.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <unistd.h>
#include "../kbd_mouse_mac.h"

static int checks, fails;
#define CHECK(c, msg) do { checks++; if (!(c)) { fails++; fprintf(stderr, "FAIL: %s (line %d)\n", msg, __LINE__); } } while (0)

static void t_game_autodetect(void) {
    CHECK(km_default_preset_for_game("0400C3F00006E000", "Mario Kart World") == KM_PRESET_RACING, "Mario Kart World defaults to Racing");
    CHECK(km_default_preset_for_game("0400380020056000", "Splatoon Raiders") == KM_PRESET_SHOOTER, "Splatoon defaults to Shooter");
    CHECK(km_default_preset_for_game("0100F2C0115B6000", "The Legend of Zelda: Tears of the Kingdom") == KM_PRESET_ACTION3D, "Zelda defaults to 3D Action");
    CHECK(km_default_preset_for_game("0100E65002BB8000", "Stardew Valley") == KM_PRESET_PLATFORM2D, "Stardew defaults to 2D/RPG");
    CHECK(km_default_preset_for_game("0100000000000000", "Unknown Puzzle") == KM_PRESET_CLASSIC, "unknown game defaults to Classic");
}

static void t_racing_layers(void) {
    km_state st;
    km_state_init(&st, KM_PRESET_RACING);
    uint64_t b = 0; int32_t lx = 0, ly = 0, rx = 0, ry = 0;
    // Play (Drive) layer: W = Gas (A), A = Steer Left, Space = Drift (ZR), LShift = Item (ZL), RMB = Look Behind (X)
    km_set_code(&st, KC_W, 1);
    km_set_code(&st, KC_A, 1);
    km_set_code(&st, KC_SPACE, 1);
    km_set_code(&st, KC_LSHIFT, 1);
    km_set_code(&st, KM_MB_RIGHT, 1);
    km_eval(&st, 1.0, &b, &lx, &ly, &rx, &ry);
    CHECK((b & DM_BTN_A) != 0, "racing drive: W presses A (gas)");
    CHECK((b & DM_BTN_ZR) != 0, "racing drive: Space presses ZR (drift)");
    CHECK((b & DM_BTN_ZL) != 0, "racing drive: LShift presses ZL (item)");
    CHECK((b & DM_BTN_X) != 0, "racing drive: RMB presses X (look back)");
    CHECK(lx == -DM_STICK_MAX && ly == 0, "racing drive: A steers left stick left");

    // Switch to Menu layer: W moves stick UP instead of pressing A, Return presses A, Esc presses B
    km_release_all(&st);
    st.layer = KM_LAYER_MENU;
    km_set_code(&st, KC_W, 1);
    km_eval(&st, 1.0, &b, &lx, &ly, &rx, &ry);
    CHECK((b & DM_BTN_A) == 0 && ly == DM_STICK_MAX, "racing menu: W navigates up instead of pressing A");
    km_set_code(&st, KC_RETURN, 1);
    km_set_code(&st, KC_ESC, 1);
    km_eval(&st, 1.0, &b, &lx, &ly, &rx, &ry);
    CHECK((b & DM_BTN_A) != 0 && (b & DM_BTN_B) != 0, "racing menu: Return=A and Esc=B");
}

static void t_mouselook_and_gyro(void) {
    km_state st;
    km_state_init(&st, KM_PRESET_ACTION3D);
    st.mouse_locked = 1;
    st.cfg.mouse_gyro = 1;
    st.cfg.gyro_hold_rmb = 1;
    uint64_t b = 0; int32_t lx = 0, ly = 0, rx = 0, ry = 0;

    // Small mouse delta right + up (dy < 0 in macOS coords) should overcome deadzone boost immediately
    km_mouse_delta(&st, 6.0, -4.0);
    km_eval(&st, 1.0, &b, &lx, &ly, &rx, &ry);
    CHECK(rx > DM_STICK_MAX * 0.14f, "mouse-look right delta lifts past deadzone");
    CHECK(ry > DM_STICK_MAX * 0.10f, "mouse-look up delta maps to +ry when not inverted");

    // Gyro inactive until RMB held when gyro_hold_rmb=1
    float acc[3], rot[3];
    CHECK(!km_eval_gyro(&st, acc, rot), "gyro stays off until RMB is held when gyro_hold_rmb=1");
    km_set_code(&st, KM_MB_RIGHT, 1);
    CHECK(km_eval_gyro(&st, acc, rot), "gyro activates while RMB held");
    CHECK(rot[1] < 0.f && rot[0] > 0.f, "mouse-to-gyro produces signed yaw/pitch rates");

    // Invert Y flips vertical camera axis
    st.cfg.invert_y = 1;
    st.ml_vx = st.ml_vy = 0;
    km_mouse_delta(&st, 0.0, -6.0);
    km_eval(&st, 1.0, &b, &lx, &ly, &rx, &ry);
    CHECK(ry < -DM_STICK_MAX * 0.14f, "invert_y flips vertical mouse-look");

    // Velocity decays crisply back to zero after ticks
    for (int i = 0; i < 40; i++) km_mouse_tick(&st, 1.0 / 120.0);
    km_eval(&st, 2.0, &b, &lx, &ly, &rx, &ry);
    CHECK(rx == 0 && ry == 0, "mouse-look decays cleanly to 0 when mouse stops");

    // Unlocking mouse disables mouse-look right stick
    km_mouse_delta(&st, 10.0, 0.0);
    st.mouse_locked = 0;
    km_eval(&st, 2.0, &b, &lx, &ly, &rx, &ry);
    CHECK(rx == 0 && ry == 0, "unlocked cursor never drives mouse-look stick");
}

static void t_wheel_and_classic(void) {
    km_state st;
    km_state_init(&st, KM_PRESET_ACTION3D);
    uint64_t b = 0; int32_t lx = 0, ly = 0, rx = 0, ry = 0;
    km_pulse_wheel(&st, 1, 10.0);
    km_eval(&st, 10.02, &b, &lx, &ly, &rx, &ry);
    CHECK((b & DM_BTN_RIGHT) != 0, "scroll up pulses D-Right in 3D Action");
    km_eval(&st, 10.20, &b, &lx, &ly, &rx, &ry);
    CHECK((b & DM_BTN_RIGHT) == 0, "scroll pulse expires cleanly");

    // Classic preset keeps Shift+Arrow -> right stick without firing D-pad
    km_state_init(&st, KM_PRESET_CLASSIC);
    km_set_code(&st, KC_RIGHT, 1);
    st.classic_rs[2] = 1;
    km_eval(&st, 1.0, &b, &lx, &ly, &rx, &ry);
    CHECK((b & DM_BTN_RIGHT) == 0 && rx == DM_STICK_MAX, "classic Shift+Right drives right stick, not D-pad");
}

static void t_config_roundtrip(void) {
    km_config src, dst;
    km_apply_preset(&src, KM_PRESET_RACING);
    src.mouse_mode = KM_MOUSE_LOOK;
    src.mouse_sens = 1.75f;
    src.mouse_deadzone = 0.20f;
    src.invert_y = 1;
    src.mouse_gyro = 1;
    src.gyro_hold_rmb = 0;
    km_bind_set(&src, KM_LAYER_PLAY, KM_ACT_A, KC_E, KM_MB_4);
    km_bind_set(&src, KM_LAYER_MENU, KM_ACT_B, KC_Q, KM_NONE);

    char path[256];
    const char *tmp = getenv("TMPDIR");
    snprintf(path, sizeof path, "%s/t_kbd_mouse_%d.tsv", tmp && *tmp ? tmp : "/tmp", (int)getpid());
    CHECK(km_config_save(&src, path) == 1, "controls.tsv saved");
    km_apply_preset(&dst, KM_PRESET_CLASSIC);
    CHECK(km_config_load(&dst, path) == 1, "controls.tsv loaded");
    unlink(path);

    CHECK(dst.preset == KM_PRESET_RACING, "roundtrip preset");
    CHECK(dst.mouse_mode == KM_MOUSE_LOOK, "roundtrip mouse_mode");
    CHECK(fabsf(dst.mouse_sens - 1.75f) < 0.01f, "roundtrip mouse_sens");
    CHECK(fabsf(dst.mouse_deadzone - 0.20f) < 0.01f, "roundtrip mouse_deadzone");
    CHECK(dst.invert_y == 1 && dst.mouse_gyro == 1 && dst.gyro_hold_rmb == 0, "roundtrip flags");
    CHECK(dst.bind[KM_LAYER_PLAY][KM_ACT_A][0] == KC_E && dst.bind[KM_LAYER_PLAY][KM_ACT_A][1] == KM_MB_4, "roundtrip custom play binding");
    CHECK(dst.bind[KM_LAYER_MENU][KM_ACT_B][0] == KC_Q && dst.bind[KM_LAYER_MENU][KM_ACT_B][1] == KM_NONE, "roundtrip custom menu binding");
}

int main(void) {
    t_game_autodetect();
    t_racing_layers();
    t_mouselook_and_gyro();
    t_wheel_and_classic();
    t_config_roundtrip();
    printf("kbd_mouse: %d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}

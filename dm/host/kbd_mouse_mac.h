// PC-style keyboard and mouse control mapping for Mac (front_mac.m): genre presets (Racing, 3D Action, Shooter, 2D/RPG, Classic),
// dual Play / Menu layers, mouse-look camera smoothing with deadzone boost and velocity decay, mouse-to-gyro fine aim,
// human-readable key/mouse naming, and per-game controls.tsv persistence. Pure C so unit tests (t_kbd_mouse.c) can test every path without AppKit.
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "dm_input.h"

// Binding token encoding:
//   0xFFFF          = unbound
//   0x0000..0x00FF  = macOS virtual keyCode (NSEvent.keyCode)
//   0x0100..0x0106  = mouse buttons & scroll pulses
enum {
    KM_NONE     = 0xFFFFu,
    KM_MOUSE_BASE = 0x0100u,
    KM_MB_LEFT  = 0x0100u,
    KM_MB_RIGHT = 0x0101u,
    KM_MB_MID   = 0x0102u,
    KM_MB_4     = 0x0103u,
    KM_MB_5     = 0x0104u,
    KM_WHEEL_UP = 0x0105u,
    KM_WHEEL_DN = 0x0106u,
    KM_CODE_MAX = 0x0107u,
};

// Virtual Switch actions (25 total: 16 Npad buttons, 4 left-stick axes, 4 right-stick axes, 1 motion shake)
enum {
    KM_ACT_A = 0, KM_ACT_B, KM_ACT_X, KM_ACT_Y,
    KM_ACT_L, KM_ACT_R, KM_ACT_ZL, KM_ACT_ZR,
    KM_ACT_LS, KM_ACT_RS, KM_ACT_PLUS, KM_ACT_MINUS,
    KM_ACT_DUP, KM_ACT_DDOWN, KM_ACT_DLEFT, KM_ACT_DRIGHT,
    KM_ACT_LS_UP, KM_ACT_LS_DOWN, KM_ACT_LS_LEFT, KM_ACT_LS_RIGHT,
    KM_ACT_RS_UP, KM_ACT_RS_DOWN, KM_ACT_RS_LEFT, KM_ACT_RS_RIGHT,
    KM_ACT_SHAKE,
    KM_ACT_COUNT
};

enum {
    KM_LAYER_PLAY = 0,
    KM_LAYER_MENU = 1,
    KM_LAYER_COUNT = 2,
};

enum {
    KM_PRESET_RACING = 0,
    KM_PRESET_ACTION3D = 1,
    KM_PRESET_SHOOTER = 2,
    KM_PRESET_PLATFORM2D = 3,
    KM_PRESET_CLASSIC = 4,
    KM_PRESET_COUNT = 5,
};

enum {
    KM_MOUSE_TOUCH = 0,     // Left click/drag -> Switch touchscreen (classic behavior)
    KM_MOUSE_LOOK = 1,      // Locked cursor raw delta -> Right Stick camera (+ optional gyro aim)
    KM_MOUSE_NATIVE = 2,    // Native Switch 2 Nmouse / USB MouseState pointer + scroll + buttons
    KM_MOUSE_MODE_COUNT = 3,
};

// Common macOS virtual keyCodes (Carbon HIToolbox Events.h)
enum {
    KC_A = 0, KC_S = 1, KC_D = 2, KC_F = 3, KC_H = 4, KC_G = 5, KC_Z = 6, KC_X = 7,
    KC_C = 8, KC_V = 9, KC_B = 11, KC_Q = 12, KC_W = 13, KC_E = 14, KC_R = 15,
    KC_Y = 16, KC_T = 17, KC_1 = 18, KC_2 = 19, KC_3 = 20, KC_4 = 21, KC_6 = 22,
    KC_5 = 23, KC_EQ = 24, KC_9 = 25, KC_7 = 26, KC_MINUS = 27, KC_8 = 28, KC_0 = 29,
    KC_RBRK = 30, KC_O = 31, KC_U = 32, KC_LBRK = 33, KC_I = 34, KC_P = 35,
    KC_RETURN = 36, KC_L = 37, KC_J = 38, KC_QUOTE = 39, KC_K = 40, KC_SEMI = 41,
    KC_BSLASH = 42, KC_COMMA = 43, KC_SLASH = 44, KC_N = 45, KC_M = 46, KC_DOT = 47,
    KC_TAB = 48, KC_SPACE = 49, KC_GRAVE = 50, KC_BACKSPACE = 51, KC_ESC = 53,
    KC_LSHIFT = 56, KC_CAPS = 57, KC_LOPT = 58, KC_LCTRL = 59,
    KC_RSHIFT = 60, KC_ROPT = 61, KC_RCTRL = 62,
    KC_F1 = 122, KC_F2 = 120, KC_F3 = 99, KC_F4 = 118, KC_F5 = 96, KC_F6 = 97,
    KC_LEFT = 123, KC_RIGHT = 124, KC_DOWN = 125, KC_UP = 126,
};

typedef struct {
    int preset;
    int mouse_mode;          // KM_MOUSE_TOUCH / KM_MOUSE_LOOK / KM_MOUSE_NATIVE
    float mouse_sens;        // 0.2 .. 4.0 (default 1.0)
    float mouse_deadzone;    // 0.0 .. 0.35 (default 0.14) — overcomes typical Switch right-stick deadzone
    int invert_y;            // 0 or 1
    int mouse_gyro;          // 1: mouse deltas also drive 1:1 gyro aim (when aiming or always in shooter)
    int gyro_hold_rmb;       // 1: only drive gyro while RMB is held (0: always while mouse-look active)
    uint16_t bind[KM_LAYER_COUNT][KM_ACT_COUNT][2];   // primary [0] and secondary [1] key/mouse token
} km_config;

typedef struct {
    km_config cfg;
    int layer;               // KM_LAYER_PLAY or KM_LAYER_MENU
    int mouse_locked;        // cursor captured for mouse-look
    uint8_t down[KM_CODE_MAX];
    double wheel_until[2];   // 0: wheel up, 1: wheel down (timestamp in seconds)
    // Classic Shift+Arrow tracking (so releasing Shift before Arrow still releases the right stick cleanly)
    uint8_t classic_rs[4];   // L, U, R, D
    // Smooth mouse-look right-stick state (normalized -1..+1)
    float ml_vx, ml_vy;      // smoothed angular velocity in stick units
    float ml_gyro_x, ml_gyro_y;   // smoothed gyro angular rate in rad/s (pitch, yaw)
    int gyro_active;
} km_state;

static inline const char *km_preset_id(int p) {
    static const char *const ids[KM_PRESET_COUNT] = {"racing", "action3d", "shooter", "platform2d", "classic"};
    return (p >= 0 && p < KM_PRESET_COUNT) ? ids[p] : "classic";
}

static inline const char *km_preset_title(int p) {
    static const char *const names[KM_PRESET_COUNT] = {
        "Racing (Mario Kart / Forza)",
        "3D Action / Adventure",
        "Shooter / FPS",
        "2D Platformer / RPG",
        "Classic nxnative",
    };
    return (p >= 0 && p < KM_PRESET_COUNT) ? names[p] : "Classic nxnative";
}

static inline const char *km_mouse_mode_id(int m) {
    static const char *const ids[KM_MOUSE_MODE_COUNT] = {"touch", "mouselook", "native"};
    return (m >= 0 && m < KM_MOUSE_MODE_COUNT) ? ids[m] : "touch";
}

static inline const char *km_mouse_mode_title(int m) {
    static const char *const names[KM_MOUSE_MODE_COUNT] = {
        "Touchscreen (Click & Drag)",
        "Mouse-Look Camera (Right Stick)",
        "Native Switch Mouse Pointer",
    };
    return (m >= 0 && m < KM_MOUSE_MODE_COUNT) ? names[m] : "Touchscreen";
}

static inline const char *km_action_id(int a) {
    static const char *const ids[KM_ACT_COUNT] = {
        "A", "B", "X", "Y", "L", "R", "ZL", "ZR", "LS", "RS", "PLUS", "MINUS",
        "DUP", "DDOWN", "DLEFT", "DRIGHT",
        "LS_UP", "LS_DOWN", "LS_LEFT", "LS_RIGHT",
        "RS_UP", "RS_DOWN", "RS_LEFT", "RS_RIGHT", "SHAKE"
    };
    return (a >= 0 && a < KM_ACT_COUNT) ? ids[a] : "";
}

static inline const char *km_action_label(int a, int preset, int layer) {
    if (layer == KM_LAYER_MENU) {
        switch (a) {
            case KM_ACT_A: return "A  (Confirm)";
            case KM_ACT_B: return "B  (Cancel / Back)";
            case KM_ACT_PLUS: return "+  (Start / Menu)";
            case KM_ACT_MINUS: return "-  (Options)";
            default: break;
        }
    } else if (preset == KM_PRESET_RACING) {
        switch (a) {
            case KM_ACT_A: return "A  (Gas / Accelerate)";
            case KM_ACT_B: return "B  (Brake / Reverse)";
            case KM_ACT_X: return "X  (Look Behind)";
            case KM_ACT_ZL: return "ZL  (Use / Hold Item)";
            case KM_ACT_ZR: return "ZR  (Drift / Hop / Trick)";
            case KM_ACT_LS_LEFT: return "L-Stick Left  (Steer Left)";
            case KM_ACT_LS_RIGHT: return "L-Stick Right  (Steer Right)";
            case KM_ACT_PLUS: return "+  (Pause)";
            case KM_ACT_MINUS: return "-  (Map)";
            default: break;
        }
    } else if (preset == KM_PRESET_ACTION3D) {
        switch (a) {
            case KM_ACT_A: return "A  (Interact / Confirm)";
            case KM_ACT_B: return "B  (Sprint / Dodge)";
            case KM_ACT_X: return "X  (Jump)";
            case KM_ACT_Y: return "Y  (Attack)";
            case KM_ACT_ZL: return "ZL  (Shield / Target)";
            case KM_ACT_ZR: return "ZR  (Bow / Special)";
            case KM_ACT_LS: return "L-Stick Click  (Crouch)";
            case KM_ACT_RS: return "R-Stick Click  (Lock-On)";
            default: break;
        }
    } else if (preset == KM_PRESET_SHOOTER) {
        switch (a) {
            case KM_ACT_ZR: return "ZR  (Primary Fire)";
            case KM_ACT_ZL: return "ZL  (Aim / Sub-Mode)";
            case KM_ACT_B: return "B  (Jump)";
            case KM_ACT_R: return "R  (Sub Weapon)";
            case KM_ACT_RS: return "R-Stick Click  (Special)";
            case KM_ACT_Y: return "Y  (Reload / Reset Cam)";
            default: break;
        }
    }
    static const char *const def[KM_ACT_COUNT] = {
        "A Button", "B Button", "X Button", "Y Button",
        "L Shoulder", "R Shoulder", "ZL Trigger", "ZR Trigger",
        "L-Stick Click", "R-Stick Click", "+ (Plus)", "- (Minus)",
        "D-Pad Up", "D-Pad Down", "D-Pad Left", "D-Pad Right",
        "L-Stick Up", "L-Stick Down", "L-Stick Left", "L-Stick Right",
        "R-Stick Up", "R-Stick Down", "R-Stick Left", "R-Stick Right",
        "Motion Shake"
    };
    return (a >= 0 && a < KM_ACT_COUNT) ? def[a] : "";
}

static inline const char *km_code_name(uint16_t code, char *buf, size_t cap) {
    if (code == KM_NONE) return "—";
    switch (code) {
        case KM_MB_LEFT: return "LMB";
        case KM_MB_RIGHT: return "RMB";
        case KM_MB_MID: return "MMB";
        case KM_MB_4: return "MB4";
        case KM_MB_5: return "MB5";
        case KM_WHEEL_UP: return "WheelUp";
        case KM_WHEEL_DN: return "WheelDown";
        case KC_A: return "A"; case KC_B: return "B"; case KC_C: return "C"; case KC_D: return "D";
        case KC_E: return "E"; case KC_F: return "F"; case KC_G: return "G"; case KC_H: return "H";
        case KC_I: return "I"; case KC_J: return "J"; case KC_K: return "K"; case KC_L: return "L";
        case KC_M: return "M"; case KC_N: return "N"; case KC_O: return "O"; case KC_P: return "P";
        case KC_Q: return "Q"; case KC_R: return "R"; case KC_S: return "S"; case KC_T: return "T";
        case KC_U: return "U"; case KC_V: return "V"; case KC_W: return "W"; case KC_X: return "X";
        case KC_Y: return "Y"; case KC_Z: return "Z";
        case KC_0: return "0"; case KC_1: return "1"; case KC_2: return "2"; case KC_3: return "3";
        case KC_4: return "4"; case KC_5: return "5"; case KC_6: return "6"; case KC_7: return "7";
        case KC_8: return "8"; case KC_9: return "9";
        case KC_SPACE: return "Space"; case KC_RETURN: return "Return"; case KC_TAB: return "Tab";
        case KC_ESC: return "Esc"; case KC_BACKSPACE: return "Backspace"; case KC_GRAVE: return "`";
        case KC_LSHIFT: return "LShift"; case KC_RSHIFT: return "RShift";
        case KC_LCTRL: return "LCtrl"; case KC_RCTRL: return "RCtrl";
        case KC_LOPT: return "LOption"; case KC_ROPT: return "ROption";
        case KC_LEFT: return "Left"; case KC_RIGHT: return "Right"; case KC_UP: return "Up"; case KC_DOWN: return "Down";
        case KC_MINUS: return "-"; case KC_EQ: return "="; case KC_LBRK: return "["; case KC_RBRK: return "]";
        case KC_SEMI: return ";"; case KC_QUOTE: return "'"; case KC_COMMA: return ","; case KC_DOT: return "."; case KC_SLASH: return "/";
        case KC_F1: return "F1"; case KC_F2: return "F2"; case KC_F3: return "F3"; case KC_F4: return "F4"; case KC_F5: return "F5"; case KC_F6: return "F6";
        default:
            if (buf && cap) { snprintf(buf, cap, "Key%u", (unsigned)code); return buf; }
            return "Key";
    }
}

static inline uint16_t km_code_parse(const char *s) {
    if (!s || !*s || !strcmp(s, "-") || !strcmp(s, "none") || !strcmp(s, "—")) return KM_NONE;
    if (!strncasecmp(s, "Key", 3) && isdigit((unsigned char)s[3])) {
        unsigned v = (unsigned)strtoul(s + 3, NULL, 10);
        return v < KM_CODE_MAX ? (uint16_t)v : KM_NONE;
    }
    char tmp[16];
    for (uint16_t c = 0; c < KM_CODE_MAX; c++) {
        const char *n = km_code_name(c, tmp, sizeof tmp);
        if (n && strncmp(n, "Key", 3) && !strcasecmp(n, s)) return c;
    }
    return KM_NONE;
}

static inline int km_preset_parse(const char *s) {
    if (!s || !*s) return -1;
    for (int i = 0; i < KM_PRESET_COUNT; i++) if (!strcasecmp(s, km_preset_id(i))) return i;
    if (!strcasecmp(s, "race") || !strcasecmp(s, "kart") || !strcasecmp(s, "mkw")) return KM_PRESET_RACING;
    if (!strcasecmp(s, "action") || !strcasecmp(s, "3d") || !strcasecmp(s, "zelda")) return KM_PRESET_ACTION3D;
    if (!strcasecmp(s, "fps") || !strcasecmp(s, "tps") || !strcasecmp(s, "splatoon")) return KM_PRESET_SHOOTER;
    if (!strcasecmp(s, "2d") || !strcasecmp(s, "rpg") || !strcasecmp(s, "platform")) return KM_PRESET_PLATFORM2D;
    return -1;
}

static inline int km_mouse_mode_parse(const char *s) {
    if (!s || !*s) return -1;
    for (int i = 0; i < KM_MOUSE_MODE_COUNT; i++) if (!strcasecmp(s, km_mouse_mode_id(i))) return i;
    if (!strcasecmp(s, "1") || !strcasecmp(s, "on") || !strcasecmp(s, "look") || !strcasecmp(s, "camera")) return KM_MOUSE_LOOK;
    if (!strcasecmp(s, "0") || !strcasecmp(s, "off")) return KM_MOUSE_TOUCH;
    if (!strcasecmp(s, "nmouse") || !strcasecmp(s, "pointer")) return KM_MOUSE_NATIVE;
    return -1;
}

static inline int km_str_has_ci(const char *hay, const char *needle) {
    if (!hay || !needle || !*needle) return 0;
    size_t n = strlen(needle);
    for (const char *p = hay; *p; p++) if (!strncasecmp(p, needle, n)) return 1;
    return 0;
}

// Auto-pick a comfortable default preset for a game based on its name / title ID.
static inline int km_default_preset_for_game(const char *game_id, const char *game_name) {
    (void)game_id;
    if (!game_name) return KM_PRESET_CLASSIC;
    if (km_str_has_ci(game_name, "Mario Kart") || km_str_has_ci(game_name, "Fast Fusion") ||
        km_str_has_ci(game_name, "Burnout") || km_str_has_ci(game_name, "Air Riders") ||
        km_str_has_ci(game_name, "Racing"))
        return KM_PRESET_RACING;
    if (km_str_has_ci(game_name, "Splatoon") || km_str_has_ci(game_name, "Metroid Prime") ||
        km_str_has_ci(game_name, "Portal") || km_str_has_ci(game_name, "BioShock") ||
        km_str_has_ci(game_name, "Metro ") || km_str_has_ci(game_name, "Resident Evil") ||
        km_str_has_ci(game_name, "Star Fox"))
        return KM_PRESET_SHOOTER;
    if (km_str_has_ci(game_name, "Zelda") || km_str_has_ci(game_name, "Odyssey") ||
        km_str_has_ci(game_name, "Bananza") || km_str_has_ci(game_name, "Xenoblade") ||
        km_str_has_ci(game_name, "NieR") || km_str_has_ci(game_name, "Witcher") ||
        km_str_has_ci(game_name, "Batman") || km_str_has_ci(game_name, "Sonic Frontiers") ||
        km_str_has_ci(game_name, "Luigi's Mansion") || km_str_has_ci(game_name, "Monster Hunter") ||
        km_str_has_ci(game_name, "Hyrule Warriors") || km_str_has_ci(game_name, "Bayonetta"))
        return KM_PRESET_ACTION3D;
    if (km_str_has_ci(game_name, "Hollow Knight") || km_str_has_ci(game_name, "Celeste") ||
        km_str_has_ci(game_name, "Cuphead") || km_str_has_ci(game_name, "Metroid Dread") ||
        km_str_has_ci(game_name, "Mario Bros") || km_str_has_ci(game_name, "Donkey Kong Country") ||
        km_str_has_ci(game_name, "Octopath") || km_str_has_ci(game_name, "Dragon Quest") ||
        km_str_has_ci(game_name, "Final Fantasy") || km_str_has_ci(game_name, "Stardew") ||
        km_str_has_ci(game_name, "Hades") || km_str_has_ci(game_name, "Streets of Rage"))
        return KM_PRESET_PLATFORM2D;
    return KM_PRESET_CLASSIC;
}

static inline void km_bind_set(km_config *c, int layer, int act, uint16_t primary, uint16_t secondary) {
    c->bind[layer][act][0] = primary;
    c->bind[layer][act][1] = secondary;
}

// Fill the standard intuitive PC Menu Layer (shared across Racing, 3D Action, Shooter, and 2D presets).
static inline void km_fill_menu_layer(km_config *c) {
    for (int a = 0; a < KM_ACT_COUNT; a++) km_bind_set(c, KM_LAYER_MENU, a, KM_NONE, KM_NONE);
    km_bind_set(c, KM_LAYER_MENU, KM_ACT_LS_UP, KC_W, KM_NONE);
    km_bind_set(c, KM_LAYER_MENU, KM_ACT_LS_DOWN, KC_S, KM_NONE);
    km_bind_set(c, KM_LAYER_MENU, KM_ACT_LS_LEFT, KC_A, KM_NONE);
    km_bind_set(c, KM_LAYER_MENU, KM_ACT_LS_RIGHT, KC_D, KM_NONE);
    km_bind_set(c, KM_LAYER_MENU, KM_ACT_DUP, KC_UP, KM_NONE);
    km_bind_set(c, KM_LAYER_MENU, KM_ACT_DDOWN, KC_DOWN, KM_NONE);
    km_bind_set(c, KM_LAYER_MENU, KM_ACT_DLEFT, KC_LEFT, KM_NONE);
    km_bind_set(c, KM_LAYER_MENU, KM_ACT_DRIGHT, KC_RIGHT, KM_NONE);
    km_bind_set(c, KM_LAYER_MENU, KM_ACT_A, KC_RETURN, KC_SPACE);
    km_bind_set(c, KM_LAYER_MENU, KM_ACT_B, KC_BACKSPACE, KM_MB_RIGHT);
    km_bind_set(c, KM_LAYER_MENU, KM_ACT_X, KC_X, KC_U);
    km_bind_set(c, KM_LAYER_MENU, KM_ACT_Y, KC_Y, KC_I);
    km_bind_set(c, KM_LAYER_MENU, KM_ACT_L, KC_Q, KM_NONE);
    km_bind_set(c, KM_LAYER_MENU, KM_ACT_R, KC_E, KM_NONE);
    km_bind_set(c, KM_LAYER_MENU, KM_ACT_ZL, KC_Z, KM_NONE);
    km_bind_set(c, KM_LAYER_MENU, KM_ACT_ZR, KC_C, KM_NONE);
    km_bind_set(c, KM_LAYER_MENU, KM_ACT_PLUS, KC_TAB, KM_NONE);
    km_bind_set(c, KM_LAYER_MENU, KM_ACT_MINUS, KC_M, KM_NONE);
}

static inline void km_apply_preset(km_config *c, int preset) {
    if (preset < 0 || preset >= KM_PRESET_COUNT) preset = KM_PRESET_CLASSIC;
    memset(c, 0, sizeof *c);
    c->preset = preset;
    c->mouse_sens = 1.0f;
    c->mouse_deadzone = 0.14f;
    c->invert_y = 0;
    c->mouse_gyro = 0;
    c->gyro_hold_rmb = 1;
    for (int l = 0; l < KM_LAYER_COUNT; l++)
        for (int a = 0; a < KM_ACT_COUNT; a++)
            km_bind_set(c, l, a, KM_NONE, KM_NONE);

    if (preset == KM_PRESET_CLASSIC) {
        c->mouse_mode = KM_MOUSE_TOUCH;
        for (int l = 0; l < KM_LAYER_COUNT; l++) {
            km_bind_set(c, l, KM_ACT_LS_UP, KC_W, KM_NONE);
            km_bind_set(c, l, KM_ACT_LS_DOWN, KC_S, KM_NONE);
            km_bind_set(c, l, KM_ACT_LS_LEFT, KC_A, KM_NONE);
            km_bind_set(c, l, KM_ACT_LS_RIGHT, KC_D, KM_NONE);
            km_bind_set(c, l, KM_ACT_A, KC_J, KM_NONE);
            km_bind_set(c, l, KM_ACT_B, KC_K, KM_NONE);
            km_bind_set(c, l, KM_ACT_X, KC_U, KM_NONE);
            km_bind_set(c, l, KM_ACT_Y, KC_I, KM_NONE);
            km_bind_set(c, l, KM_ACT_LS, KC_F, KM_NONE);
            km_bind_set(c, l, KM_ACT_RS, KC_G, KM_NONE);
            km_bind_set(c, l, KM_ACT_L, KC_Q, KM_NONE);
            km_bind_set(c, l, KM_ACT_R, KC_E, KM_NONE);
            km_bind_set(c, l, KM_ACT_ZL, KC_Z, KM_NONE);
            km_bind_set(c, l, KM_ACT_ZR, KC_C, KM_NONE);
            km_bind_set(c, l, KM_ACT_PLUS, KC_RETURN, KM_NONE);
            km_bind_set(c, l, KM_ACT_MINUS, KC_TAB, KM_NONE);
            km_bind_set(c, l, KM_ACT_DLEFT, KC_LEFT, KM_NONE);
            km_bind_set(c, l, KM_ACT_DUP, KC_UP, KM_NONE);
            km_bind_set(c, l, KM_ACT_DRIGHT, KC_RIGHT, KM_NONE);
            km_bind_set(c, l, KM_ACT_DDOWN, KC_DOWN, KM_NONE);
            km_bind_set(c, l, KM_ACT_SHAKE, KC_SPACE, KM_NONE);
        }
        return;
    }

    km_fill_menu_layer(c);

    if (preset == KM_PRESET_RACING) {
        c->mouse_mode = KM_MOUSE_TOUCH;
        // Forza / Trackmania PC driving feel: W/Up Gas, S/Down Brake, A/D or Left/Right Steer, Space Drift (ZR), Shift/LMB Item (ZL), RMB/C Look Back (X)
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_A, KC_W, KC_UP);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_B, KC_S, KC_DOWN);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_LS_LEFT, KC_A, KC_LEFT);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_LS_RIGHT, KC_D, KC_RIGHT);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_LS_UP, KC_R, KM_NONE);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_LS_DOWN, KC_F, KM_NONE);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_ZR, KC_SPACE, KC_RSHIFT);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_ZL, KC_LSHIFT, KM_MB_LEFT);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_X, KM_MB_RIGHT, KC_C);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_Y, KC_E, KM_NONE);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_L, KC_Q, KM_NONE);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_R, KC_X, KM_NONE);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_PLUS, KC_ESC, KC_TAB);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_MINUS, KC_M, KC_BACKSPACE);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_DUP, KC_1, KM_NONE);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_DDOWN, KC_2, KM_NONE);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_DLEFT, KC_3, KM_NONE);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_DRIGHT, KC_4, KM_NONE);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_RS_UP, KC_I, KM_NONE);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_RS_DOWN, KC_K, KM_NONE);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_RS_LEFT, KC_J, KM_NONE);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_RS_RIGHT, KC_L, KM_NONE);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_SHAKE, KC_V, KM_NONE);
        // Menu layer keeps Esc -> B as well so Esc backs out of Mario Kart menus naturally
        km_bind_set(c, KM_LAYER_MENU, KM_ACT_B, KC_ESC, KC_BACKSPACE);
        return;
    }

    if (preset == KM_PRESET_ACTION3D) {
        c->mouse_mode = KM_MOUSE_LOOK;
        c->mouse_gyro = 0;
        c->gyro_hold_rmb = 1;
        // Elden Ring / Zelda PC action-adventure feel
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_LS_UP, KC_W, KM_NONE);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_LS_DOWN, KC_S, KM_NONE);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_LS_LEFT, KC_A, KM_NONE);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_LS_RIGHT, KC_D, KM_NONE);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_Y, KM_MB_LEFT, KC_J);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_ZL, KM_MB_RIGHT, KC_Z);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_X, KC_SPACE, KM_NONE);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_B, KC_LSHIFT, KC_K);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_A, KC_E, KC_F);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_R, KC_R, KM_MB_MID);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_ZR, KC_Q, KM_MB_4);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_L, KC_C, KM_MB_5);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_LS, KC_LCTRL, KM_NONE);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_RS, KC_V, KC_G);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_PLUS, KC_TAB, KM_NONE);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_MINUS, KC_M, KM_NONE);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_DUP, KC_UP, KC_1);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_DDOWN, KC_DOWN, KC_2);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_DLEFT, KC_LEFT, KM_WHEEL_DN);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_DRIGHT, KC_RIGHT, KM_WHEEL_UP);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_SHAKE, KC_T, KM_NONE);
        return;
    }

    if (preset == KM_PRESET_SHOOTER) {
        c->mouse_mode = KM_MOUSE_LOOK;
        c->mouse_gyro = 1;
        c->gyro_hold_rmb = 0;
        // Native PC FPS / Splatoon / Metroid feel
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_LS_UP, KC_W, KM_NONE);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_LS_DOWN, KC_S, KM_NONE);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_LS_LEFT, KC_A, KM_NONE);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_LS_RIGHT, KC_D, KM_NONE);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_ZR, KM_MB_LEFT, KM_NONE);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_ZL, KM_MB_RIGHT, KM_NONE);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_B, KC_SPACE, KM_NONE);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_LS, KC_LSHIFT, KM_NONE);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_L, KC_LCTRL, KC_C);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_R, KC_Q, KM_MB_4);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_RS, KC_F, KM_MB_MID);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_Y, KC_R, KM_NONE);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_X, KC_X, KC_M);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_A, KC_E, KC_RETURN);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_PLUS, KC_TAB, KM_NONE);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_MINUS, KC_GRAVE, KM_NONE);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_DUP, KC_1, KC_UP);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_DDOWN, KC_2, KC_DOWN);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_DLEFT, KC_3, KM_WHEEL_DN);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_DRIGHT, KC_4, KM_WHEEL_UP);
        km_bind_set(c, KM_LAYER_PLAY, KM_ACT_SHAKE, KC_V, KM_NONE);
        return;
    }

    // KM_PRESET_PLATFORM2D (Hollow Knight / Celeste / 2D RPG feel)
    c->mouse_mode = KM_MOUSE_TOUCH;
    km_bind_set(c, KM_LAYER_PLAY, KM_ACT_LS_UP, KC_W, KC_UP);
    km_bind_set(c, KM_LAYER_PLAY, KM_ACT_LS_DOWN, KC_S, KC_DOWN);
    km_bind_set(c, KM_LAYER_PLAY, KM_ACT_LS_LEFT, KC_A, KC_LEFT);
    km_bind_set(c, KM_LAYER_PLAY, KM_ACT_LS_RIGHT, KC_D, KC_RIGHT);
    km_bind_set(c, KM_LAYER_PLAY, KM_ACT_DUP, KC_UP, KM_NONE);
    km_bind_set(c, KM_LAYER_PLAY, KM_ACT_DDOWN, KC_DOWN, KM_NONE);
    km_bind_set(c, KM_LAYER_PLAY, KM_ACT_DLEFT, KC_LEFT, KM_NONE);
    km_bind_set(c, KM_LAYER_PLAY, KM_ACT_DRIGHT, KC_RIGHT, KM_NONE);
    km_bind_set(c, KM_LAYER_PLAY, KM_ACT_B, KC_SPACE, KC_K);
    km_bind_set(c, KM_LAYER_PLAY, KM_ACT_A, KC_RETURN, KC_E);
    km_bind_set(c, KM_LAYER_PLAY, KM_ACT_Y, KM_MB_LEFT, KC_J);
    km_bind_set(c, KM_LAYER_PLAY, KM_ACT_X, KM_MB_RIGHT, KC_X);
    km_bind_set(c, KM_LAYER_PLAY, KM_ACT_ZR, KC_LSHIFT, KC_C);
    km_bind_set(c, KM_LAYER_PLAY, KM_ACT_ZL, KC_LCTRL, KC_Z);
    km_bind_set(c, KM_LAYER_PLAY, KM_ACT_L, KC_Q, KM_NONE);
    km_bind_set(c, KM_LAYER_PLAY, KM_ACT_R, KC_R, KM_NONE);
    km_bind_set(c, KM_LAYER_PLAY, KM_ACT_PLUS, KC_TAB, KC_ESC);
    km_bind_set(c, KM_LAYER_PLAY, KM_ACT_MINUS, KC_M, KC_BACKSPACE);
    km_bind_set(c, KM_LAYER_PLAY, KM_ACT_SHAKE, KC_V, KM_NONE);
}

static inline void km_state_init(km_state *st, int preset) {
    memset(st, 0, sizeof *st);
    km_apply_preset(&st->cfg, preset);
    st->layer = KM_LAYER_PLAY;
}

static inline void km_release_all(km_state *st) {
    memset(st->down, 0, sizeof st->down);
    memset(st->classic_rs, 0, sizeof st->classic_rs);
    st->wheel_until[0] = st->wheel_until[1] = 0;
    st->ml_vx = st->ml_vy = 0;
    st->ml_gyro_x = st->ml_gyro_y = 0;
    st->gyro_active = 0;
}

static inline void km_set_code(km_state *st, uint16_t code, int pressed) {
    if (code < KM_CODE_MAX) st->down[code] = pressed ? 1 : 0;
}

static inline void km_pulse_wheel(km_state *st, int up, double now_s) {
    st->wheel_until[up ? 0 : 1] = now_s + 0.08;
}

// Feed raw macOS mouse movement (dx right, dy down in points) into the smooth mouse-look accumulator.
static inline void km_mouse_delta(km_state *st, double dx, double dy) {
    float sens = st->cfg.mouse_sens;
    if (sens < 0.1f) sens = 0.1f;
    if (sens > 6.0f) sens = 6.0f;
    // Scale raw point deltas into responsive stick velocity (~18 pts per frame = full stick at sens 1.0)
    float sx = (float)(dx * 0.055 * sens);
    float sy = (float)((st->cfg.invert_y ? dy : -dy) * 0.055 * sens);
    st->ml_vx += sx;
    st->ml_vy += sy;
    if (st->ml_vx > 1.35f) st->ml_vx = 1.35f;
    if (st->ml_vx < -1.35f) st->ml_vx = -1.35f;
    if (st->ml_vy > 1.35f) st->ml_vy = 1.35f;
    if (st->ml_vy < -1.35f) st->ml_vy = -1.35f;

    // 1:1 Gyro angular velocity (rad/s) for optional Mouse-to-Gyro fine aim
    float gx = (float)((st->cfg.invert_y ? dy : -dy) * 0.18 * sens);   // pitch around X
    float gy = (float)(-dx * 0.18 * sens);                              // yaw around Y
    st->ml_gyro_x = st->ml_gyro_x * 0.45f + gx;
    st->ml_gyro_y = st->ml_gyro_y * 0.45f + gy;
    if (st->ml_gyro_x > 12.f) st->ml_gyro_x = 12.f;
    if (st->ml_gyro_x < -12.f) st->ml_gyro_x = -12.f;
    if (st->ml_gyro_y > 12.f) st->ml_gyro_y = 12.f;
    if (st->ml_gyro_y < -12.f) st->ml_gyro_y = -12.f;
}

// Decay mouse-look velocity smoothly over dt seconds (called at ~120 Hz while mouse-look is active).
static inline int km_mouse_tick(km_state *st, double dt_s) {
    if (dt_s <= 0) return 0;
    if (dt_s > 0.05) dt_s = 0.05;
    float decay = expf((float)(-dt_s * 24.0));   // half-life ~29 ms: crisp stop, smooth continuous pan
    float gdecay = expf((float)(-dt_s * 35.0));
    int had = (fabsf(st->ml_vx) > 0.002f || fabsf(st->ml_vy) > 0.002f ||
               fabsf(st->ml_gyro_x) > 0.005f || fabsf(st->ml_gyro_y) > 0.005f);
    st->ml_vx *= decay;
    st->ml_vy *= decay;
    st->ml_gyro_x *= gdecay;
    st->ml_gyro_y *= gdecay;
    if (fabsf(st->ml_vx) < 0.002f) st->ml_vx = 0;
    if (fabsf(st->ml_vy) < 0.002f) st->ml_vy = 0;
    if (fabsf(st->ml_gyro_x) < 0.005f) st->ml_gyro_x = 0;
    if (fabsf(st->ml_gyro_y) < 0.005f) st->ml_gyro_y = 0;
    return had;
}

static inline int km_code_active(const km_state *st, uint16_t code, double now_s) {
    if (code == KM_NONE || code >= KM_CODE_MAX) return 0;
    if (code == KM_WHEEL_UP) return now_s < st->wheel_until[0];
    if (code == KM_WHEEL_DN) return now_s < st->wheel_until[1];
    return st->down[code] != 0;
}

static inline int km_act_active(const km_state *st, int act, double now_s) {
    int l = st->layer;
    if (l < 0 || l >= KM_LAYER_COUNT || act < 0 || act >= KM_ACT_COUNT) return 0;
    return km_code_active(st, st->cfg.bind[l][act][0], now_s) ||
           km_code_active(st, st->cfg.bind[l][act][1], now_s);
}

// Compute Switch buttons & stick axes from current keyboard + mouse state.
static inline void km_eval(const km_state *st, double now_s,
                           uint64_t *buttons_out, int32_t *lx_out, int32_t *ly_out,
                           int32_t *rx_out, int32_t *ry_out) {
    static const uint64_t act_bits[16] = {
        DM_BTN_A, DM_BTN_B, DM_BTN_X, DM_BTN_Y,
        DM_BTN_L, DM_BTN_R, DM_BTN_ZL, DM_BTN_ZR,
        DM_BTN_LS, DM_BTN_RS, DM_BTN_PLUS, DM_BTN_MINUS,
        DM_BTN_UP, DM_BTN_DOWN, DM_BTN_LEFT, DM_BTN_RIGHT,
    };
    uint64_t btn = 0;
    for (int a = 0; a < 16; a++) {
        // In Classic preset, arrows held via Shift+Arrow drive the right stick, not D-pad
        if (st->cfg.preset == KM_PRESET_CLASSIC) {
            if (a == KM_ACT_DLEFT && st->classic_rs[0]) continue;
            if (a == KM_ACT_DUP && st->classic_rs[1]) continue;
            if (a == KM_ACT_DRIGHT && st->classic_rs[2]) continue;
            if (a == KM_ACT_DDOWN && st->classic_rs[3]) continue;
        }
        if (km_act_active(st, a, now_s)) btn |= act_bits[a];
    }
    if (km_act_active(st, KM_ACT_SHAKE, now_s)) btn |= DM_BTN_SHAKE;

    int32_t lx = (km_act_active(st, KM_ACT_LS_RIGHT, now_s) - km_act_active(st, KM_ACT_LS_LEFT, now_s)) * DM_STICK_MAX;
    int32_t ly = (km_act_active(st, KM_ACT_LS_UP, now_s) - km_act_active(st, KM_ACT_LS_DOWN, now_s)) * DM_STICK_MAX;
    int32_t rx = (km_act_active(st, KM_ACT_RS_RIGHT, now_s) - km_act_active(st, KM_ACT_RS_LEFT, now_s)) * DM_STICK_MAX;
    int32_t ry = (km_act_active(st, KM_ACT_RS_UP, now_s) - km_act_active(st, KM_ACT_RS_DOWN, now_s)) * DM_STICK_MAX;

    if (st->cfg.preset == KM_PRESET_CLASSIC) {
        int32_t crx = ((int)st->classic_rs[2] - (int)st->classic_rs[0]) * DM_STICK_MAX;
        int32_t cry = ((int)st->classic_rs[1] - (int)st->classic_rs[3]) * DM_STICK_MAX;
        if (crx) rx = crx;
        if (cry) ry = cry;
    }

    // Apply smooth Mouse-Look vector onto Right Stick with radial deadzone boost
    if (st->cfg.mouse_mode == KM_MOUSE_LOOK && st->layer == KM_LAYER_PLAY && st->mouse_locked) {
        float vx = st->ml_vx, vy = st->ml_vy;
        float mag = hypotf(vx, vy);
        if (mag > 0.002f) {
            float dz = st->cfg.mouse_deadzone;
            if (dz < 0.f) dz = 0.f;
            if (dz > 0.4f) dz = 0.4f;
            float scaled = dz + fminf(mag, 1.f) * (1.f - dz);
            float ox = (vx / mag) * scaled;
            float oy = (vy / mag) * scaled;
            int32_t mrx = (int32_t)lrintf(fmaxf(-1.f, fminf(1.f, ox)) * DM_STICK_MAX);
            int32_t mry = (int32_t)lrintf(fmaxf(-1.f, fminf(1.f, oy)) * DM_STICK_MAX);
            if (abs(mrx) > abs(rx)) rx = mrx;
            if (abs(mry) > abs(ry)) ry = mry;
        }
    }

    *buttons_out = btn;
    *lx_out = lx; *ly_out = ly;
    *rx_out = rx; *ry_out = ry;
}

// Compute optional Mouse-to-Gyro acceleration + angular velocity (Switch frame: G, rad/s). Returns 1 if active.
static inline int km_eval_gyro(const km_state *st, float acc_out[3], float rot_out[3]) {
    if (!st->cfg.mouse_gyro || st->cfg.mouse_mode != KM_MOUSE_LOOK || st->layer != KM_LAYER_PLAY || !st->mouse_locked)
        return 0;
    if (st->cfg.gyro_hold_rmb && !st->down[KM_MB_RIGHT]) return 0;
    acc_out[0] = 0.f; acc_out[1] = 0.f; acc_out[2] = -1.f;
    rot_out[0] = st->ml_gyro_x;
    rot_out[1] = st->ml_gyro_y;
    rot_out[2] = 0.f;
    return 1;
}

// Serialize config to a human-readable TSV file (controls.tsv). Returns 1 on success.
static inline int km_config_save(const km_config *c, const char *path) {
    if (!c || !path || !*path) return 0;
    FILE *f = fopen(path, "w");
    if (!f) return 0;
    fprintf(f, "# nxnative Mac mouse & keyboard controls\n");
    fprintf(f, "preset\t%s\n", km_preset_id(c->preset));
    fprintf(f, "mouse_mode\t%s\n", km_mouse_mode_id(c->mouse_mode));
    fprintf(f, "mouse_sens\t%.3f\n", c->mouse_sens);
    fprintf(f, "mouse_deadzone\t%.3f\n", c->mouse_deadzone);
    fprintf(f, "invert_y\t%d\n", c->invert_y ? 1 : 0);
    fprintf(f, "mouse_gyro\t%d\n", c->mouse_gyro ? 1 : 0);
    fprintf(f, "gyro_hold_rmb\t%d\n", c->gyro_hold_rmb ? 1 : 0);
    char b0[16], b1[16];
    for (int l = 0; l < KM_LAYER_COUNT; l++) {
        const char *lname = l == KM_LAYER_PLAY ? "play" : "menu";
        for (int a = 0; a < KM_ACT_COUNT; a++) {
            const char *n0 = c->bind[l][a][0] == KM_NONE ? "-" : km_code_name(c->bind[l][a][0], b0, sizeof b0);
            const char *n1 = c->bind[l][a][1] == KM_NONE ? "-" : km_code_name(c->bind[l][a][1], b1, sizeof b1);
            fprintf(f, "bind\t%s\t%s\t%s\t%s\n", lname, km_action_id(a), n0, n1);
        }
    }
    fclose(f);
    return 1;
}

// Load config from controls.tsv (applying the preset first so missing lines keep defaults). Returns 1 if file existed.
static inline int km_config_load(km_config *c, const char *path) {
    if (!c || !path || !*path) return 0;
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    char line[256];
    while (fgets(line, sizeof line, f)) {
        size_t len = strlen(line);
        while (len && (line[len - 1] == '\n' || line[len - 1] == '\r')) line[--len] = 0;
        if (!len || line[0] == '#') continue;
        char *cols[5] = {0}; int nc = 0;
        for (char *p = line; p && nc < 5; ) {
            cols[nc++] = p;
            char *t = strchr(p, '\t');
            if (t) { *t = 0; p = t + 1; } else break;
        }
        if (nc >= 2 && !strcmp(cols[0], "preset")) {
            int p = km_preset_parse(cols[1]);
            if (p >= 0) km_apply_preset(c, p);
        } else if (nc >= 2 && !strcmp(cols[0], "mouse_mode")) {
            int m = km_mouse_mode_parse(cols[1]);
            if (m >= 0) c->mouse_mode = m;
        } else if (nc >= 2 && !strcmp(cols[0], "mouse_sens")) {
            float v = strtof(cols[1], NULL);
            if (v >= 0.1f && v <= 6.0f) c->mouse_sens = v;
        } else if (nc >= 2 && !strcmp(cols[0], "mouse_deadzone")) {
            float v = strtof(cols[1], NULL);
            if (v >= 0.f && v <= 0.4f) c->mouse_deadzone = v;
        } else if (nc >= 2 && !strcmp(cols[0], "invert_y")) {
            c->invert_y = atoi(cols[1]) != 0;
        } else if (nc >= 2 && !strcmp(cols[0], "mouse_gyro")) {
            c->mouse_gyro = atoi(cols[1]) != 0;
        } else if (nc >= 2 && !strcmp(cols[0], "gyro_hold_rmb")) {
            c->gyro_hold_rmb = atoi(cols[1]) != 0;
        } else if (nc >= 4 && !strcmp(cols[0], "bind")) {
            int l = !strcmp(cols[1], "menu") ? KM_LAYER_MENU : !strcmp(cols[1], "play") ? KM_LAYER_PLAY : -1;
            int act = -1;
            for (int a = 0; a < KM_ACT_COUNT; a++) if (!strcmp(cols[2], km_action_id(a))) { act = a; break; }
            if (l >= 0 && act >= 0) {
                c->bind[l][act][0] = km_code_parse(cols[3]);
                c->bind[l][act][1] = nc >= 5 ? km_code_parse(cols[4]) : KM_NONE;
            }
        }
    }
    fclose(f);
    return 1;
}

// Apply optional environment overrides (DM_INPUT_PRESET, DM_MOUSE_LOOK, DM_MOUSE_SENS, DM_MOUSE_GYRO).
static inline void km_apply_env(km_config *c) {
    const char *e = getenv("DM_INPUT_PRESET");
    if (e && *e) {
        int p = km_preset_parse(e);
        if (p >= 0) km_apply_preset(c, p);
    }
    if ((e = getenv("DM_MOUSE_LOOK")) && *e) {
        int m = km_mouse_mode_parse(e);
        if (m >= 0) c->mouse_mode = m;
    }
    if ((e = getenv("DM_MOUSE_SENS")) && *e) {
        float v = strtof(e, NULL);
        if (v >= 0.1f && v <= 6.0f) c->mouse_sens = v;
    }
    if ((e = getenv("DM_MOUSE_GYRO")) && *e) {
        c->mouse_gyro = atoi(e) != 0;
    }
}

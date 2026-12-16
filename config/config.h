/* [JARANG DIUBAH] bentuk data konfigurasi. Nilainya ada di file .c di folder ini */
#ifndef FWM_CONFIG_H
#define FWM_CONFIG_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <linux/input-event-codes.h>
#include <wlr/types/wlr_keyboard.h>
#include <xkbcommon/xkbcommon.h>

#define LEN(a) (sizeof(a) / sizeof((a)[0]))
enum { LOGO = WLR_MODIFIER_LOGO, SH = WLR_MODIFIER_SHIFT, CT = WLR_MODIFIER_CTRL, AL = WLR_MODIFIER_ALT };

enum act { SPAWN, TAGS, SEND, FOLLOW, CLOSE, ZOOM, FULL, FLOAT, FOCUS, MOVE, RESIZE, SNAP, CENTER, RELOAD };
struct bind { uint32_t mod; xkb_keysym_t key; enum act act; int a, b; const char *cmd; };
enum grab_mode { GRAB_NONE, GRAB_MOVE, GRAB_RESIZE };
struct mousebind { uint32_t mod, button; enum grab_mode mode; };
struct rule { const char *app, *title; int w, h, x, y; uint32_t tags; };
struct padbind { uint32_t button; const char *cmd; };
struct envvar { const char *name, *value; };

/* keybinds.c */
extern const struct bind binds[];
extern const size_t binds_len;
extern const struct mousebind mousebinds[];
extern const size_t mousebinds_len;
/* rules.c */
extern const struct rule rules[];
extern const size_t rules_len;
extern const int DEFAULT_W, DEFAULT_H, DEFAULT_X, DEFAULT_Y;
/* appearance.c */
extern const int BORDER_WIDTH, CURSOR_SIZE;
extern const float FOCUSED[4], UNFOCUSED[4];
extern const char *const CURSOR_THEME;
/* input.c */
extern const int KEY_REPEAT_RATE, KEY_REPEAT_DELAY;
extern const bool TOUCHPAD_NATURAL_SCROLL, TOUCHPAD_TAP, TOUCHPAD_DRAG_LOCK;
extern const char *const TABLET_OUTPUT;
extern const bool TABLET_KEEP_ASPECT, TABLET_LEFT_HANDED;
extern const double TABLET_AREA[4], TABLET_PRESSURE_GAMMA;
extern const uint32_t STYLUS_EMULATE_1, STYLUS_EMULATE_2;
extern const struct padbind padbinds[];
extern const size_t padbinds_len;
/* session.c */
extern const struct envvar session_env[];
extern const size_t session_env_len;
extern const char *const startup_cmds[];
extern const size_t startup_cmds_len;
extern const char *const AUTOSTART_CMD;
#endif

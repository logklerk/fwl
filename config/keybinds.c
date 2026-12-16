/* [SERING DIUBAH] keybinding keyboard dan mouse */
#include "config.h"

#define S(m, k, c) {m, XKB_KEY_##k, SPAWN, 0, 0, c}
#define B(m, k, act, a, b) {m, XKB_KEY_##k, act, a, b, NULL}
#define DIRS(m, act, n) B(m, h, act, -(n), 0), B(m, j, act, 0, n), B(m, k, act, 0, -(n)), B(m, l, act, n, 0)
#define TAG(k, n) B(LOGO, k, TAGS, 1 << (n), 0), B(LOGO | SH, k, FOLLOW, 1 << (n), 0)

const struct bind binds[] = {
	TAG(1, 0), TAG(2, 1), TAG(3, 2), TAG(4, 3), TAG(5, 4), TAG(6, 5), TAG(7, 6), TAG(8, 7), TAG(9, 8),
	B(LOGO, 0, TAGS, 512, 0), B(LOGO | SH, 0, SEND, 512, 0),
	B(LOGO, r, RELOAD, 0, 0),
	S(LOGO, g, "grim ~/Pictures/screenshot-$(date +%Y%m%d-%H%M%S).png"),
	S(LOGO, c, "alacritty"),
	S(LOGO | SH, c, "alacritty -T centered-term"),
	S(LOGO | SH | CT, c, "alacritty -T full-term -e sh -c 'tput rmam; . ~/.profile; exec sh'"),
	S(LOGO | SH | AL, c, "alacritty -T full-term"),
	B(LOGO, q, CLOSE, 0, 0),
	S(LOGO | SH | AL | CT, q, "loginctl terminate-session \"$XDG_SESSION_ID\""),
	S(LOGO, space, "fuzzel"),
	S(LOGO, w, "pkill waybar || waybar"),
	S(LOGO, y, "pkill yambar || yambar"),
	S(LOGO, m, "$HOME/.config/river/creek-toggle.sh"),
	S(LOGO, e, "$HOME/.config/river/creek-mini-toggle.sh"),
	S(LOGO, t, "pkill tty-clock || kitty +kitten panel -o font_size=15 --edge=background -o background_opacity=0.3 tty-clock -c -scC 3"),
	B(LOGO, Return, ZOOM, 0, 0), B(LOGO, f, FULL, 0, 0), B(LOGO, v, FLOAT, 0, 0),
	S(0, XF86MonBrightnessDown, "brightnessctl set 5%-"),
	S(0, XF86MonBrightnessUp, "brightnessctl set +5%"),
	S(0, XF86AudioRaiseVolume, "wpctl set-volume @DEFAULT_AUDIO_SINK@ 5%+ -l 1.0"),
	S(0, XF86AudioLowerVolume, "wpctl set-volume @DEFAULT_AUDIO_SINK@ 5%-"),
	S(0, XF86AudioMute, "wpctl set-mute @DEFAULT_AUDIO_SINK@ toggle"),
	S(0, XF86AudioMicMute, "wpctl set-mute @DEFAULT_AUDIO_SOURCE@ toggle"),
	DIRS(LOGO, FOCUS, 1),
	DIRS(LOGO | CT, MOVE, 20), DIRS(LOGO | CT | SH, MOVE, 80),
	DIRS(LOGO | AL, RESIZE, 20), DIRS(LOGO | AL | SH, RESIZE, 80),
	DIRS(LOGO | AL | CT, RESIZE, 20), DIRS(LOGO | AL | CT | SH, RESIZE, 20),
	DIRS(LOGO | SH, SNAP, 1),
	B(LOGO | SH, space, CENTER, 0, 0),
};
const size_t binds_len = LEN(binds);

/* Tombol mouse (atau pena) + modifier: geser / ubah ukuran window */
const struct mousebind mousebinds[] = {
	{LOGO, BTN_LEFT, GRAB_MOVE},
	{LOGO, BTN_RIGHT, GRAB_RESIZE},
};
const size_t mousebinds_len = LEN(mousebinds);

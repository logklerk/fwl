/* [SERING DIUBAH] environment dan program yang dijalankan saat mulai */
#include "config.h"

const struct envvar session_env[] = {
	{"XDG_CURRENT_DESKTOP", "KDE"},
	{"XDG_SESSION_DESKTOP", "KDE"},
	{"QT_QPA_PLATFORMTHEME", "KDE"},
	{"QT_QPA_PLATFORM", "wayland;xcb"},
	{"QT_AUTO_SCREEN_SCALE_FACTOR", "1"},
	{"QT_ENABLE_HIGHDPI_SCALING", "1"},
};
const size_t session_env_len = LEN(session_env);

/* sekali saat fwm mulai */
const char *const startup_cmds[] = {
	"dbus-update-activation-environment --systemd WAYLAND_DISPLAY XDG_CURRENT_DESKTOP",
};
const size_t startup_cmds_len = LEN(startup_cmds);

/* saat mulai dan setiap Super+R */
const char *const AUTOSTART_CMD = "f=\"$HOME/.config/fwm/autostart\"; [ -f \"$f\" ] && . \"$f\"";

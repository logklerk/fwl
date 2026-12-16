/* [SERING DIUBAH] aturan window per aplikasi: {app_id, judul, lebar, tinggi, x, y, tags} */
#include "config.h"

const int DEFAULT_W = 681, DEFAULT_H = 374, DEFAULT_X = 342, DEFAULT_Y = 200;

const struct rule rules[] = { /* -1 = tidak diubah */
	{"obsidian", NULL, 1366, 740, 0, 28, 1},
	{"firefox", NULL, 1366, 740, 0, 28, 2},
	{"chromium-browser", NULL, 1366, 740, 0, 28, 2},
	{"org.kde.dolphin", NULL, 1366, 740, 0, 28, 4},
	{"geeqie", NULL, 1366, 740, 0, 28, 4},
	{"org.kde.krita", NULL, 1366, 740, 0, 28, 8},
	{"com.obsproject.Studio", NULL, 1366, 740, 0, 28, 32},
	{"alacritty", "centered-term", 683, 742, 341, 0, 0},
	{"alacritty", "full-term", 1355, 740, 0, 28, 0},
};
const size_t rules_len = LEN(rules);

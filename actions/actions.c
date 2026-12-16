/* [KADANG DIUBAH] isi aksi keybinding. Menambah aksi baru:
 * 1) tambah nama di enum act (config/config.h)
 * 2) tambah case di run_action()
 * 3) pakai di config/keybinds.c */
#include <stdlib.h>
#include <unistd.h>
#include "../core/server.h"

void spawn(const char *cmd) {
	if (fork() == 0) {
		setsid();
		execl("/bin/sh", "sh", "-c", cmd, (char *)NULL);
		_exit(127);
	}
}

static int clamp(int v, int lo, int hi) { return v > hi ? (hi > lo ? hi : lo) : v < lo ? lo : v; }

static void move_by(struct view *v, int dx, int dy) {
	int bw = BORDER_WIDTH;
	view_place(v, clamp(v->x + dx, screen.x + bw, screen.x + screen.width - v->w - bw),
		clamp(v->y + dy, screen.y + bw, screen.y + screen.height - v->h - bw), v->w, v->h);
}

/* window terdekat pada arah (ax, ay) */
static void focus_direction(struct view *v, int ax, int ay) {
	struct view *o, *best = NULL;
	int score = 1 << 30;
	wl_list_for_each(o, &views, link) {
		if (o == v || !view_visible(o)) continue;
		int dx = o->x + o->w / 2 - v->x - v->w / 2, dy = o->y + o->h / 2 - v->y - v->h / 2;
		int along = dx * ax + dy * ay, across = abs(dx * ay) + abs(dy * ax);
		if (along > 0 && along + 2 * across < score) score = along + 2 * across, best = o;
	}
	if (best) view_focus(best);
}

void run_action(const struct bind *k) {
	struct view *v = view_focused();
	int bw = BORDER_WIDTH;
	switch (k->act) {
	case SPAWN: spawn(k->cmd); return;
	case RELOAD: spawn(AUTOSTART_CMD); return;
	case TAGS: cur_tags = k->a; refresh(); return;
	default: break;
	}
	if (!v) return;
	switch (k->act) {
	case SEND: v->tags = k->a; refresh(); break;
	case FOLLOW: v->tags = cur_tags = k->a; view_focus(v); break;
	case CLOSE: wlr_xdg_toplevel_send_close(v->top); break;
	case FULL: view_set_full(v, !v->full); refresh(); break;
	case FOCUS: focus_direction(v, k->a, k->b); break;
	case MOVE: if (!v->full) move_by(v, k->a, k->b); break;
	case RESIZE: /* river: ukuran berubah dari tengah */
		if (!v->full) view_place(v, v->x - k->a / 2, v->y - k->b / 2, v->w + k->a, v->h + k->b);
		break;
	case SNAP:
		if (!v->full) view_place(v,
			k->a < 0 ? usable.x + bw : k->a > 0 ? usable.x + usable.width - v->w - bw : v->x,
			k->b < 0 ? usable.y + bw : k->b > 0 ? usable.y + usable.height - v->h - bw : v->y,
			v->w, v->h);
		break;
	case CENTER:
		if (!v->full) view_place(v, usable.x + (usable.width - v->w) / 2,
			usable.y + (usable.height - v->h) / 2, v->w, v->h);
		break;
	default: break; /* ZOOM, FLOAT: semua window float, sama seperti river */
	}
}

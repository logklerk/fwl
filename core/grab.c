/* [JARANG DIUBAH] geser / ubah ukuran window dengan pointer atau pena */
#include <wlr/util/edges.h>
#include "server.h"

static struct {
	struct view *view;
	enum grab_mode mode;
	uint32_t edges;
	bool swallow; /* tombol pemicu tidak pernah dikirim ke aplikasi */
	double cx, cy;
	int x, y, w, h;
} g;

bool grab_active(void) { return g.view != NULL; }

void grab_begin(struct view *v, enum grab_mode mode, uint32_t edges, bool swallow) {
	if (g.view || v->full || !v->mapped) return;
	if (mode == GRAB_RESIZE && !edges) /* pilih sudut terdekat */
		edges = (cursor->x < v->x + v->w / 2.0 ? WLR_EDGE_LEFT : WLR_EDGE_RIGHT) |
			(cursor->y < v->y + v->h / 2.0 ? WLR_EDGE_TOP : WLR_EDGE_BOTTOM);
	g.view = v, g.mode = mode, g.edges = edges, g.swallow = swallow;
	g.cx = cursor->x, g.cy = cursor->y;
	g.x = v->x, g.y = v->y, g.w = v->w, g.h = v->h;
	if (swallow) {
		wlr_seat_pointer_clear_focus(seat);
		wlr_cursor_set_xcursor(cursor, xcursor, mode == GRAB_MOVE ? "grabbing" : "se-resize");
	}
}

/* true = event tombol ditelan */
bool grab_button(uint32_t button, bool pressed) {
	bool swallow = g.swallow;
	if (!pressed) {
		g.view = NULL;
		if (swallow) cursor_moved(0);
	}
	return swallow;
}

void grab_motion(void) {
	int dx = cursor->x - g.cx, dy = cursor->y - g.cy;
	if (g.mode == GRAB_MOVE) {
		view_place(g.view, g.x + dx, g.y + dy, g.w, g.h);
		return;
	}
	int x = g.x, y = g.y, w = g.w, h = g.h;
	if (g.edges & WLR_EDGE_LEFT) w -= dx;
	if (g.edges & WLR_EDGE_RIGHT) w += dx;
	if (g.edges & WLR_EDGE_TOP) h -= dy;
	if (g.edges & WLR_EDGE_BOTTOM) h += dy;
	if (w < 50) w = 50;
	if (h < 50) h = 50;
	if (g.edges & WLR_EDGE_LEFT) x = g.x + g.w - w;
	if (g.edges & WLR_EDGE_TOP) y = g.y + g.h - h;
	view_place(g.view, x, y, w, h);
}

void grab_cancel(struct view *v) {
	if (g.view == v) g.view = NULL;
}

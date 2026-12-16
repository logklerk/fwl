/* [JARANG DIUBAH] graphic tablet (protokol tablet-v2). Pengaturan: config/input.c
 *
 * Aplikasi yang mendukung tablet (Krita, GIMP, dll) menerima tekanan, tilt, dst.
 * Aplikasi lain menerima pena sebagai mouse biasa. */
#include <math.h>
#include <string.h>
#include <wlr/types/wlr_tablet_pad.h>
#include <wlr/types/wlr_tablet_tool.h>
#include <wlr/types/wlr_tablet_v2.h>
#include "server.h"

struct tablet {
	struct wl_list link;
	struct wlr_tablet *wt;
	struct wlr_tablet_v2_tablet *v2;
	struct wl_listener axis, proximity, tip, button, destroy;
};
struct tool {
	struct wlr_tablet_v2_tablet_tool *v2;
	double ox, oy;  /* posisi surface saat ujung pena ditekan */
	uint32_t held;  /* tombol mouse emulasi yang ditahan (bitmask) */
	struct wl_listener set_cursor, destroy;
};
struct pad {
	struct wl_list link;
	struct wlr_tablet_v2_tablet_pad *v2;
	struct wlr_surface *surface;
	struct wl_listener button, ring, strip, destroy, surface_destroy;
};

static struct wlr_tablet_manager_v2 *manager;
static struct wl_list tablets, pads;
static struct tool *active; /* pena yang terakhir dipakai */

/* ---------- pemetaan ---------- */
void tablet_remap(void) {
	struct tablet *t;
	wl_list_for_each(t, &tablets, link)
		wlr_cursor_map_input_to_output(cursor, &t->wt->base, output_by_name(TABLET_OUTPUT));
}

/* koordinat tablet 0..1 -> koordinat layar 0..1 (NAN = sumbu tidak berubah) */
static void map_area(struct wlr_tablet *wt, double *x, double *y) {
	double ax = TABLET_AREA[0], ay = TABLET_AREA[1], aw = TABLET_AREA[2], ah = TABLET_AREA[3];
	struct wlr_output *o = output_by_name(TABLET_OUTPUT);
	if (TABLET_KEEP_ASPECT && o && wt->width_mm > 0 && wt->height_mm > 0) {
		int w, h;
		wlr_output_effective_resolution(o, &w, &h);
		double pad = (wt->width_mm * aw) / (wt->height_mm * ah), out = (double)w / h;
		if (pad > out) ax += aw * (1 - out / pad) / 2, aw *= out / pad;
		else ay += ah * (1 - pad / out) / 2, ah *= pad / out;
	}
	if (!isnan(*x)) {
		*x = fmin(fmax((*x - ax) / aw, 0), 1);
		if (TABLET_LEFT_HANDED) *x = 1 - *x;
	}
	if (!isnan(*y)) {
		*y = fmin(fmax((*y - ay) / ah, 0), 1);
		if (TABLET_LEFT_HANDED) *y = 1 - *y;
	}
}

/* ---------- tool (pena, penghapus, ...) ---------- */
static void tool_set_cursor(struct wl_listener *l, void *data) {
	struct tool *t = wl_container_of(l, t, set_cursor);
	struct wlr_tablet_v2_event_cursor *e = data;
	struct wlr_surface *s = t->v2->focused_surface;
	if (s && e->seat_client && wl_resource_get_client(s->resource) == e->seat_client->client)
		wlr_cursor_set_surface(cursor, e->surface, e->hotspot_x, e->hotspot_y);
}

static void release_emulated(struct tool *t, uint32_t time) {
	const uint32_t codes[] = {BTN_LEFT, STYLUS_EMULATE_1, STYLUS_EMULATE_2};
	for (int i = 0; i < 3; i++)
		if (t->held & (1u << i)) {
			t->held &= ~(1u << i);
			cursor_button(time, codes[i], false);
		}
	wlr_seat_pointer_notify_frame(seat);
}

static void tool_destroy(struct wl_listener *l, void *data) {
	struct tool *t = wl_container_of(l, t, destroy);
	release_emulated(t, 0);
	if (active == t) active = NULL;
	wl_list_remove(&t->set_cursor.link);
	wl_list_remove(&t->destroy.link);
	free(t); /* t->v2 dibersihkan oleh wlroots */
}

static struct tool *tool_get(struct wlr_tablet_tool *wt) {
	if (wt->data) return active = wt->data;
	struct tool *t = calloc(1, sizeof(*t));
	t->v2 = wlr_tablet_tool_create(manager, seat, wt);
	wt->data = t;
	LISTEN(t->v2->events.set_cursor, t->set_cursor, tool_set_cursor);
	LISTEN(wt->events.destroy, t->destroy, tool_destroy);
	return active = t;
}

static void tool_leave(struct tool *t) {
	if (!t->v2->focused_surface) return;
	wlr_tablet_v2_tablet_tool_notify_proximity_out(t->v2);
	wlr_cursor_set_xcursor(cursor, xcursor, "default");
}

static bool accepts_tablet(struct wlr_surface *s, struct tablet *tab) {
#if WLR_VERSION_MINOR >= 19
	return wlr_surface_accepts_tablet_v2(s, tab->v2);
#else
	return wlr_surface_accepts_tablet_v2(tab->v2, s);
#endif
}

/* Kirim posisi pena. true = ditangani lewat tablet-v2, false = emulasi mouse */
static bool tool_motion(struct tablet *tab, struct tool *t, uint32_t time) {
	struct wlr_surface *s = NULL;
	double sx = 0, sy = 0;
	if (!t->held && !seat->drag && !grab_active()) {
		if (t->v2->is_down && t->v2->focused_surface) {
			wlr_tablet_v2_tablet_tool_notify_motion(t->v2, cursor->x - t->ox, cursor->y - t->oy);
			return true;
		}
		s = surface_at(cursor->x, cursor->y, &sx, &sy);
	}
	if (!s || !accepts_tablet(s, tab)) {
		tool_leave(t);
		cursor_moved(time);
		wlr_seat_pointer_notify_frame(seat);
		return false;
	}
	if (t->v2->focused_surface != s) {
		wlr_seat_pointer_clear_focus(seat);
		wlr_tablet_v2_tablet_tool_notify_proximity_in(t->v2, tab->v2, s);
		struct view *v = view_from_surface(s);
		if (v) view_focus(v);
	}
	t->ox = cursor->x - sx, t->oy = cursor->y - sy;
	wlr_tablet_v2_tablet_tool_notify_motion(t->v2, sx, sy);
	return true;
}

static void move_to(struct tablet *tab, double x, double y) {
	map_area(tab->wt, &x, &y);
	wlr_cursor_warp_absolute(cursor, &tab->wt->base, x, y);
	dnd_motion();
}

static void on_axis(struct wl_listener *l, void *data) {
	struct tablet *tab = wl_container_of(l, tab, axis);
	struct wlr_tablet_tool_axis_event *e = data;
	struct tool *t = tool_get(e->tool);
	uint32_t a = e->updated_axes;
	if (a & (WLR_TABLET_TOOL_AXIS_X | WLR_TABLET_TOOL_AXIS_Y)) {
		/* mouse tablet bergerak relatif, pena absolut */
		if (e->tool->type == WLR_TABLET_TOOL_TYPE_MOUSE || e->tool->type == WLR_TABLET_TOOL_TYPE_LENS) {
			wlr_cursor_move(cursor, &tab->wt->base, e->dx, e->dy);
			dnd_motion();
		} else {
			move_to(tab, a & WLR_TABLET_TOOL_AXIS_X ? e->x : NAN, a & WLR_TABLET_TOOL_AXIS_Y ? e->y : NAN);
		}
		tool_motion(tab, t, e->time_msec);
	}
	if (!t->v2->focused_surface) return;
	if (a & WLR_TABLET_TOOL_AXIS_PRESSURE)
		wlr_tablet_v2_tablet_tool_notify_pressure(t->v2, pow(e->pressure, TABLET_PRESSURE_GAMMA));
	if (a & WLR_TABLET_TOOL_AXIS_DISTANCE)
		wlr_tablet_v2_tablet_tool_notify_distance(t->v2, e->distance);
	if (a & (WLR_TABLET_TOOL_AXIS_TILT_X | WLR_TABLET_TOOL_AXIS_TILT_Y))
		wlr_tablet_v2_tablet_tool_notify_tilt(t->v2, e->tilt_x, e->tilt_y);
	if (a & WLR_TABLET_TOOL_AXIS_ROTATION)
		wlr_tablet_v2_tablet_tool_notify_rotation(t->v2, e->rotation);
	if (a & WLR_TABLET_TOOL_AXIS_SLIDER)
		wlr_tablet_v2_tablet_tool_notify_slider(t->v2, e->slider);
	if (a & WLR_TABLET_TOOL_AXIS_WHEEL)
		wlr_tablet_v2_tablet_tool_notify_wheel(t->v2, e->wheel_delta, 0);
}

static void on_proximity(struct wl_listener *l, void *data) {
	struct tablet *tab = wl_container_of(l, tab, proximity);
	struct wlr_tablet_tool_proximity_event *e = data;
	struct tool *t = tool_get(e->tool);
	if (e->state == WLR_TABLET_TOOL_PROXIMITY_OUT) {
		release_emulated(t, e->time_msec);
		tool_leave(t);
		return;
	}
	move_to(tab, e->x, e->y);
	tool_motion(tab, t, e->time_msec);
}

static void emulate(struct tool *t, int bit, uint32_t code, uint32_t time, bool down) {
	if (down) t->held |= 1u << bit;
	else if (!(t->held & (1u << bit))) return;
	else t->held &= ~(1u << bit);
	cursor_button(time, code, down);
	wlr_seat_pointer_notify_frame(seat);
}

static void on_tip(struct wl_listener *l, void *data) {
	struct tablet *tab = wl_container_of(l, tab, tip);
	struct wlr_tablet_tool_tip_event *e = data;
	struct tool *t = tool_get(e->tool);
	if (e->state == WLR_TABLET_TOOL_TIP_UP) {
		if (t->held & 1) {
			emulate(t, 0, BTN_LEFT, e->time_msec, false);
		} else {
			wlr_tablet_v2_tablet_tool_notify_up(t->v2);
			tool_motion(tab, t, e->time_msec);
		}
		return;
	}
	/* Super (mousebind) + pena diperlakukan sebagai mouse */
	struct wlr_keyboard *k = wlr_seat_get_keyboard(seat);
	bool bound = false;
	uint32_t mods = k ? wlr_keyboard_get_modifiers(k) & (LOGO | SH | CT | AL) : 0;
	for (size_t i = 0; i < mousebinds_len; i++)
		bound |= mods && mousebinds[i].mod == mods && mousebinds[i].button == BTN_LEFT;
	if (!bound && !t->held && tool_motion(tab, t, e->time_msec)) {
		wlr_tablet_v2_tablet_tool_notify_down(t->v2);
		wlr_tablet_tool_v2_start_implicit_grab(t->v2);
		return;
	}
	if (bound) {
		tool_leave(t);
		cursor_moved(e->time_msec);
	}
	emulate(t, 0, BTN_LEFT, e->time_msec, true);
}

static void on_button(struct wl_listener *l, void *data) {
	struct tablet *tab = wl_container_of(l, tab, button);
	struct wlr_tablet_tool_button_event *e = data;
	struct tool *t = tool_get(e->tool);
	bool down = e->state == WLR_BUTTON_PRESSED;
	int bit = e->button == BTN_STYLUS ? 1 : 2;
	/* mis. tepat setelah drop: pena belum punya surface sampai bergerak */
	if (down && !t->held && !t->v2->focused_surface) tool_motion(tab, t, e->time_msec);
	if (t->v2->focused_surface && !(t->held & (1u << bit))) {
		wlr_tablet_v2_tablet_tool_notify_button(t->v2, e->button, (int)e->state);
		return;
	}
	if (e->button == BTN_STYLUS || e->button == BTN_STYLUS2)
		emulate(t, bit, bit == 1 ? STYLUS_EMULATE_1 : STYLUS_EMULATE_2, e->time_msec, down);
}

/* Drag and drop yang dimulai dengan pena dari aplikasi tablet-v2:
 * lepaskan pena dari aplikasi, lalu lanjutkan sebagai drag pointer. */
bool tablet_start_drag(struct wlr_drag *drag, uint32_t serial) {
	struct tool *t = active;
	if (!t || !t->v2->is_down || t->v2->down_serial != serial || !t->v2->focused_surface) return false;
	wlr_tablet_v2_tablet_tool_notify_up(t->v2);
	tool_leave(t);
	wlr_seat_start_pointer_drag(seat, drag, serial);
	t->held |= 1;
	wlr_seat_pointer_notify_button(seat, 0, BTN_LEFT, WL_POINTER_BUTTON_STATE_PRESSED);
	cursor_moved(0);
	wlr_seat_pointer_notify_frame(seat);
	return true;
}

static void tablet_destroy(struct wl_listener *l, void *data) {
	struct tablet *t = wl_container_of(l, t, destroy);
	struct wl_listener *ls[] = {&t->axis, &t->proximity, &t->tip, &t->button, &t->destroy};
	for (size_t i = 0; i < LEN(ls); i++) wl_list_remove(&ls[i]->link);
	wl_list_remove(&t->link);
	free(t);
}

void tablet_new(struct wlr_input_device *d) {
	struct tablet *t = calloc(1, sizeof(*t));
	t->wt = wlr_tablet_from_input_device(d);
	t->v2 = wlr_tablet_create(manager, seat, d);
	wl_list_insert(&tablets, &t->link);
	wlr_cursor_attach_input_device(cursor, d);
	LISTEN(t->wt->events.axis, t->axis, on_axis);
	LISTEN(t->wt->events.proximity, t->proximity, on_proximity);
	LISTEN(t->wt->events.tip, t->tip, on_tip);
	LISTEN(t->wt->events.button, t->button, on_button);
	LISTEN(d->events.destroy, t->destroy, tablet_destroy);
	tablet_remap();
}

/* ---------- pad (tombol, ring, strip pada badan tablet) ---------- */
static void pad_set_surface(struct pad *p, struct wlr_surface *s);
static void pad_surface_destroy(struct wl_listener *l, void *data) {
	struct pad *p = wl_container_of(l, p, surface_destroy);
	wl_list_remove(&p->surface_destroy.link);
	p->surface = NULL;
}
static void pad_set_surface(struct pad *p, struct wlr_surface *s) {
	if (p->surface == s) return;
	if (p->surface) {
		wlr_tablet_v2_tablet_pad_notify_leave(p->v2, p->surface);
		wl_list_remove(&p->surface_destroy.link);
		p->surface = NULL;
	}
	if (!s || wl_list_empty(&tablets)) return;
	struct tablet *t = wl_container_of(tablets.next, t, link);
	wlr_tablet_v2_tablet_pad_notify_enter(p->v2, t->v2, s);
	p->surface = s;
	LISTEN(s->events.destroy, p->surface_destroy, pad_surface_destroy);
}

void tablet_pad_focus(struct wlr_surface *s) {
	struct pad *p;
	wl_list_for_each(p, &pads, link) pad_set_surface(p, s);
}

static void on_pad_button(struct wl_listener *l, void *data) {
	struct pad *p = wl_container_of(l, p, button);
	struct wlr_tablet_pad_button_event *e = data;
	for (size_t i = 0; i < padbinds_len; i++)
		if (padbinds[i].cmd && padbinds[i].button == e->button) {
			if (e->state == WLR_BUTTON_PRESSED) spawn(padbinds[i].cmd);
			return;
		}
	wlr_tablet_v2_tablet_pad_notify_button(p->v2, e->button, e->time_msec, (int)e->state);
}
static void on_ring(struct wl_listener *l, void *data) {
	struct pad *p = wl_container_of(l, p, ring);
	struct wlr_tablet_pad_ring_event *e = data;
	wlr_tablet_v2_tablet_pad_notify_ring(p->v2, e->ring, e->position,
		e->source == WLR_TABLET_PAD_RING_SOURCE_FINGER, e->time_msec);
}
static void on_strip(struct wl_listener *l, void *data) {
	struct pad *p = wl_container_of(l, p, strip);
	struct wlr_tablet_pad_strip_event *e = data;
	wlr_tablet_v2_tablet_pad_notify_strip(p->v2, e->strip, e->position,
		e->source == WLR_TABLET_PAD_STRIP_SOURCE_FINGER, e->time_msec);
}
static void pad_destroy(struct wl_listener *l, void *data) {
	struct pad *p = wl_container_of(l, p, destroy);
	if (p->surface) wl_list_remove(&p->surface_destroy.link);
	struct wl_listener *ls[] = {&p->button, &p->ring, &p->strip, &p->destroy};
	for (size_t i = 0; i < LEN(ls); i++) wl_list_remove(&ls[i]->link);
	wl_list_remove(&p->link);
	free(p);
}

void tablet_pad_new(struct wlr_input_device *d) {
	struct pad *p = calloc(1, sizeof(*p));
	struct wlr_tablet_pad *wp = wlr_tablet_pad_from_input_device(d);
	p->v2 = wlr_tablet_pad_create(manager, seat, d);
	wl_list_insert(&pads, &p->link);
	LISTEN(wp->events.button, p->button, on_pad_button);
	LISTEN(wp->events.ring, p->ring, on_ring);
	LISTEN(wp->events.strip, p->strip, on_strip);
	LISTEN(d->events.destroy, p->destroy, pad_destroy);
	pad_set_surface(p, seat->keyboard_state.focused_surface);
}

void tablet_init(void) {
	wl_list_init(&tablets);
	wl_list_init(&pads);
	manager = wlr_tablet_v2_create(dpy);
}

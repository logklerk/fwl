/* [JARANG DIUBAH] pointer: mouse, touchpad, dan emulasi dari pena */
#include <stdio.h>
#include <libinput.h>
#include <wlr/backend/libinput.h>
#include <wlr/types/wlr_pointer.h>
#include "server.h"

/* posisi surface yang sedang ditekan, untuk implicit grab */
static double origin_x, origin_y;

void pointer_new(struct wlr_input_device *d) {
	if (wlr_input_device_is_libinput(d)) {
		struct libinput_device *li = wlr_libinput_get_device_handle(d);
		if (libinput_device_config_scroll_has_natural_scroll(li))
			libinput_device_config_scroll_set_natural_scroll_enabled(li, TOUCHPAD_NATURAL_SCROLL);
		if (libinput_device_config_tap_get_finger_count(li)) {
			libinput_device_config_tap_set_enabled(li,
				TOUCHPAD_TAP ? LIBINPUT_CONFIG_TAP_ENABLED : LIBINPUT_CONFIG_TAP_DISABLED);
			libinput_device_config_tap_set_drag_enabled(li, LIBINPUT_CONFIG_DRAG_ENABLED);
			libinput_device_config_tap_set_drag_lock_enabled(li,
				TOUCHPAD_DRAG_LOCK ? LIBINPUT_CONFIG_DRAG_LOCK_ENABLED : LIBINPUT_CONFIG_DRAG_LOCK_DISABLED);
		}
	}
	wlr_cursor_attach_input_device(cursor, d);
}

void cursor_moved(uint32_t time) {
	dnd_motion();
	if (grab_active()) {
		grab_motion();
		return;
	}
	bool dragging = seat->drag != NULL;
	/* selama tombol ditahan (bukan drag-and-drop), surface asal tetap menerima gerakan */
	if (!dragging && seat->pointer_state.button_count && seat->pointer_state.focused_surface) {
		wlr_seat_pointer_notify_motion(seat, time, cursor->x - origin_x, cursor->y - origin_y);
		return;
	}
	double sx, sy;
	struct wlr_surface *s = surface_at(cursor->x, cursor->y, &sx, &sy);
	if (!s) {
		wlr_cursor_set_xcursor(cursor, xcursor, "default");
		wlr_seat_pointer_clear_focus(seat);
		return;
	}
	origin_x = cursor->x - sx, origin_y = cursor->y - sy;
	bool entered = seat->pointer_state.focused_surface != s;
	wlr_seat_pointer_notify_enter(seat, s, sx, sy);
	wlr_seat_pointer_notify_motion(seat, time, sx, sy);
	if (!entered || dragging || seat->pointer_state.button_count) return;
	struct view *v = view_from_surface(s); /* focus-follows-cursor */
	if (v) view_focus(v);
}

void cursor_button(uint32_t time, uint32_t button, bool pressed) {
	if (grab_active() && grab_button(button, pressed)) return;
	struct wlr_keyboard *k = wlr_seat_get_keyboard(seat);
	if (pressed && k && !seat->drag && !seat->pointer_state.button_count) {
		uint32_t mods = wlr_keyboard_get_modifiers(k) & (LOGO | SH | CT | AL);
		double sx, sy;
		struct view *v = view_from_surface(surface_at(cursor->x, cursor->y, &sx, &sy));
		for (size_t i = 0; v && !v->full && i < mousebinds_len; i++)
			if (mousebinds[i].mod == mods && mousebinds[i].button == button) {
				view_focus(v);
				grab_begin(v, mousebinds[i].mode, 0, true);
				return;
			}
	}
	wlr_seat_pointer_notify_button(seat, time, button,
		pressed ? WL_POINTER_BUTTON_STATE_PRESSED : WL_POINTER_BUTTON_STATE_RELEASED);
	/* setelah dilepas, perbarui surface di bawah kursor */
	if (!pressed && !seat->pointer_state.button_count) cursor_moved(time);
}

static void motion(struct wl_listener *l, void *data) {
	struct wlr_pointer_motion_event *e = data;
	wlr_cursor_move(cursor, &e->pointer->base, e->delta_x, e->delta_y);
	cursor_moved(e->time_msec);
}
static void motion_abs(struct wl_listener *l, void *data) {
	struct wlr_pointer_motion_absolute_event *e = data;
	wlr_cursor_warp_absolute(cursor, &e->pointer->base, e->x, e->y);
	cursor_moved(e->time_msec);
}
static void button(struct wl_listener *l, void *data) {
	struct wlr_pointer_button_event *e = data;
	cursor_button(e->time_msec, e->button, e->state);
}
static void axis(struct wl_listener *l, void *data) {
	struct wlr_pointer_axis_event *e = data;
	wlr_seat_pointer_notify_axis(seat, e->time_msec, e->orientation, e->delta, e->delta_discrete, e->source
#if WLR_VERSION_MINOR >= 18
		, e->relative_direction
#endif
	);
}
static void frame(struct wl_listener *l, void *data) { wlr_seat_pointer_notify_frame(seat); }
static void req_cursor(struct wl_listener *l, void *data) {
	struct wlr_seat_pointer_request_set_cursor_event *e = data;
	if (seat->pointer_state.focused_client == e->seat_client)
		wlr_cursor_set_surface(cursor, e->surface, e->hotspot_x, e->hotspot_y);
}

void cursor_init(void) {
	cursor = wlr_cursor_create();
	wlr_cursor_attach_output_layout(cursor, olayout);
	char size[16];
	snprintf(size, sizeof(size), "%d", CURSOR_SIZE);
	setenv("XCURSOR_THEME", CURSOR_THEME, 1);
	setenv("XCURSOR_SIZE", size, 1);
	xcursor = wlr_xcursor_manager_create(CURSOR_THEME, CURSOR_SIZE);

	static struct wl_listener l[6];
	LISTEN(cursor->events.motion, l[0], motion);
	LISTEN(cursor->events.motion_absolute, l[1], motion_abs);
	LISTEN(cursor->events.button, l[2], button);
	LISTEN(cursor->events.axis, l[3], axis);
	LISTEN(cursor->events.frame, l[4], frame);
	LISTEN(seat->events.request_set_cursor, l[5], req_cursor);
}

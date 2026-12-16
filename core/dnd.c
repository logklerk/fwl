/* [JARANG DIUBAH] drag and drop antar aplikasi (wl_data_device) */
#include "server.h"

static struct wl_listener drag_end;

static void req_start_drag(struct wl_listener *l, void *data) {
	struct wlr_seat_request_start_drag_event *e = data;
	if (wlr_seat_validate_pointer_grab_serial(seat, e->origin, e->serial))
		wlr_seat_start_pointer_drag(seat, e->drag, e->serial);
	else if (!tablet_start_drag(e->drag, e->serial) && e->drag->source)
		wlr_data_source_destroy(e->drag->source); /* serial tidak sah */
}

static void on_drag_end(struct wl_listener *l, void *data) {
	wl_list_remove(&drag_end.link);
	wlr_cursor_set_xcursor(cursor, xcursor, "default");
	wlr_seat_pointer_clear_focus(seat);
	refresh();
}

static void on_start_drag(struct wl_listener *l, void *data) {
	struct wlr_drag *drag = data;
	LISTEN(drag->events.destroy, drag_end, on_drag_end);
	/* node ikon dihapus sendiri oleh wlroots saat ikon hilang */
	if (drag->icon) wlr_scene_drag_icon_create(drag_layer, drag->icon);
	dnd_motion();
}

void dnd_motion(void) {
	wlr_scene_node_set_position(&drag_layer->node, cursor->x, cursor->y);
}

void dnd_init(void) {
	static struct wl_listener req, start;
	LISTEN(seat->events.request_start_drag, req, req_start_drag);
	LISTEN(seat->events.start_drag, start, on_start_drag);
}

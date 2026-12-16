/* [JARANG DIUBAH] perangkat baru dan clipboard */
#include <wlr/types/wlr_primary_selection.h>
#include "server.h"

static void new_input(struct wl_listener *l, void *data) {
	struct wlr_input_device *d = data;
	switch (d->type) {
	case WLR_INPUT_DEVICE_KEYBOARD: keyboard_new(d); break;
	case WLR_INPUT_DEVICE_POINTER: pointer_new(d); break;
#if WLR_VERSION_MINOR >= 18
	case WLR_INPUT_DEVICE_TABLET: tablet_new(d); break;
#else
	case WLR_INPUT_DEVICE_TABLET_TOOL: tablet_new(d); break;
#endif
	case WLR_INPUT_DEVICE_TABLET_PAD: tablet_pad_new(d); break;
	default: break;
	}
	wlr_seat_set_capabilities(seat, WL_SEAT_CAPABILITY_POINTER | WL_SEAT_CAPABILITY_KEYBOARD);
}
static void req_selection(struct wl_listener *l, void *data) {
	struct wlr_seat_request_set_selection_event *e = data;
	wlr_seat_set_selection(seat, e->source, e->serial);
}
static void req_primary(struct wl_listener *l, void *data) {
	struct wlr_seat_request_set_primary_selection_event *e = data;
	wlr_seat_set_primary_selection(seat, e->source, e->serial);
}

void input_init(void) {
	static struct wl_listener in, sel, prim;
	LISTEN(backend->events.new_input, in, new_input);
	LISTEN(seat->events.request_set_selection, sel, req_selection);
	LISTEN(seat->events.request_set_primary_selection, prim, req_primary);
}

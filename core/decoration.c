/* [JARANG DIUBAH] */
#include <wlr/types/wlr_xdg_decoration_v1.h>
#include "server.h"

/* paksa server-side decoration (tanpa titlebar) */
struct deco { struct wlr_xdg_toplevel_decoration_v1 *d; struct wl_listener mode, commit, destroy; };
static void deco_apply(struct deco *d) {
	if (d->d->toplevel->base->initialized)
		wlr_xdg_toplevel_decoration_v1_set_mode(d->d, WLR_XDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE);
}
static void deco_mode(struct wl_listener *l, void *data) {
	struct deco *d = wl_container_of(l, d, mode);
	deco_apply(d);
}
static void deco_commit(struct wl_listener *l, void *data) {
	struct deco *d = wl_container_of(l, d, commit);
#if WLR_VERSION_MINOR >= 18
	if (d->d->toplevel->base->initial_commit) deco_apply(d);
#endif
}
static void deco_destroy(struct wl_listener *l, void *data) {
	struct deco *d = wl_container_of(l, d, destroy);
	wl_list_remove(&d->mode.link);
	wl_list_remove(&d->commit.link);
	wl_list_remove(&d->destroy.link);
	free(d);
}
static void new_deco(struct wl_listener *l, void *data) {
	struct deco *d = calloc(1, sizeof(*d));
	d->d = data;
	LISTEN(d->d->events.request_mode, d->mode, deco_mode);
	LISTEN(d->d->toplevel->base->surface->events.commit, d->commit, deco_commit);
	LISTEN(d->d->events.destroy, d->destroy, deco_destroy);
	deco_apply(d);
}


void decoration_init(void) {
	static struct wl_listener l;
	struct wlr_xdg_decoration_manager_v1 *dm = wlr_xdg_decoration_manager_v1_create(dpy);
	LISTEN(dm->events.new_toplevel_decoration, l, new_deco);
}

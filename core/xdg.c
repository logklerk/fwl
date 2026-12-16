/* [JARANG DIUBAH] xdg-shell: toplevel dan popup */
#include "server.h"

struct popup { struct wlr_xdg_popup *p; struct wl_listener commit, destroy; };
static void popup_commit(struct wl_listener *l, void *data) {
	struct popup *p = wl_container_of(l, p, commit);
#if WLR_VERSION_MINOR >= 18
	if (p->p->base->initial_commit) wlr_xdg_surface_schedule_configure(p->p->base);
#endif
}
static void popup_destroy(struct wl_listener *l, void *data) {
	struct popup *p = wl_container_of(l, p, destroy);
	wl_list_remove(&p->commit.link);
	wl_list_remove(&p->destroy.link);
	free(p);
}
static void new_popup(struct wlr_xdg_popup *xp) {
	struct wlr_scene_tree *parent = NULL;
	struct wlr_xdg_surface *x = xp->parent ? wlr_xdg_surface_try_from_wlr_surface(xp->parent) : NULL;
	if (x) parent = x->data;
	if (parent) xp->base->data = wlr_scene_xdg_surface_create(parent, xp->base);
	struct popup *p = calloc(1, sizeof(*p));
	p->p = xp;
	LISTEN(xp->base->surface->events.commit, p->commit, popup_commit);
	
#if WLR_VERSION_MINOR >= 18
	LISTEN(xp->events.destroy, p->destroy, popup_destroy);
#else
	LISTEN(xp->base->events.destroy, p->destroy, popup_destroy);
#endif

}

#if WLR_VERSION_MINOR >= 18
static void on_toplevel(struct wl_listener *l, void *data) { view_new(data); }
static void on_popup(struct wl_listener *l, void *data) { new_popup(data); }
#else
static void on_surface(struct wl_listener *l, void *data) {
	struct wlr_xdg_surface *x = data;
	if (x->role == WLR_XDG_SURFACE_ROLE_TOPLEVEL) view_new(x->toplevel);
	else if (x->role == WLR_XDG_SURFACE_ROLE_POPUP) new_popup(x->popup);
}
#endif


void xdg_init(void) {
	struct wlr_xdg_shell *shell = wlr_xdg_shell_create(dpy, 3);
#if WLR_VERSION_MINOR >= 18
	static struct wl_listener top, popup;
	LISTEN(shell->events.new_toplevel, top, on_toplevel);
	LISTEN(shell->events.new_popup, popup, on_popup);
#else
	static struct wl_listener surface;
	LISTEN(shell->events.new_surface, surface, on_surface);
#endif
}

/* [JARANG DIUBAH] layer shell (waybar, fuzzel, dll) */
#include "server.h"

static struct wl_list panels;
static struct layer *kbd_layer;

struct layer *layer_keyboard_focus(void) { return kbd_layer; }

void arrange(void) {
	if (!primary) return;
	wlr_output_layout_get_box(olayout, primary, &screen);
	usable = screen;
	struct layer *p;
	for (int excl = 1; excl >= 0; excl--)
		wl_list_for_each(p, &panels, link) {
#if WLR_VERSION_MINOR >= 18
			if (!p->ls->initialized) continue;
#endif
			if ((p->ls->current.exclusive_zone > 0) == excl)
				wlr_scene_layer_surface_v1_configure(p->scene, &screen, &usable);
		}
	tablet_remap();
}
static void layer_commit(struct wl_listener *l, void *data) {
	struct layer *p = wl_container_of(l, p, commit);
	bool first = false;
#if WLR_VERSION_MINOR >= 18
	first = p->ls->initial_commit;
#endif
	if (first || p->ls->current.committed || p->mapped != p->ls->surface->mapped) {
		p->mapped = p->ls->surface->mapped;
		arrange();
	}
}
static void layer_map(struct wl_listener *l, void *data) {
	struct layer *p = wl_container_of(l, p, map);
	arrange();
	if (p->ls->current.keyboard_interactive) kbd_layer = p, refresh();
}
static void layer_unmap(struct wl_listener *l, void *data) {
	struct layer *p = wl_container_of(l, p, unmap);
	if (kbd_layer == p) kbd_layer = NULL, refresh();
}
static void layer_destroy(struct wl_listener *l, void *data) {
	struct layer *p = wl_container_of(l, p, destroy);
	if (kbd_layer == p) kbd_layer = NULL;
	struct wl_listener *ls[] = {&p->map, &p->unmap, &p->commit, &p->destroy, &p->popup};
	for (size_t i = 0; i < LEN(ls); i++) wl_list_remove(&ls[i]->link);
	wl_list_remove(&p->link);
	free(p);
	arrange();
}
/* menu milik panel (waybar dll) */
static void layer_popup(struct wl_listener *l, void *data) {
	struct layer *p = wl_container_of(l, p, popup);
	struct wlr_xdg_popup *xp = data;
	xp->base->data = wlr_scene_xdg_surface_create(p->scene->tree, xp->base);
}
static void new_layer(struct wl_listener *l, void *data) {
	struct wlr_layer_surface_v1 *ls = data;
	static const int map[] = {L_BG, L_BOTTOM, L_TOP, L_OVERLAY};
	if (!ls->output) ls->output = primary;
	if (!ls->output) {
		wlr_layer_surface_v1_destroy(ls);
		return;
	}
	struct layer *p = calloc(1, sizeof(*p));
	p->ls = ls;
	p->scene = wlr_scene_layer_surface_v1_create(layers[map[ls->pending.layer]], ls);
	ls->data = p->scene->tree;
	wl_list_insert(&panels, &p->link);
	LISTEN(ls->surface->events.map, p->map, layer_map);
	LISTEN(ls->surface->events.unmap, p->unmap, layer_unmap);
	LISTEN(ls->surface->events.commit, p->commit, layer_commit);
	LISTEN(ls->events.destroy, p->destroy, layer_destroy);
	LISTEN(ls->events.new_popup, p->popup, layer_popup);
}


void layer_init(void) {
	static struct wl_listener l;
	wl_list_init(&panels);
	struct wlr_layer_shell_v1 *shell = wlr_layer_shell_v1_create(dpy, 4);
	LISTEN(shell->events.new_surface, l, new_layer);
}

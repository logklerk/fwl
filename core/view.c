/* [JARANG DIUBAH] siklus hidup window, fokus, border */
#include <string.h>
#include <strings.h>
#include "server.h"

struct wl_list views;
uint32_t cur_tags = 1;

bool view_visible(struct view *v) { return v->mapped && (v->tags & cur_tags); }

struct view *view_focused(void) {
	struct view *v;
	wl_list_for_each(v, &views, link)
		if (view_visible(v)) return v;
	return NULL;
}

static void draw(struct view *v) {
	int b = v->full ? 0 : BORDER_WIDTH, b_w = BORDER_WIDTH;
	struct wlr_box g = v->top->base->current.geometry;
	int w = g.width, h = g.height;
	wlr_scene_node_set_position(&v->tree->node, v->x, v->y);
	for (int i = 0; i < 4; i++) wlr_scene_node_set_enabled(&v->border[i]->node, b > 0);
	wlr_scene_rect_set_size(v->border[0], w + 2 * b_w, b_w);
	wlr_scene_rect_set_size(v->border[1], w + 2 * b_w, b_w);
	wlr_scene_rect_set_size(v->border[2], b_w, h);
	wlr_scene_rect_set_size(v->border[3], b_w, h);
	wlr_scene_node_set_position(&v->border[0]->node, -b_w, -b_w);
	wlr_scene_node_set_position(&v->border[1]->node, -b_w, h);
	wlr_scene_node_set_position(&v->border[2]->node, -b_w, 0);
	wlr_scene_node_set_position(&v->border[3]->node, w, 0);
}

/* dipanggil setiap kali fokus, tag, atau susunan berubah */
void refresh(void) {
	struct view *v, *f = view_focused();
	wl_list_for_each(v, &views, link) {
		if (!v->mapped) continue;
		wlr_scene_node_set_enabled(&v->tree->node, view_visible(v));
		for (int i = 0; i < 4; i++) wlr_scene_rect_set_color(v->border[i], v == f ? FOCUSED : UNFOCUSED);
		wlr_xdg_toplevel_set_activated(v->top, v == f);
	}
	if (f) wlr_scene_node_raise_to_top(&f->tree->node);
	struct layer *k = layer_keyboard_focus();
	struct wlr_surface *s = k ? k->ls->surface : f ? f->top->base->surface : NULL;
	keyboard_enter(s);
	tablet_pad_focus(s);
}

void view_focus(struct view *v) {
	wl_list_remove(&v->link);
	wl_list_insert(&views, &v->link);
	refresh();
}

void view_place(struct view *v, int x, int y, int w, int h) {
	v->x = x, v->y = y, v->w = w > 50 ? w : 50, v->h = h > 50 ? h : 50;
	wlr_xdg_toplevel_set_size(v->top, v->w, v->h);
	draw(v);
}

void view_set_full(struct view *v, bool on) {
	if (v->full == on) return;
	v->full = on;
	wlr_xdg_toplevel_set_fullscreen(v->top, on);
	wlr_scene_node_reparent(&v->tree->node, layers[on ? L_FULL : L_VIEW]);
	if (on) {
		v->sx = v->x, v->sy = v->y, v->sw = v->w, v->sh = v->h;
		view_place(v, screen.x, screen.y, screen.width, screen.height);
	} else view_place(v, v->sx, v->sy, v->sw, v->sh);
}

static void view_map(struct wl_listener *l, void *data) {
	struct view *v = wl_container_of(l, v, map);
	const char *app = v->top->app_id ? v->top->app_id : "", *title = v->top->title ? v->top->title : "";
	int w = DEFAULT_W, h = DEFAULT_H, x = DEFAULT_X, y = DEFAULT_Y;
	v->tags = cur_tags;
	for (size_t i = 0; i < rules_len; i++) {
		const struct rule *r = &rules[i];
		/* tanpa beda huruf besar: alacritty memakai "Alacritty" */
		if (strcasecmp(r->app, app) || (r->title && strcmp(r->title, title))) continue;
		w = r->w, h = r->h, x = r->x, y = r->y;
		if (r->tags) v->tags = r->tags;
	}
	if (v->top->parent) { /* dialog: ukuran asli, di tengah */
		struct wlr_box g;
		g = v->top->base->current.geometry;
		w = g.width, h = g.height;
		x = (screen.width - w) / 2, y = (screen.height - h) / 2;
	}
	v->mapped = true;
	view_place(v, screen.x + x, screen.y + y, w, h);
	view_focus(v);
}
static void view_unmap(struct wl_listener *l, void *data) {
	struct view *v = wl_container_of(l, v, unmap);
	v->mapped = false;
	grab_cancel(v);
	wlr_scene_node_set_enabled(&v->tree->node, false);
	refresh();
}
static void view_commit(struct wl_listener *l, void *data) {
	struct view *v = wl_container_of(l, v, commit);
#if WLR_VERSION_MINOR >= 18
	if (v->top->base->initial_commit) wlr_xdg_toplevel_set_size(v->top, 0, 0);
#endif
	if (v->mapped) draw(v);
}
static void view_req_full(struct wl_listener *l, void *data) {
	struct view *v = wl_container_of(l, v, req_full);
	if (v->mapped) view_set_full(v, v->top->requested.fullscreen), refresh();
}
/* drag titlebar / tepi milik aplikasi (CSD) */
static void view_req_move(struct wl_listener *l, void *data) {
	struct view *v = wl_container_of(l, v, req_move);
	struct wlr_xdg_toplevel_move_event *e = data;
	if (wlr_seat_validate_pointer_grab_serial(seat, v->top->base->surface, e->serial))
		grab_begin(v, GRAB_MOVE, 0, false);
}
static void view_req_resize(struct wl_listener *l, void *data) {
	struct view *v = wl_container_of(l, v, req_resize);
	struct wlr_xdg_toplevel_resize_event *e = data;
	if (wlr_seat_validate_pointer_grab_serial(seat, v->top->base->surface, e->serial))
		grab_begin(v, GRAB_RESIZE, e->edges, false);
}
static void on_destroy(struct wl_listener *l, void *data) {
	struct view *v = wl_container_of(l, v, destroy);
	struct wl_listener *ls[] = {&v->map, &v->unmap, &v->commit, &v->destroy, &v->req_full, &v->req_move, &v->req_resize};
	for (size_t i = 0; i < LEN(ls); i++) wl_list_remove(&ls[i]->link);
	grab_cancel(v);
	wl_list_remove(&v->link);
	wlr_scene_node_destroy(&v->tree->node);
	free(v);
}

void view_new(struct wlr_xdg_toplevel *top) {
	struct view *v = calloc(1, sizeof(*v));
	v->top = top;
	v->tree = wlr_scene_tree_create(layers[L_VIEW]);
	for (int i = 0; i < 4; i++) v->border[i] = wlr_scene_rect_create(v->tree, 0, 0, UNFOCUSED);
	v->surf = wlr_scene_xdg_surface_create(v->tree, top->base);
	top->base->data = v->surf;
	wlr_scene_node_set_enabled(&v->tree->node, false);
	wl_list_insert(&views, &v->link);
	LISTEN(top->base->surface->events.map, v->map, view_map);
	LISTEN(top->base->surface->events.unmap, v->unmap, view_unmap);
	LISTEN(top->base->surface->events.commit, v->commit, view_commit);
	
#if WLR_VERSION_MINOR >= 18
	LISTEN(top->events.destroy, v->destroy, on_destroy);
#else
	LISTEN(top->base->events.destroy, v->destroy, on_destroy);
#endif

	LISTEN(top->events.request_fullscreen, v->req_full, view_req_full);
	LISTEN(top->events.request_move, v->req_move, view_req_move);
	LISTEN(top->events.request_resize, v->req_resize, view_req_resize);
}


struct view *view_from_surface(struct wlr_surface *s) {
	struct view *v;
	if (!s) return NULL;
	s = wlr_surface_get_root_surface(s);
	wl_list_for_each(v, &views, link)
		if (view_visible(v) && v->top->base->surface == s) return v;
	return NULL;
}

struct wlr_surface *surface_at(double lx, double ly, double *sx, double *sy) {
	struct wlr_scene_node *n = wlr_scene_node_at(&content->node, lx, ly, sx, sy);
	if (!n || n->type != WLR_SCENE_NODE_BUFFER) return NULL;
	struct wlr_scene_surface *ss = wlr_scene_surface_try_from_buffer(wlr_scene_buffer_from_node(n));
	return ss ? ss->surface : NULL;
}

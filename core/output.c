/* [JARANG DIUBAH] monitor */
#include <string.h>
#include <time.h>
#include "server.h"

struct wlr_output *primary;
struct wlr_box screen, usable;
struct wl_list outputs;

struct wlr_output *output_by_name(const char *name) {
	struct output *o;
	if (name)
		wl_list_for_each(o, &outputs, link)
			if (!strcmp(o->o->name, name)) return o->o;
	return primary;
}

static void out_frame(struct wl_listener *l, void *data) {
	struct output *o = wl_container_of(l, o, frame);
	struct wlr_scene_output *so = wlr_scene_get_scene_output(scene, o->o);
	wlr_scene_output_commit(so, NULL);
	struct timespec now;
	clock_gettime(CLOCK_MONOTONIC, &now);
	wlr_scene_output_send_frame_done(so, &now);
}
static void out_state(struct wl_listener *l, void *data) {
	struct output *o = wl_container_of(l, o, state);
	const struct wlr_output_event_request_state *e = data;
	wlr_output_commit_state(o->o, e->state);
	arrange();
}
static void out_destroy(struct wl_listener *l, void *data) {
	struct output *o = wl_container_of(l, o, destroy);
	wl_list_remove(&o->link);
	if (primary == o->o) { /* pindah ke layar lain bila ada */
		struct output *next;
		primary = NULL;
		wl_list_for_each(next, &outputs, link) { primary = next->o; break; }
	}
	wl_list_remove(&o->frame.link);
	wl_list_remove(&o->state.link);
	wl_list_remove(&o->destroy.link);
	free(o);
	arrange();
}
void new_output(struct wl_listener *l, void *data) {
	struct wlr_output *wo = data;
	wlr_output_init_render(wo, allocator, renderer);
	struct wlr_output_state st;
	wlr_output_state_init(&st);
	wlr_output_state_set_enabled(&st, true);
	struct wlr_output_mode *m = wlr_output_preferred_mode(wo);
	if (m) wlr_output_state_set_mode(&st, m);
	wlr_output_commit_state(wo, &st);
	wlr_output_state_finish(&st);
	struct output *o = calloc(1, sizeof(*o));
	o->o = wo;
	wl_list_insert(outputs.prev, &o->link);
	LISTEN(wo->events.frame, o->frame, out_frame);
	LISTEN(wo->events.request_state, o->state, out_state);
	LISTEN(wo->events.destroy, o->destroy, out_destroy);
	wlr_scene_output_layout_add_output(scene_layout,
		wlr_output_layout_add_auto(olayout, wo), wlr_scene_output_create(scene, wo));
	if (!primary) primary = wo;
	arrange();
}

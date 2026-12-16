/* fwm: floating Wayland compositor. wlroots 0.17 - 0.20 */
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <wlr/types/wlr_data_control_v1.h>
#include <wlr/types/wlr_primary_selection_v1.h>
#include <wlr/types/wlr_screencopy_v1.h>
#include <wlr/types/wlr_subcompositor.h>
#include <wlr/types/wlr_viewporter.h>
#include <wlr/types/wlr_xdg_output_v1.h>
#include "server.h"

struct wl_display *dpy;
struct wlr_backend *backend;
struct wlr_session *session;
struct wlr_renderer *renderer;
struct wlr_allocator *allocator;
struct wlr_scene *scene;
struct wlr_scene_tree *content, *layers[L_COUNT], *drag_layer;
struct wlr_scene_output_layout *scene_layout;
struct wlr_output_layout *olayout;
struct wlr_seat *seat;
struct wlr_cursor *cursor;
struct wlr_xcursor_manager *xcursor;

int main(int argc, char **argv) {
	if (argc > 1) {
		printf("fwm " FWM_VERSION "\n");
		return strcmp(argv[1], "-v") != 0;
	}
	signal(SIGCHLD, SIG_IGN);
	signal(SIGPIPE, SIG_IGN);
	wl_list_init(&views);
	wl_list_init(&outputs);
	dpy = wl_display_create();
#if WLR_VERSION_MINOR >= 18
	backend = wlr_backend_autocreate(wl_display_get_event_loop(dpy), &session);
#else
	backend = wlr_backend_autocreate(dpy, &session);
#endif
	if (!backend) return 1;
	renderer = wlr_renderer_autocreate(backend);
	if (!renderer) return 1;
	wlr_renderer_init_wl_display(renderer, dpy);
	allocator = wlr_allocator_autocreate(backend, renderer);
	wlr_compositor_create(dpy, 5, renderer);
	wlr_subcompositor_create(dpy);
	wlr_data_device_manager_create(dpy);
	wlr_primary_selection_v1_device_manager_create(dpy);
	wlr_data_control_manager_v1_create(dpy);
	wlr_screencopy_manager_v1_create(dpy);
	wlr_viewporter_create(dpy);
#if WLR_VERSION_MINOR >= 18
	olayout = wlr_output_layout_create(dpy);
#else
	olayout = wlr_output_layout_create();
#endif
	wlr_xdg_output_manager_v1_create(dpy, olayout);

	/* content = semua yang bisa diklik; drag_layer (ikon drag) di atasnya
	 * dan sengaja di luar content supaya tidak menghalangi hit-test */
	scene = wlr_scene_create();
	content = wlr_scene_tree_create(&scene->tree);
	for (int i = 0; i < L_COUNT; i++) layers[i] = wlr_scene_tree_create(content);
	drag_layer = wlr_scene_tree_create(&scene->tree);
	scene_layout = wlr_scene_attach_output_layout(scene, olayout);

	seat = wlr_seat_create(dpy, "seat0");
	cursor_init();
	input_init();
	dnd_init();
	tablet_init();
	xdg_init();
	layer_init();
	decoration_init();

	static struct wl_listener on_output;
	LISTEN(backend->events.new_output, on_output, new_output);

	const char *sock = wl_display_add_socket_auto(dpy);
	if (!sock || !wlr_backend_start(backend)) return 1;
	setenv("WAYLAND_DISPLAY", sock, 1);
	for (size_t i = 0; i < session_env_len; i++) setenv(session_env[i].name, session_env[i].value, 1);
	for (size_t i = 0; i < startup_cmds_len; i++) spawn(startup_cmds[i]);
	spawn(AUTOSTART_CMD);
	wl_display_run(dpy);
	wl_display_destroy_clients(dpy);
	wl_display_destroy(dpy);
	return 0;
}

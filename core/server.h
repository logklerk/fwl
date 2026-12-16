/* [JARANG DIUBAH] state bersama dan antarmuka antar modul */
#ifndef FWM_SERVER_H
#define FWM_SERVER_H
#include <stdlib.h>
#include <wayland-server-core.h>
#include <wlr/version.h>
#include <wlr/backend.h>
#include <wlr/backend/session.h>
#include <wlr/render/allocator.h>
#include <wlr/render/wlr_renderer.h>
#include <wlr/types/wlr_compositor.h>
#include <wlr/types/wlr_cursor.h>
#include <wlr/types/wlr_data_device.h>
#include <wlr/types/wlr_input_device.h>
#include <wlr/types/wlr_layer_shell_v1.h>
#include <wlr/types/wlr_output.h>
#include <wlr/types/wlr_output_layout.h>
#include <wlr/types/wlr_scene.h>
#include <wlr/types/wlr_seat.h>
#include <wlr/types/wlr_xcursor_manager.h>
#include <wlr/types/wlr_xdg_shell.h>
#include "../config/config.h"

#define LISTEN(sig, l, fn) ((l).notify = (fn), wl_signal_add(&(sig), &(l)))
enum { L_BG, L_BOTTOM, L_VIEW, L_TOP, L_FULL, L_OVERLAY, L_COUNT };

struct view {
	struct wl_list link; /* urutan fokus: depan = terbaru */
	struct wlr_xdg_toplevel *top;
	struct wlr_scene_tree *tree, *surf;
	struct wlr_scene_rect *border[4];
	int x, y, w, h, sx, sy, sw, sh; /* s* = simpanan sebelum fullscreen */
	uint32_t tags;
	bool mapped, full;
	struct wl_listener map, unmap, commit, destroy, req_full, req_move, req_resize;
};
struct layer {
	struct wl_list link;
	struct wlr_layer_surface_v1 *ls;
	struct wlr_scene_layer_surface_v1 *scene;
	bool mapped;
	struct wl_listener map, unmap, commit, destroy, popup;
};
struct output {
	struct wl_list link;
	struct wlr_output *o;
	struct wl_listener frame, state, destroy;
};

/* main.c */
extern struct wl_display *dpy;
extern struct wlr_backend *backend;
extern struct wlr_session *session;
extern struct wlr_renderer *renderer;
extern struct wlr_allocator *allocator;
extern struct wlr_scene *scene;
extern struct wlr_scene_tree *content, *layers[L_COUNT], *drag_layer;
extern struct wlr_scene_output_layout *scene_layout;
extern struct wlr_output_layout *olayout;
extern struct wlr_seat *seat;
extern struct wlr_cursor *cursor;
extern struct wlr_xcursor_manager *xcursor;

/* output.c */
extern struct wlr_output *primary;
extern struct wlr_box screen, usable;
extern struct wl_list outputs;
void new_output(struct wl_listener *l, void *data);
struct wlr_output *output_by_name(const char *name);

/* view.c */
extern struct wl_list views;
extern uint32_t cur_tags;
bool view_visible(struct view *v);
struct view *view_focused(void);
struct view *view_from_surface(struct wlr_surface *s);
void view_new(struct wlr_xdg_toplevel *top);
void view_focus(struct view *v);
void view_place(struct view *v, int x, int y, int w, int h);
void view_set_full(struct view *v, bool on);
void refresh(void);
struct wlr_surface *surface_at(double lx, double ly, double *sx, double *sy);

/* xdg.c, layer.c, decoration.c */
void xdg_init(void);
void layer_init(void);
void decoration_init(void);
void arrange(void);
struct layer *layer_keyboard_focus(void);

/* keyboard.c, input.c */
void keyboard_new(struct wlr_input_device *d);
void keyboard_enter(struct wlr_surface *s);
void input_init(void);

/* cursor.c */
void cursor_init(void);
void pointer_new(struct wlr_input_device *d);
void cursor_moved(uint32_t time);
void cursor_button(uint32_t time, uint32_t button, bool pressed);

/* grab.c: geser / ubah ukuran dengan pointer */
bool grab_active(void);
void grab_begin(struct view *v, enum grab_mode mode, uint32_t edges, bool swallow_release);
bool grab_button(uint32_t button, bool pressed);
void grab_motion(void);
void grab_cancel(struct view *v);

/* dnd.c */
void dnd_init(void);
void dnd_motion(void);

/* tablet.c */
void tablet_init(void);
void tablet_new(struct wlr_input_device *d);
void tablet_pad_new(struct wlr_input_device *d);
void tablet_pad_focus(struct wlr_surface *s);
void tablet_remap(void);
bool tablet_start_drag(struct wlr_drag *drag, uint32_t serial);

/* actions/actions.c */
void spawn(const char *cmd);
void run_action(const struct bind *k);
#endif

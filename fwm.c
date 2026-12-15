/* fwm: floating Wayland compositor, port of a river config. wlroots 0.17-0.19 */
#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>
#include <libinput.h>
#include <linux/input-event-codes.h>
#include <wayland-server-core.h>
#include <wlr/version.h>
#include <wlr/backend.h>
#include <wlr/backend/libinput.h>
#include <wlr/backend/session.h>
#include <wlr/render/allocator.h>
#include <wlr/render/wlr_renderer.h>
#include <wlr/types/wlr_compositor.h>
#include <wlr/types/wlr_cursor.h>
#include <wlr/types/wlr_data_control_v1.h>
#include <wlr/types/wlr_data_device.h>
#include <wlr/types/wlr_input_device.h>
#include <wlr/types/wlr_keyboard.h>
#include <wlr/types/wlr_layer_shell_v1.h>
#include <wlr/types/wlr_output.h>
#include <wlr/types/wlr_output_layout.h>
#include <wlr/types/wlr_primary_selection.h>
#include <wlr/types/wlr_pointer.h>
#include <wlr/types/wlr_primary_selection_v1.h>
#include <wlr/types/wlr_scene.h>
#include <wlr/types/wlr_screencopy_v1.h>
#include <wlr/types/wlr_seat.h>
#include <wlr/types/wlr_subcompositor.h>
#include <wlr/types/wlr_viewporter.h>
#include <wlr/types/wlr_xcursor_manager.h>
#include <wlr/types/wlr_xdg_decoration_v1.h>
#include <wlr/types/wlr_xdg_output_v1.h>
#include <wlr/types/wlr_xdg_shell.h>
#include <xkbcommon/xkbcommon.h>

#define BW 3
#define LEN(a) (sizeof(a) / sizeof((a)[0]))
#define LISTEN(sig, l, fn) ((l).notify = (fn), wl_signal_add(&(sig), &(l)))
enum { LOGO = WLR_MODIFIER_LOGO, SH = WLR_MODIFIER_SHIFT, CT = WLR_MODIFIER_CTRL, AL = WLR_MODIFIER_ALT };
enum { L_BG, L_BOTTOM, L_VIEW, L_TOP, L_FULL, L_OVERLAY, L_COUNT };

static const float FOCUSED[4] = {1.0f, 0x30 / 255.0f, 0, 1};
static const float UNFOCUSED[4] = {0x10 / 255.0f, 0x20 / 255.0f, 0x30 / 255.0f, 1};

struct rule { const char *app, *title; int w, h, x, y; uint32_t tags; };
static const struct rule rules[] = { /* -1 = tidak diubah */
	{"obsidian", NULL, 1366, 740, 0, 28, 1},
	{"firefox", NULL, 1366, 740, 0, 28, 2},
	{"chromium-browser", NULL, 1366, 740, 0, 28, 2},
	{"org.kde.dolphin", NULL, 1366, 740, 0, 28, 4},
	{"geeqie", NULL, 1366, 740, 0, 28, 4},
	{"org.kde.krita", NULL, 1366, 740, 0, 28, 8},
	{"com.obsproject.Studio", NULL, 1366, 740, 0, 28, 32},
	{"alacritty", "centered-term", 683, 742, 341, 0, 0},
	{"alacritty", "full-term", 1355, 740, 0, 28, 0},
};

struct view {
	struct wl_list link; /* urutan fokus: depan = terbaru */
	struct wlr_xdg_toplevel *top;
	struct wlr_scene_tree *tree, *surf;
	struct wlr_scene_rect *border[4];
	int x, y, w, h, sx, sy, sw, sh; /* s* = simpanan sebelum fullscreen */
	uint32_t tags;
	bool mapped, full;
	struct wl_listener map, unmap, commit, destroy, req_full;
};
struct layer {
	struct wl_list link;
	struct wlr_layer_surface_v1 *ls;
	struct wlr_scene_layer_surface_v1 *scene;
	bool mapped;
	struct wl_listener map, unmap, commit, destroy;
};
struct output {
	struct wlr_output *o;
	struct wl_listener frame, state, destroy;
};
struct keyboard {
	struct wlr_keyboard *k;
	struct wl_listener key, mods, destroy;
};

static struct wl_display *dpy;
static struct wlr_backend *backend;
static struct wlr_session *session;
static struct wlr_renderer *renderer;
static struct wlr_allocator *allocator;
static struct wlr_scene *scene;
static struct wlr_scene_tree *layers[L_COUNT];
static struct wlr_scene_output_layout *scene_layout;
static struct wlr_output_layout *olayout;
static struct wlr_output *primary;
static struct wlr_seat *seat;
static struct wlr_cursor *cursor;
static struct wlr_xcursor_manager *xcursor;
static struct wl_list views, panels;
static struct wlr_box screen, usable;
static struct layer *kbd_layer;
static uint32_t cur_tags = 1;

static void spawn(const char *cmd) {
	if (fork() == 0) {
		setsid();
		execl("/bin/sh", "sh", "-c", cmd, (char *)NULL);
		_exit(127);
	}
}

/* ---------- fokus & tata letak ---------- */
static bool visible(struct view *v) { return v->mapped && (v->tags & cur_tags); }

static struct view *focused(void) {
	struct view *v;
	wl_list_for_each(v, &views, link)
		if (visible(v)) return v;
	return NULL;
}

static void keyboard_enter(struct wlr_surface *s) {
	struct wlr_keyboard *k = wlr_seat_get_keyboard(seat);
	if (!s) wlr_seat_keyboard_notify_clear_focus(seat);
	else if (k) wlr_seat_keyboard_notify_enter(seat, s, k->keycodes, k->num_keycodes, &k->modifiers);
	else wlr_seat_keyboard_notify_enter(seat, s, NULL, 0, NULL);
}

static void draw(struct view *v) {
	int b = v->full ? 0 : BW;
	struct wlr_box g;
    g = v->top->base->current.geometry;
	int w = g.width, h = g.height;
	wlr_scene_node_set_position(&v->tree->node, v->x, v->y);
	for (int i = 0; i < 4; i++) wlr_scene_node_set_enabled(&v->border[i]->node, b > 0);
	wlr_scene_rect_set_size(v->border[0], w + 2 * BW, BW);
	wlr_scene_rect_set_size(v->border[1], w + 2 * BW, BW);
	wlr_scene_rect_set_size(v->border[2], BW, h);
	wlr_scene_rect_set_size(v->border[3], BW, h);
	wlr_scene_node_set_position(&v->border[0]->node, -BW, -BW);
	wlr_scene_node_set_position(&v->border[1]->node, -BW, h);
	wlr_scene_node_set_position(&v->border[2]->node, -BW, 0);
	wlr_scene_node_set_position(&v->border[3]->node, w, 0);
}

/* dipanggil setiap kali fokus, tag, atau susunan berubah */
static void refresh(void) {
	struct view *v, *f = focused();
	wl_list_for_each(v, &views, link) {
		if (!v->mapped) continue;
		wlr_scene_node_set_enabled(&v->tree->node, visible(v));
		for (int i = 0; i < 4; i++) wlr_scene_rect_set_color(v->border[i], v == f ? FOCUSED : UNFOCUSED);
		wlr_xdg_toplevel_set_activated(v->top, v == f);
	}
	if (f) wlr_scene_node_raise_to_top(&f->tree->node);
	keyboard_enter(kbd_layer ? kbd_layer->ls->surface : f ? f->top->base->surface : NULL);
}

static void focus(struct view *v) {
	wl_list_remove(&v->link);
	wl_list_insert(&views, &v->link);
	refresh();
}

static void place(struct view *v, int x, int y, int w, int h) {
	v->x = x, v->y = y, v->w = w > 50 ? w : 50, v->h = h > 50 ? h : 50;
	wlr_xdg_toplevel_set_size(v->top, v->w, v->h);
	draw(v);
}

static void set_full(struct view *v, bool on) {
	if (v->full == on) return;
	v->full = on;
	wlr_xdg_toplevel_set_fullscreen(v->top, on);
	wlr_scene_node_reparent(&v->tree->node, layers[on ? L_FULL : L_VIEW]);
	if (on) {
		v->sx = v->x, v->sy = v->y, v->sw = v->w, v->sh = v->h;
		place(v, screen.x, screen.y, screen.width, screen.height);
	} else place(v, v->sx, v->sy, v->sw, v->sh);
}

static int clamp(int v, int lo, int hi) { return v > hi ? (hi > lo ? hi : lo) : v < lo ? lo : v; }

static void move_by(struct view *v, int dx, int dy) {
	place(v, clamp(v->x + dx, screen.x + BW, screen.x + screen.width - v->w - BW),
		clamp(v->y + dy, screen.y + BW, screen.y + screen.height - v->h - BW), v->w, v->h);
}

/* ---------- aksi keybinding ---------- */
enum act { SPAWN, TAGS, SEND, FOLLOW, CLOSE, ZOOM, FULL, FLOAT, FOCUS, MOVE, RESIZE, SNAP, CENTER, RELOAD };
struct bind { uint32_t mod; xkb_keysym_t key; enum act act; int a, b; const char *cmd; };

#define S(m, k, c) {m, XKB_KEY_##k, SPAWN, 0, 0, c}
#define B(m, k, act, a, b) {m, XKB_KEY_##k, act, a, b, NULL}
#define DIRS(m, act, n) B(m, h, act, -(n), 0), B(m, j, act, 0, n), B(m, k, act, 0, -(n)), B(m, l, act, n, 0)
#define TAG(k, n) B(LOGO, k, TAGS, 1 << (n), 0), B(LOGO | SH, k, FOLLOW, 1 << (n), 0)

static const struct bind binds[] = {
	TAG(1, 0), TAG(2, 1), TAG(3, 2), TAG(4, 3), TAG(5, 4), TAG(6, 5), TAG(7, 6), TAG(8, 7), TAG(9, 8),
	B(LOGO, 0, TAGS, 512, 0), B(LOGO | SH, 0, SEND, 512, 0),
	B(LOGO, r, RELOAD, 0, 0),
	S(LOGO, g, "grim ~/Pictures/screenshot-$(date +%Y%m%d-%H%M%S).png"),
	S(LOGO, c, "alacritty"),
	S(LOGO | SH, c, "alacritty -T centered-term"),
	S(LOGO | SH | CT, c, "alacritty -T full-term -e sh -c 'tput rmam; . ~/.profile; exec sh'"),
	S(LOGO | SH | AL, c, "alacritty -T full-term"),
	B(LOGO, q, CLOSE, 0, 0),
	S(LOGO | SH | AL | CT, q, "loginctl terminate-session \"$XDG_SESSION_ID\""),
	S(LOGO, space, "fuzzel"),
	S(LOGO, w, "pkill waybar || waybar"),
	S(LOGO, y, "pkill yambar || yambar"),
	S(LOGO, m, "$HOME/.config/river/creek-toggle.sh"),
	S(LOGO, e, "$HOME/.config/river/creek-mini-toggle.sh"),
	S(LOGO, t, "pkill tty-clock || kitty +kitten panel -o font_size=15 --edge=background -o background_opacity=0.3 tty-clock -c -scC 3"),
	B(LOGO, Return, ZOOM, 0, 0), B(LOGO, f, FULL, 0, 0), B(LOGO, v, FLOAT, 0, 0),
	S(0, XF86MonBrightnessDown, "brightnessctl set 5%-"),
	S(0, XF86MonBrightnessUp, "brightnessctl set +5%"),
	S(0, XF86AudioRaiseVolume, "wpctl set-volume @DEFAULT_AUDIO_SINK@ 5%+ -l 1.0"),
	S(0, XF86AudioLowerVolume, "wpctl set-volume @DEFAULT_AUDIO_SINK@ 5%-"),
	S(0, XF86AudioMute, "wpctl set-mute @DEFAULT_AUDIO_SINK@ toggle"),
	S(0, XF86AudioMicMute, "wpctl set-mute @DEFAULT_AUDIO_SOURCE@ toggle"),
	DIRS(LOGO, FOCUS, 1),
	DIRS(LOGO | CT, MOVE, 20), DIRS(LOGO | CT | SH, MOVE, 80),
	DIRS(LOGO | AL, RESIZE, 20), DIRS(LOGO | AL | SH, RESIZE, 80),
	DIRS(LOGO | AL | CT, RESIZE, 20), DIRS(LOGO | AL | CT | SH, RESIZE, 20),
	DIRS(LOGO | SH, SNAP, 1),
	B(LOGO | SH, space, CENTER, 0, 0),
};

static void autostart(void) {
	spawn("f=\"$HOME/.config/fwm/autostart\"; [ -f \"$f\" ] && . \"$f\"");
}

static void run(const struct bind *k) {
	struct view *v = focused(), *o, *best = NULL;
	switch (k->act) {
	case SPAWN: spawn(k->cmd); return;
	case RELOAD: autostart(); return;
	case TAGS: cur_tags = k->a; refresh(); return;
	default: break;
	}
	if (!v) return;
	switch (k->act) {
	case SEND: v->tags = k->a; refresh(); break;
	case FOLLOW: v->tags = cur_tags = k->a; focus(v); break;
	case CLOSE: wlr_xdg_toplevel_send_close(v->top); break;
	case FULL: set_full(v, !v->full); refresh(); break;
	case ZOOM: case FLOAT: break; /* semua window float: tidak berefek, sama seperti river */
	case FOCUS: {
		int score = 1 << 30;
		wl_list_for_each(o, &views, link) {
			if (o == v || !visible(o)) continue;
			int dx = o->x + o->w / 2 - v->x - v->w / 2, dy = o->y + o->h / 2 - v->y - v->h / 2;
			int along = dx * k->a + dy * k->b, across = abs(dx * k->b) + abs(dy * k->a);
			if (along > 0 && along + 2 * across < score) score = along + 2 * across, best = o;
		}
		if (best) focus(best);
		break;
	}
	default:
		if (v->full) break;
		if (k->act == MOVE) move_by(v, k->a, k->b);
		else if (k->act == RESIZE) /* river: ukuran berubah dari tengah */
			place(v, v->x - k->a / 2, v->y - k->b / 2, v->w + k->a, v->h + k->b);
		else if (k->act == SNAP)
			place(v, k->a < 0 ? usable.x + BW : k->a > 0 ? usable.x + usable.width - v->w - BW : v->x,
				k->b < 0 ? usable.y + BW : k->b > 0 ? usable.y + usable.height - v->h - BW : v->y, v->w, v->h);
		else if (k->act == CENTER)
			place(v, usable.x + (usable.width - v->w) / 2, usable.y + (usable.height - v->h) / 2, v->w, v->h);
	}
}

/* ---------- input ---------- */
static void kb_key(struct wl_listener *l, void *data) {
	struct keyboard *kb = wl_container_of(l, kb, key);
	struct wlr_keyboard_key_event *e = data;
	bool handled = false;
	if (e->state == WL_KEYBOARD_KEY_STATE_PRESSED) {
		uint32_t code = e->keycode + 8, mods = wlr_keyboard_get_modifiers(kb->k) & (LOGO | SH | CT | AL);
		const xkb_keysym_t *syms;
		int n = xkb_state_key_get_syms(kb->k->xkb_state, code, &syms);
		for (int i = 0; i < n; i++)
			if (session && syms[i] >= XKB_KEY_XF86Switch_VT_1 && syms[i] <= XKB_KEY_XF86Switch_VT_12) {
				wlr_session_change_vt(session, syms[i] - XKB_KEY_XF86Switch_VT_1 + 1);
				return;
			}
		/* level 0, supaya Shift+1 tetap terbaca "1" */
		n = xkb_keymap_key_get_syms_by_level(kb->k->keymap, code,
			xkb_state_key_get_layout(kb->k->xkb_state, code), 0, &syms);
		for (int i = 0; i < n && !handled; i++)
			for (size_t j = 0; j < LEN(binds); j++)
				if (binds[j].mod == mods && binds[j].key == syms[i]) {
					run(&binds[j]);
					handled = true;
					break;
				}
	}
	if (!handled) {
		wlr_seat_set_keyboard(seat, kb->k);
		wlr_seat_keyboard_notify_key(seat, e->time_msec, e->keycode, e->state);
	}
}
static void kb_mods(struct wl_listener *l, void *data) {
	struct keyboard *kb = wl_container_of(l, kb, mods);
	wlr_seat_set_keyboard(seat, kb->k);
	wlr_seat_keyboard_notify_modifiers(seat, &kb->k->modifiers);
}
static void kb_destroy(struct wl_listener *l, void *data) {
	struct keyboard *kb = wl_container_of(l, kb, destroy);
	wl_list_remove(&kb->key.link);
	wl_list_remove(&kb->mods.link);
	wl_list_remove(&kb->destroy.link);
	free(kb);
}

static void new_input(struct wl_listener *l, void *data) {
	struct wlr_input_device *d = data;
	if (d->type == WLR_INPUT_DEVICE_KEYBOARD) {
		struct keyboard *kb = calloc(1, sizeof(*kb));
		kb->k = wlr_keyboard_from_input_device(d);
		struct xkb_context *ctx = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
		struct xkb_keymap *map = xkb_keymap_new_from_names(ctx, NULL, XKB_KEYMAP_COMPILE_NO_FLAGS);
		wlr_keyboard_set_keymap(kb->k, map);
		xkb_keymap_unref(map);
		xkb_context_unref(ctx);
		wlr_keyboard_set_repeat_info(kb->k, 25, 600);
		LISTEN(kb->k->events.key, kb->key, kb_key);
		LISTEN(kb->k->events.modifiers, kb->mods, kb_mods);
		LISTEN(d->events.destroy, kb->destroy, kb_destroy);
		wlr_seat_set_keyboard(seat, kb->k);
		refresh();
	} else if (d->type == WLR_INPUT_DEVICE_POINTER) {
		if (wlr_input_device_is_libinput(d)) {
			struct libinput_device *li = wlr_libinput_get_device_handle(d);
			if (libinput_device_config_scroll_has_natural_scroll(li))
				libinput_device_config_scroll_set_natural_scroll_enabled(li, 0);
			if (libinput_device_config_tap_get_finger_count(li)) {
				libinput_device_config_tap_set_enabled(li, LIBINPUT_CONFIG_TAP_ENABLED);
				libinput_device_config_tap_set_drag_enabled(li, LIBINPUT_CONFIG_DRAG_ENABLED);
				libinput_device_config_tap_set_drag_lock_enabled(li, LIBINPUT_CONFIG_DRAG_LOCK_ENABLED);
			}
		}
		wlr_cursor_attach_input_device(cursor, d);
	}
	wlr_seat_set_capabilities(seat, WL_SEAT_CAPABILITY_POINTER | WL_SEAT_CAPABILITY_KEYBOARD);
}

static void pointer_update(uint32_t time) {
	double sx, sy;
	struct wlr_surface *s = NULL;
	struct wlr_scene_node *n = wlr_scene_node_at(&scene->tree.node, cursor->x, cursor->y, &sx, &sy);
	if (n && n->type == WLR_SCENE_NODE_BUFFER) {
		struct wlr_scene_surface *ss = wlr_scene_surface_try_from_buffer(wlr_scene_buffer_from_node(n));
		if (ss) s = ss->surface;
	}
	if (!s) {
		wlr_cursor_set_xcursor(cursor, xcursor, "default");
		wlr_seat_pointer_clear_focus(seat);
		return;
	}
	bool entered = seat->pointer_state.focused_surface != s;
	wlr_seat_pointer_notify_enter(seat, s, sx, sy);
	wlr_seat_pointer_notify_motion(seat, time, sx, sy);
	if (!entered || seat->pointer_state.button_count) return;
	struct view *v; /* focus-follows-cursor */
	wl_list_for_each(v, &views, link)
		if (visible(v) && v->top->base->surface == wlr_surface_get_root_surface(s)) {
			focus(v);
			break;
		}
}
static void motion(struct wl_listener *l, void *data) {
	struct wlr_pointer_motion_event *e = data;
	wlr_cursor_move(cursor, &e->pointer->base, e->delta_x, e->delta_y);
	pointer_update(e->time_msec);
}
static void motion_abs(struct wl_listener *l, void *data) {
	struct wlr_pointer_motion_absolute_event *e = data;
	wlr_cursor_warp_absolute(cursor, &e->pointer->base, e->x, e->y);
	pointer_update(e->time_msec);
}
static void button(struct wl_listener *l, void *data) {
	struct wlr_pointer_button_event *e = data;
	wlr_seat_pointer_notify_button(seat, e->time_msec, e->button, e->state);
}
static void axis(struct wl_listener *l, void *data) {
	struct wlr_pointer_axis_event *e = data;
	wlr_seat_pointer_notify_axis(seat, e->time_msec, e->orientation, e->delta, e->delta_discrete, e->source
#if WLR_VERSION_MINOR >= 18
		, e->relative_direction
#endif
	);
}
static void cursor_frame(struct wl_listener *l, void *data) { wlr_seat_pointer_notify_frame(seat); }
static void req_cursor(struct wl_listener *l, void *data) {
	struct wlr_seat_pointer_request_set_cursor_event *e = data;
	if (seat->pointer_state.focused_client == e->seat_client)
		wlr_cursor_set_surface(cursor, e->surface, e->hotspot_x, e->hotspot_y);
}
static void req_selection(struct wl_listener *l, void *data) {
	struct wlr_seat_request_set_selection_event *e = data;
	wlr_seat_set_selection(seat, e->source, e->serial);
}
static void req_primary(struct wl_listener *l, void *data) {
	struct wlr_seat_request_set_primary_selection_event *e = data;
	wlr_seat_set_primary_selection(seat, e->source, e->serial);
}

/* ---------- window ---------- */
static void view_map(struct wl_listener *l, void *data) {
	struct view *v = wl_container_of(l, v, map);
	const char *app = v->top->app_id ? v->top->app_id : "", *title = v->top->title ? v->top->title : "";
	int w = 681, h = 374, x = 342, y = 200;
	v->tags = cur_tags;
	for (size_t i = 0; i < LEN(rules); i++) {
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
	place(v, screen.x + x, screen.y + y, w, h);
	focus(v);
}
static void view_unmap(struct wl_listener *l, void *data) {
	struct view *v = wl_container_of(l, v, unmap);
	v->mapped = false;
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
	if (v->mapped) set_full(v, v->top->requested.fullscreen), refresh();
}
static void view_destroy(struct wl_listener *l, void *data) {
	struct view *v = wl_container_of(l, v, destroy);
	struct wl_listener *ls[] = {&v->map, &v->unmap, &v->commit, &v->destroy, &v->req_full};
	for (size_t i = 0; i < LEN(ls); i++) wl_list_remove(&ls[i]->link);
	wl_list_remove(&v->link);
	wlr_scene_node_destroy(&v->tree->node);
	free(v);
}

static void new_view(struct wlr_xdg_toplevel *top) {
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
	LISTEN(top->events.destroy, v->destroy, view_destroy);
#else
	LISTEN(top->base->events.destroy, v->destroy, view_destroy);
#endif

	LISTEN(top->events.request_fullscreen, v->req_full, view_req_full);
}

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
static void on_toplevel(struct wl_listener *l, void *data) { new_view(data); }
static void on_popup(struct wl_listener *l, void *data) { new_popup(data); }
#else
static void on_surface(struct wl_listener *l, void *data) {
	struct wlr_xdg_surface *x = data;
	if (x->role == WLR_XDG_SURFACE_ROLE_TOPLEVEL) new_view(x->toplevel);
	else if (x->role == WLR_XDG_SURFACE_ROLE_POPUP) new_popup(x->popup);
}
#endif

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

/* ---------- layer shell (waybar, fuzzel, dll) ---------- */
static void arrange(void) {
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
	struct wl_listener *ls[] = {&p->map, &p->unmap, &p->commit, &p->destroy};
	for (size_t i = 0; i < LEN(ls); i++) wl_list_remove(&ls[i]->link);
	wl_list_remove(&p->link);
	free(p);
	arrange();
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
}

/* ---------- output ---------- */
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
	if (primary == o->o) primary = NULL;
	wl_list_remove(&o->frame.link);
	wl_list_remove(&o->state.link);
	wl_list_remove(&o->destroy.link);
	free(o);
}
static void new_output(struct wl_listener *l, void *data) {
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
	LISTEN(wo->events.frame, o->frame, out_frame);
	LISTEN(wo->events.request_state, o->state, out_state);
	LISTEN(wo->events.destroy, o->destroy, out_destroy);
	wlr_scene_output_layout_add_output(scene_layout,
		wlr_output_layout_add_auto(olayout, wo), wlr_scene_output_create(scene, wo));
	if (!primary) primary = wo;
	arrange();
}

int main(void) {
	signal(SIGCHLD, SIG_IGN);
	signal(SIGPIPE, SIG_IGN);
	wl_list_init(&views);
	wl_list_init(&panels);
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
	scene = wlr_scene_create();
	for (int i = 0; i < L_COUNT; i++) layers[i] = wlr_scene_tree_create(&scene->tree);
	scene_layout = wlr_scene_attach_output_layout(scene, olayout);

	seat = wlr_seat_create(dpy, "seat0");
	cursor = wlr_cursor_create();
	wlr_cursor_attach_output_layout(cursor, olayout);
	setenv("XCURSOR_THEME", "Bibata-Modern-Amber", 1);
	setenv("XCURSOR_SIZE", "24", 1);
	xcursor = wlr_xcursor_manager_create("Bibata-Modern-Amber", 24);

	struct wlr_xdg_shell *shell = wlr_xdg_shell_create(dpy, 3);
	struct wlr_layer_shell_v1 *lshell = wlr_layer_shell_v1_create(dpy, 4);
	struct wlr_xdg_decoration_manager_v1 *dm = wlr_xdg_decoration_manager_v1_create(dpy);

	static struct wl_listener l[16];
	int n = 0;
#define ON(sig, fn) (LISTEN(sig, l[n], fn), n++)
	ON(backend->events.new_output, new_output);
	ON(backend->events.new_input, new_input);
#if WLR_VERSION_MINOR >= 18
	ON(shell->events.new_toplevel, on_toplevel);
	ON(shell->events.new_popup, on_popup);
#else
	ON(shell->events.new_surface, on_surface);
#endif
	ON(lshell->events.new_surface, new_layer);
	ON(dm->events.new_toplevel_decoration, new_deco);
	ON(cursor->events.motion, motion);
	ON(cursor->events.motion_absolute, motion_abs);
	ON(cursor->events.button, button);
	ON(cursor->events.axis, axis);
	ON(cursor->events.frame, cursor_frame);
	ON(seat->events.request_set_cursor, req_cursor);
	ON(seat->events.request_set_selection, req_selection);
	ON(seat->events.request_set_primary_selection, req_primary);

	const char *sock = wl_display_add_socket_auto(dpy);
	if (!sock || !wlr_backend_start(backend)) return 1;
	setenv("WAYLAND_DISPLAY", sock, 1);
	setenv("XDG_CURRENT_DESKTOP", "KDE", 1);
	setenv("XDG_SESSION_DESKTOP", "KDE", 1);
	setenv("QT_QPA_PLATFORMTHEME", "KDE", 1);
	setenv("QT_QPA_PLATFORM", "wayland;xcb", 1);
	setenv("QT_AUTO_SCREEN_SCALE_FACTOR", "1", 1);
	setenv("QT_ENABLE_HIGHDPI_SCALING", "1", 1);
	spawn("dbus-update-activation-environment --systemd WAYLAND_DISPLAY XDG_CURRENT_DESKTOP");
	autostart();
	wl_display_run(dpy);
	wl_display_destroy_clients(dpy);
	wl_display_destroy(dpy);
	return 0;
}

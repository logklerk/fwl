/* [JARANG DIUBAH] keyboard. Daftar tombolnya ada di config/keybinds.c */
#include <xkbcommon/xkbcommon.h>
#include "server.h"

struct keyboard {
	struct wlr_keyboard *k;
	struct wl_listener key, mods, destroy;
};

void keyboard_enter(struct wlr_surface *s) {
	struct wlr_keyboard *k = wlr_seat_get_keyboard(seat);
	if (!s) wlr_seat_keyboard_notify_clear_focus(seat);
	else if (k) wlr_seat_keyboard_notify_enter(seat, s, k->keycodes, k->num_keycodes, &k->modifiers);
	else wlr_seat_keyboard_notify_enter(seat, s, NULL, 0, NULL);
}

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
			for (size_t j = 0; j < binds_len; j++)
				if (binds[j].mod == mods && binds[j].key == syms[i]) {
					run_action(&binds[j]);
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

void keyboard_new(struct wlr_input_device *d) {
	struct keyboard *kb = calloc(1, sizeof(*kb));
	kb->k = wlr_keyboard_from_input_device(d);
	struct xkb_context *ctx = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
	struct xkb_keymap *map = xkb_keymap_new_from_names(ctx, NULL, XKB_KEYMAP_COMPILE_NO_FLAGS);
	wlr_keyboard_set_keymap(kb->k, map);
	xkb_keymap_unref(map);
	xkb_context_unref(ctx);
	wlr_keyboard_set_repeat_info(kb->k, KEY_REPEAT_RATE, KEY_REPEAT_DELAY);
	LISTEN(kb->k->events.key, kb->key, kb_key);
	LISTEN(kb->k->events.modifiers, kb->mods, kb_mods);
	LISTEN(d->events.destroy, kb->destroy, kb_destroy);
	wlr_seat_set_keyboard(seat, kb->k);
	refresh();
}

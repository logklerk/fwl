/* [SERING DIUBAH] keyboard, touchpad, graphic tablet */
#include "config.h"

const int KEY_REPEAT_RATE = 25, KEY_REPEAT_DELAY = 600;
const bool TOUCHPAD_NATURAL_SCROLL = false, TOUCHPAD_TAP = true, TOUCHPAD_DRAG_LOCK = true;

/* ---- graphic tablet ---- */
/* nama output tujuan (mis. "HDMI-A-1", lihat wlr-randr); NULL = layar utama */
const char *const TABLET_OUTPUT = NULL;
/* area aktif tablet, pecahan 0..1: x, y, lebar, tinggi */
const double TABLET_AREA[4] = {0, 0, 1, 1};
/* pangkas area aktif supaya rasionya sama dengan layar (lingkaran tetap bulat) */
const bool TABLET_KEEP_ASPECT = true;
/* putar 180 derajat */
const bool TABLET_LEFT_HANDED = false;
/* kurva tekanan: 1 = linear, <1 = lebih lembut, >1 = lebih keras */
const double TABLET_PRESSURE_GAMMA = 1.0;
/* untuk aplikasi tanpa dukungan tablet: tombol pena dianggap tombol mouse ini.
 * Ujung pena selalu klik kiri. */
const uint32_t STYLUS_EMULATE_1 = BTN_RIGHT, STYLUS_EMULATE_2 = BTN_MIDDLE;
/* tombol pad (nomor mulai 0) yang menjalankan perintah. Tombol yang tidak
 * terdaftar diteruskan ke aplikasi (bisa diatur di Krita). Contoh:
 *   {0, "alacritty"},                                                      */
const struct padbind padbinds[] = {
	{UINT32_MAX, NULL}, /* penanda kosong */
};
const size_t padbinds_len = LEN(padbinds);

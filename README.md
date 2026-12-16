# fwm 0.0.2

Floating Wayland compositor (wlroots 0.17 - 0.20).

## Build
    ./build.sh          # NixOS (memakai shell.nix)
    make                # bila dependensi sudah terpasang
    make WLR=wlroots-0.19
    sudo make install
    ./fwm -v

## Struktur

| Folder     | Seberapa sering diubah | Isi |
|------------|------------------------|-----|
| `config/`  | sering  | keybinds.c, rules.c, appearance.c, input.c (touchpad + tablet), session.c (env, autostart) |
| `actions/` | kadang  | apa yang dilakukan sebuah keybinding |
| `core/`    | jarang  | mesin compositor |
| `protocol/`| hampir tidak pernah | XML protokol |

`core/`: main, output, view (window), xdg, layer, decoration, input, keyboard,
cursor, grab (geser/resize), dnd, tablet. `server.h` adalah antarmuka antar modul.

- Mengubah nilai di `config/*.c` hanya mengompilasi ulang file itu.
- Aksi baru: enum di `config/config.h`, `case` di `actions/actions.c`, tombol di `config/keybinds.c`.
- File `.c` baru di core/, actions/, atau config/ otomatis ikut dibangun.

## Baru di 0.0.2
- Graphic tablet (tablet-v2): tekanan, tilt, rotasi, tombol pena, tombol/ring/strip pad.
  Aplikasi tanpa dukungan tablet menerima pena sebagai mouse.
  Area, rasio, output, left-handed, dan kurva tekanan ada di `config/input.c`.
- Drag and drop antar aplikasi (mouse dan pena), dengan ikon drag.
- Super + klik kiri: geser window. Super + klik kanan: ubah ukuran. Berlaku juga untuk pena
  (Super + ujung pena = geser). Geser lewat titlebar aplikasi juga didukung.
- Implicit grab: seleksi/goresan tetap diterima aplikasi walau kursor keluar window.
- Perbaikan: menu popup milik panel (layer shell) kini masuk scene; layar utama
  berpindah bila monitornya dicabut.

Autostart: salin `autostart.example` ke `~/.config/fwm/autostart`.

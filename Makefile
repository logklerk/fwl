# nama paket: wlroots (0.17), wlroots-0.18, wlroots-0.19
WLR ?= $(shell for p in wlroots-0.19 wlroots-0.18 wlroots; do pkg-config --exists $$p && echo $$p && break; done)
PKGS = $(WLR) wayland-server xkbcommon libinput
CFLAGS += -O2 -Wall -I. -DWLR_USE_UNSTABLE $(shell pkg-config --cflags $(PKGS))
LDLIBS = $(shell pkg-config --libs $(PKGS))
XDG = $(shell pkg-config --variable=pkgdatadir wayland-protocols)/stable/xdg-shell/xdg-shell.xml

fwm: fwm.c xdg-shell-protocol.h wlr-layer-shell-unstable-v1-protocol.h
	$(CC) $(CFLAGS) -o $@ fwm.c $(LDLIBS)
xdg-shell-protocol.h:
	wayland-scanner server-header $(XDG) $@
wlr-layer-shell-unstable-v1-protocol.h: wlr-layer-shell-unstable-v1.xml
	wayland-scanner server-header $< $@
install: fwm
	install -Dm755 fwm $(DESTDIR)/usr/local/bin/fwm
clean:
	rm -f fwm *-protocol.h

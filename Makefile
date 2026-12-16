# nama paket: wlroots (0.17), wlroots-0.18 / 0.19 / 0.20
WLR ?= $(shell for p in wlroots-0.20 wlroots-0.19 wlroots-0.18 wlroots; do pkg-config --exists $$p && echo $$p && break; done)
PKGS = $(WLR) wayland-server xkbcommon libinput pixman-1
VERSION = 0.0.2
B = build
P = $(B)/protocol

CFLAGS ?= -O2
CFLAGS += -Wall
CPPFLAGS += -D_POSIX_C_SOURCE=200809L -DWLR_USE_UNSTABLE -DFWM_VERSION=\"$(VERSION)\" -I$(P) $(shell pkg-config --cflags $(PKGS))
LDLIBS = $(shell pkg-config --libs $(PKGS)) -lm

WP = $(shell pkg-config --variable=pkgdatadir wayland-protocols)
XDG = $(WP)/stable/xdg-shell/xdg-shell.xml
TABLET = $(firstword $(wildcard $(WP)/stable/tablet/tablet-v2.xml $(WP)/unstable/tablet/tablet-unstable-v2.xml))

SRC = $(wildcard core/*.c actions/*.c config/*.c)
OBJ = $(SRC:%.c=$(B)/%.o)
# nama header tablet berbeda antar versi wlroots, jadi dibuat dua-duanya
GEN = $(addprefix $(P)/, xdg-shell-protocol.h wlr-layer-shell-unstable-v1-protocol.h \
	tablet-v2-protocol.h tablet-unstable-v2-protocol.h)

fwm: $(OBJ)
	$(CC) $(LDFLAGS) -o $@ $(OBJ) $(LDLIBS)
$(B)/%.o: %.c | $(GEN)
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c -o $@ $<
-include $(OBJ:.o=.d)

$(P):
	mkdir -p $@
$(P)/xdg-shell-protocol.h: | $(P)
	wayland-scanner server-header $(XDG) $@
$(P)/wlr-layer-shell-unstable-v1-protocol.h: protocol/wlr-layer-shell-unstable-v1.xml | $(P)
	wayland-scanner server-header $< $@
$(P)/tablet-v2-protocol.h $(P)/tablet-unstable-v2-protocol.h: | $(P)
	wayland-scanner server-header $(TABLET) $@

install: fwm
	install -Dm755 fwm $(DESTDIR)/usr/local/bin/fwm
clean:
	rm -rf fwm $(B)
.PHONY: install clean

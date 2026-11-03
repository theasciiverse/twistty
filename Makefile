ifeq ($(PREFIX),)
	PREFIX := /usr
endif

BIN := jones-cube
CFLAGS ?= -O3 -ffast-math
NC_CFLAGS := $(shell pkg-config --cflags notcurses-core)
NC_LIBS := $(shell pkg-config --libs notcurses-core)
SRC := 3d.c CAM-curses-ascii-matcher/CAM.c menu.c

$(BIN): $(SRC) 3d.h menu.h palette.h CAM-curses-ascii-matcher/CAM.h CAM-curses-ascii-matcher/font.h
	$(CC) $(SRC) -Wall $(CFLAGS) $(NC_CFLAGS) $(LDFLAGS) $(NC_LIBS) -lm -o $(BIN)

install: $(BIN)
	install -d $(DESTDIR)$(PREFIX)/bin
	install -C $(BIN) $(DESTDIR)$(PREFIX)/bin/$(BIN)
	install -d $(DESTDIR)$(PREFIX)/share/licenses/$(BIN)
	install -C LICENSE $(DESTDIR)$(PREFIX)/share/licenses/$(BIN)/LICENSE

clean:
	rm -f $(BIN)

.PHONY: install clean

PREFIX ?= $(HOME)/.local
CFLAGS ?= -O2

xoxo: xoxo.c
	$(CC) -std=c11 $(CFLAGS) -o $@ $< -lm -lpthread
	strip $@

install: xoxo
	mkdir -p $(PREFIX)/bin
	install -m 755 xoxo $(PREFIX)/bin/xoxo

uninstall:
	rm -f $(PREFIX)/bin/xoxo $(HOME)/.xoxo

clean:
	rm -f xoxo

.PHONY: install uninstall clean

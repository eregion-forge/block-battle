# Block Brawl: build the WebAssembly game and a deployable bundle.
#
#   make          build dist/ (index.html, game.wasm, images)
#   make zip      also pack dist/ into block-brawl-web.zip
#   make serve    build, then serve dist/ at http://localhost:8000
#   make clean    remove build output
#
# Needs clang with the wasm32 target and wasm-ld (LLVM 11 or newer).
# No libc or Emscripten is needed: the game is freestanding C.

ifeq ($(origin CC),default)
CC      := clang
endif
DIST    := dist
WASM    := $(DIST)/game.wasm
CFLAGS  := --target=wasm32 -O2 -nostdlib -fno-builtin -Wall -Wno-empty-body -Wno-misleading-indentation
LDFLAGS := -Wl,--no-entry -Wl,--export-memory -Wl,--strip-all
ASSETS  := $(wildcard assets/*.jpg)
WEB     := $(DIST)/index.html $(patsubst assets/%,$(DIST)/%,$(ASSETS))

.PHONY: all zip serve clean
all: $(WASM) $(WEB)

$(DIST):
	mkdir -p $@

$(WASM): src/game.c | $(DIST)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $<

$(DIST)/index.html: web/index.html | $(DIST)
	cp $< $@

$(DIST)/%.jpg: assets/%.jpg | $(DIST)
	cp $< $@

zip: all
	rm -f block-brawl-web.zip
	cd $(DIST) && zip -q -r ../block-brawl-web.zip .

serve: all
	cd $(DIST) && python3 -m http.server 8000

clean:
	rm -rf $(DIST) block-brawl-web.zip

# Block Brawl

A one-on-one fighting game for the browser. The game engine is written in C and
compiled to WebAssembly. Goggles and the boss, Big Mouth, come from a child's
crayon drawing and paper cut-out.

## Play it now

Play in the browser at https://eregion-forge.github.io/block-battle/.

To run it on your own computer, build it (see below), then:

    make serve

and open http://localhost:8000. To host it elsewhere, copy everything in
`dist/` to any static web host (Netlify, an S3 bucket, nginx and so on).
Opening `index.html` straight from disk (file://) does not work, because
browsers will not fetch `game.wasm` from a file URL.

## Build it yourself

Requirements: `make` and `clang` with the wasm32 target and `wasm-ld`
(on Debian or Ubuntu: `apt install clang lld`; on macOS: `brew install llvm`,
then `make CC=$(brew --prefix llvm)/bin/clang`).

    make        # builds dist/
    make zip    # also makes block-brawl-web.zip, ready to upload
    make serve  # builds, then serves at http://localhost:8000
    make clean

## Continuous deployment

`.github/workflows/pages.yml` runs on every push to `master` (or by hand from
the Actions tab). It installs `clang` and `lld`, runs `make`, checks that
`dist/game.wasm` is a valid WebAssembly module, and deploys `dist/` to
GitHub Pages at https://eregion-forge.github.io/block-battle/.

One-time setup: in the repository, open Settings → Pages and set Source to
**GitHub Actions**.

## Layout

    src/game.c        the whole game: rules, physics, AI, sprites, drawing (no libc)
    web/index.html    page, controls, sound synth and the loop that drives the engine
    assets/           photos of the original drawings shown on the page
    dist/             build output from `make` (not committed)
    .github/workflows/pages.yml   CI: build the wasm and deploy to GitHub Pages

## How the two halves talk

The browser calls into the engine with `init`, `start_match`, `start_boss`,
`step(p1, p2)` (one 1/60 s tick with each player's buttons as a bitmask) and
`render`. It then copies the 400x225 pixels at `fb_ptr()` onto a canvas.
`take_sounds()` returns sound events as bit flags, which the page plays with Web Audio.

Input bits: left 1, right 2, up 4, down 8, punch 16, kick 32, special 64.

## Controls

Player 1: W A S D to move, J punch, K kick, L goggle beam (or down, forward + punch).
Player 2: arrow keys, `,` punch, `.` kick, `/` beam (or numpad 1, 2, 3).
Esc pauses. Phones get on-screen buttons, and gamepads work too.

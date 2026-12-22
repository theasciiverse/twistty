# Twistty

Benjamin Jones' 3D cube that runs in your terminal (C, 2019 to 2020, MIT,
github.com/been-jamming/rubiks_cube), ported from curses to notcurses for
the Asciiverse catalog: true colour, views from his own ASCII matching up
to half blocks, sextants, octants and real pixels, a square cube on any
font, resizing. Started 2026-11-03. What changed and why is in PATCHES.md.

Our own 3x3 cube game, **Ratty's Cube** (from orhun's Ratty example, Rust
and Ratatui, a speedcubing game), is a separate title in `../rattys-cube/`.

## Name

**Twistty** (David, 2026-11-03): "twist" plus "tty", like solitty and
tty-rex; folder, binary `twistty`, log variable `TWISTTY_LOG`. Never
"Rubik's Cube" or a sound-alike (a registered trademark, the way Bastet is
never called Tetris). The upstream repository keeps its name `rubiks_cube`.

## Layout

| File | What |
|---|---|
| `3d.c` | His renderer (quaternions, cubies, turns, reorientation, save/load) plus, at the end, the notcurses part: views, palette, `setup_screen`, `blit_view`, logging, main loop |
| `menu.c`, `menu.h` | His menus and text prompts, on notcurses planes |
| `palette.h` | The eight colour numbers (curses' order) the cube is built with |
| `CAM-curses-ascii-matcher/` | His CAM, a subtree: 8x13-pixel screen per cell, triangle filling, the ASCII matcher; no curses any more |
| `asciiverse/build.sh` | Static build: libunistring and notcurses from source into `av-build/` |
| `asciiverse/patches/` | Patches applied to notcurses by the build |

Remotes: `upstream` (his cube), `cam` (his CAM). Branch `asciiverse`.

## Building and running

```bash
sh asciiverse/build.sh            # static build, ./twistty needs only libc
make                              # quick build against an installed notcurses
./twistty --view classic       # classic, half, quadrant, sextant, octant, pixel
TWISTTY_LOG=1 ./twistty 2>twistty.log
```

The installed notcurses (3.0.17 here) hangs at start inside tmux 3.4 and
newer; only the patched static build runs there.

## Testing without a person at the keyboard

- `hub/tools/castrec.py` records it (it now answers notcurses' device
  attributes and pixel size queries, nominal 10x20 cells). notcurses does
  not recognise that pty as any terminal it knows, so only `classic` and
  `half` are offered there.
- A real terminal: Ghostty on a private headless X server, screenshot with
  ImageMagick's `import -window root`; for keys, run it inside tmux on a
  private socket (`tmux -L cubetest`) and use `send-keys` and
  `resize-window`. Ghostty offers quadrant, sextant and pixel (no octant
  in notcurses' table for it); inside tmux, half and classic.
- Checked 2026-11-03: every view draws (pixel in Ghostty), turns, scramble
  (30 turns), save, load, menu, Esc, resize both ways, inside tmux.

## Release

- Tag `v1.2-av.1`. `.github/workflows/release.yml`: glibc Linux x86_64 and
  ARM64 in ubuntu:22.04 (`asciiverse/build.sh`, then `asciiverse/stage.sh`),
  archives `twistty-<target>.tar.gz` with `licenses/` (CAM, notcurses,
  libunistring, libdeflate, ncurses), SHA256SUMS, .deb/.rpm/Arch by nfpm
  (`asciiverse/nfpm.yaml`). Built and checked locally in ubuntu:22.04
  2026-11-03: needs only libc, libm and libgcc_s, glibc 2.34 at most.
- `v1.2-av.2` (2026-12-22) adds macOS Intel/ARM and Windows x64/ARM64
  (`asciiverse/build-nc318.sh`, notcurses 3.0.18 without CMake as in XaoS;
  see PATCHES.md). Not played by hand on either yet.
- Preview `asciiverse/twistty.cast` by `asciiverse/record-preview.sh`
  (castrec, 31 s); still at 10 s, mid-scramble.
- In `hub/catalog` (`twistty.toml`, `twistty.md`), local Linux build in the
  website's dev-releases, installed and played through `av` (saves in
  `~/.local/share/twistty`).

## Possible later

- Mouse (drag to turn the cube), a "solved" moment, the timer. Keep it his
  program; Ratty's Cube is the full speedcubing title.

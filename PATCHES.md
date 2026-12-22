# What Asciiverse changed

Benjamin Jones' rubik's cube that runs in your terminal (2019 to 2020,
github.com/been-jamming/rubiks_cube, MIT): the cube drawn in 3D by his
own small renderer, quaternions and a depth buffer, its pixels turned into
coloured ASCII by his CAM library (github.com/been-jamming/CAM-curses-ascii-matcher,
MIT). This repository is his, built up in the order Asciiverse uses:

1. **His history**, all 36 commits to `c0b25fd` (tag `v1.2`), with his
   repository as the `upstream` remote.
2. **CAM as a subtree** instead of a submodule, with its own 40 commits to
   `803b8d0` (its repository is the `cam` remote), so the source is whole
   in one place.
3. **Ours**, below, on the `asciiverse` branch.

In the catalog it is **Twistty** (binary `twistty`).

## Drawn through notcurses

- **notcurses instead of curses.** CAM still rasterises the cube into a
  screen of 8x13 pixels per terminal cell, exactly as before; only the last
  step changed. CAM no longer calls curses: it builds its glyph table, and
  `CAM_update` hands each finished cell (character, foreground,
  background) to a callback (`put_cell` in `3d.c`).
- **Views** (V cycles, `--view NAME` starts in one): `classic` is his
  ASCII matching, cell by cell as he drew it; `half`, `quadrant`,
  `sextant`, `octant` and `pixel` average CAM's pixels down to what a
  notcurses blitter takes and let notcurses draw them (half blocks,
  quadrants, sextants, octants, or real pixels by kitty graphics or
  sixel). Only views the terminal can show are offered, and the finest
  made of characters is the default. Real pixels are never offered inside
  tmux or screen, which claim sixel whatever the terminal around them can
  do. A view the terminal turns down when drawing is dropped for the next.
- **True colour.** Curses had eight colours, so his orange face was
  magenta and his white face cyan; they are the cube's real colours here.
  The colour numbers stay the same (saved cubes store them, and CAM
  matches per number); `palette` in `3d.c` says what each looks like. The
  light grey background is kept.
- **Square on any font.** The projection assumed CAM's pixels were square;
  on a real terminal they are not (a cell is about 8x18 pixels, CAM's
  8x13), so the cube came out about 40% taller than wide on an 8x18 cell. The screen's
  y is now scaled by the real cell shape (`y_scale`), read from the
  terminal, in both the projection (`get_point_3D`) and the depth
  (`pixel_handler`). A cell size the terminal does not give, or that no
  font has (tmux gives a split pane the whole window's pixels), counts as
  10x20.
- **Resizing** by notcurses' resize event, which rebuilds CAM's screen,
  the depth buffer and the projection. It replaces the SIGWINCH handler,
  which called curses from inside a signal handler. The depth buffer now
  follows CAM's screen size instead of curses' `COLS`/`LINES`, and the
  whole width is used (curses needed the last column left empty).
- **Menus** as notcurses planes, laid out as before (title, rule, the item
  above, the chosen one in black on cyan, the one below). Key releases
  from terminals with the kitty keyboard protocol are skipped, and a
  shifted letter is read as the capital whichever way the terminal sends
  it. The unused `iterate_menu` and `iterate_text_entry` are gone.

## Small fixes and additions

- Saves go to `$XDG_DATA_HOME/twistty` (`~/.local/share/twistty`) when the
  name is a bare name, instead of whatever folder the game was started
  from (under av, its install folder); a name with a slash is still a path.
- Esc opens the menu as M does; in the menu Esc resumes, in a prompt it
  cancels. An empty save or load name does nothing.
- The error boxes for saving and loading offered "Resume" under the error;
  they offer "Ok", like the one for saving during a turn.
- `--help`, `--version`.
- Session logging (the Asciiverse convention):
  `TWISTTY_LOG=1 twistty 2>twistty.log` writes every input event, each turn,
  scramble, view change, resize and menu result, and a snapshot of the
  cube's state every 500 ms.

## Building

`asciiverse/build.sh` builds GNU libunistring 1.3 (sha256-pinned, signed
by Bruno Haible) and notcurses 3.0.17 (core only, no multimedia) from
source into `av-build/` and links them in statically, with libdeflate and
ncurses' terminfo library from the system; the binary needs only libc.
`make` alone still builds against an installed notcurses.

notcurses carries one patch, `asciiverse/patches/notcurses-tmux-da1.patch`:
since 3.4 tmux answers the device attributes query with three fields
(`CSI ? 1 ; 2 ; 4 c`), which notcurses 3.0.17 does not recognise, so it
waited forever and never started inside tmux (notcurses issue 2736; the
change is Brian Duggan's).

## macOS and Windows (v1.2-av.2)

- `asciiverse/build-nc318.sh` (`build.sh` hands over to it there), the
  recipe XaoS ships with: notcurses 3.0.18 (pinned commit) built without
  CMake, its core sources compiled straight into `libnotcurses-core318.a`
  with the two generated headers kept in `asciiverse/nc318/include` and
  XaoS's three patches (`asciiverse/nc318/patches`: Ghostty's bottom row,
  mouse events outside the window, tmux's replies). Linux keeps 3.0.17.
- macOS Intel and ARM (both from macos-15-intel with `-arch`, macOS 11 and
  newer): libunistring 1.3 built from source per architecture; ncurses,
  iconv and zlib are the system's, and the build fails if the binary
  links anything else.
- Windows x64 and ARM64 (MSYS2 UCRT64 and CLANGARM64, clang): `twistty.exe`
  linked statically with MSYS2's ncurses, libunistring, libiconv and zlib
  (their licences in `licenses/`); only Windows' own DLLs.
- `3d.c`: `mkdir` and the save folder on Windows: a bare save name goes to
  `%APPDATA%\twistty`; a name with `/`, `\` or `:` is a path.


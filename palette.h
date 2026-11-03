#ifndef PALETTE_INCLUDED
#define PALETTE_INCLUDED

//The eight colour numbers the cube was built with under curses. They stay as
//indexes (saved cubes store them, and CAM matches glyphs per index); what each
//one looks like is set by the palette in 3d.c
enum {
	COLOR_BLACK,
	COLOR_RED,
	COLOR_GREEN,
	COLOR_YELLOW,
	COLOR_BLUE,
	COLOR_MAGENTA,
	COLOR_CYAN,
	COLOR_WHITE
};

#endif

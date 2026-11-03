#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <notcurses/notcurses.h>
#include "menu.h"

//The two colour pairs the menus used under curses: 1 is white on black,
//2 (the selected item) is black on cyan
static void set_pair(struct ncplane *n, unsigned char color){
	if(color == 2){
		ncplane_set_fg_rgb8(n, 0, 0, 0);
		ncplane_set_bg_rgb8(n, 6, 152, 154);
	} else {
		ncplane_set_fg_rgb8(n, 211, 215, 207);
		ncplane_set_bg_rgb8(n, 0, 0, 0);
	}
}

static struct ncplane *create_window(unsigned int *width){
	struct ncplane *std;
	struct ncplane *win;
	unsigned int rows;
	unsigned int cols;
	ncplane_options opts;
	uint64_t channels = 0;

	std = notcurses_stdplane(nc);
	ncplane_dim_yx(std, &rows, &cols);
	memset(&opts, 0, sizeof(opts));
	opts.rows = 5;
	opts.cols = cols/2 ? cols/2 : 1;
	opts.y = rows > 6 ? (int) (rows - 6)/2 : 0;
	opts.x = cols/4;
	win = ncplane_create(std, &opts);
	if(!win){
		return NULL;
	}
	ncchannels_set_fg_rgb8(&channels, 211, 215, 207);
	ncchannels_set_bg_rgb8(&channels, 0, 0, 0);
	ncplane_set_base(win, " ", 0, channels);
	ncplane_move_top(win);
	*width = opts.cols;

	return win;
}

uint32_t menu_get_key(ncinput *ni, unsigned char blocking){
	uint32_t key;

	while(1){
		if(blocking){
			key = notcurses_get_blocking(nc, ni);
		} else {
			key = notcurses_get_nblock(nc, ni);
		}
		if(key == 0 || key == (uint32_t) -1){
			return key;
		}
		if(ni->evtype == NCTYPE_RELEASE){
			continue;
		}
		return key;
	}
}

menu create_menu(char *title, char **items, unsigned int num_items, unsigned char color, unsigned char select_color){
	menu output;

	output.title = title;
	output.items = items;
	output.num_items = num_items;
	output.current_choice = 0;
	output.win = create_window(&output.width);
	output.color = color;
	output.select_color = select_color;
	output.selected = 0;
	output.cancelled = 0;

	return output;
}

text_entry create_text_entry(char *title, unsigned char color, unsigned char select_color){
	text_entry output;

	output.title = title;
	output.win = create_window(&output.width);
	output.color = color;
	output.select_color = select_color;
	output.done = 0;
	output.cancelled = 0;
	output.cursor_pos = 0;

	return output;
}

void free_menu(menu m){
	if(m.win){
		ncplane_destroy(m.win);
	}
}

void free_text_entry(text_entry t){
	if(t.win){
		ncplane_destroy(t.win);
	}
}

static void underline(struct ncplane *win, unsigned int width){
	unsigned int i;

	for(i = 0; i < width; i++){
		ncplane_putchar_yx(win, 1, i, '_');
	}
}

void render_menu(menu m){
	if(!m.win){
		return;
	}
	ncplane_erase(m.win);
	set_pair(m.win, m.color);
	ncplane_putstr_yx(m.win, 0, 0, m.title);
	underline(m.win, m.width);
	if(m.current_choice > 0){
		ncplane_putstr_yx(m.win, 2, 0, m.items[m.current_choice - 1]);
	}
	set_pair(m.win, m.select_color);
	ncplane_putstr_yx(m.win, 3, 0, m.items[m.current_choice]);
	set_pair(m.win, m.color);
	if(m.current_choice != m.num_items - 1){
		ncplane_putstr_yx(m.win, 4, 0, m.items[m.current_choice + 1]);
	}
	notcurses_render(nc);
}

void render_text_entry(text_entry t, char *buffer){
	if(!t.win){
		return;
	}
	ncplane_erase(t.win);
	set_pair(t.win, t.color);
	ncplane_putstr_yx(t.win, 0, 0, t.title);
	underline(t.win, t.width);
	set_pair(t.win, t.select_color);
	ncplane_putstr_yx(t.win, 2, 0, buffer);
	set_pair(t.win, t.color);
	notcurses_render(nc);
}

void do_menu(menu *m){
	ncinput ni;
	uint32_t key;

	while(1){
		render_menu(*m);
		key = menu_get_key(&ni, 1);
		switch(key){
			case NCKEY_UP:
				if(m->current_choice > 0){
					m->current_choice--;
				}
				break;
			case NCKEY_DOWN:
				if(m->current_choice < m->num_items - 1){
					m->current_choice++;
				}
				break;
			case NCKEY_ENTER:
			case '\n':
			case '\r':
				m->selected = 1;
				return;
			case NCKEY_ESC:
			case (uint32_t) -1:
				m->cancelled = 1;
				return;
		}
	}
}

void do_text_entry(text_entry *t, char *buffer, unsigned int buffer_size){
	ncinput ni;
	uint32_t key;

	buffer[0] = '\0';
	while(1){
		render_text_entry(*t, buffer);
		key = menu_get_key(&ni, 1);
		if((key == NCKEY_BACKSPACE || key == 8 || key == 127) && t->cursor_pos){
			t->cursor_pos--;
			buffer[t->cursor_pos] = '\0';
		} else if(key == NCKEY_ENTER || key == '\n' || key == '\r'){
			t->done = 1;
			return;
		} else if(key == NCKEY_ESC || key == (uint32_t) -1){
			t->cancelled = 1;
			buffer[0] = '\0';
			return;
		} else if(key >= ' ' && key < 127 && t->cursor_pos + 1 < buffer_size){
			if(ni.utf8[0] >= ' ' && ni.utf8[0] < 127 && !ni.utf8[1]){
				key = (unsigned char) ni.utf8[0];
			}
			buffer[t->cursor_pos] = key;
			t->cursor_pos++;
			buffer[t->cursor_pos] = '\0';
		}
	}
}

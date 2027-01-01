#ifndef _SCREEN_H
#define _SCREEN_H

#include "../include/ctypes.h"


void screen_init(void);

int screen_rows();
int screen_cols();

void screen_clear();
void screen_write(const char* data, int len);

u8 screen_get_color();
void screen_set_color(u8 color);

void screen_get_cursor(u8 *row, u8 *col);
void screen_set_cursor(u8 row, u8 col);

void screen_show_cursor();
void screen_hide_cursor();


// for ttys to manipulate screen
void screen_draw_char_at(char c, u8 color, u8 col, u8 row);
void screen_draw_str_at(const char *str, u8 color, u8 col, u8 row);
void screen_draw_full_row(char c, u8 color, u8 row);
void screen_copy_buffer_to_screen(char *buffer, int length, u8 col, u8 row);

// print to screen
void printk(char *format, ...); 

void screen_panic_writer(const char* data);
void screen_log_appender(void *context, const char *str);


#define VGA_COLOR_BLACK           0
#define VGA_COLOR_BLUE            1
#define VGA_COLOR_GREEN           2
#define VGA_COLOR_CYAN            3
#define VGA_COLOR_RED             4
#define VGA_COLOR_MAGENTA         5
#define VGA_COLOR_BROWN           6
#define VGA_COLOR_LIGHT_GREY      7
#define VGA_COLOR_DARK_GREY       8
#define VGA_COLOR_LIGHT_BLUE      9
#define VGA_COLOR_LIGHT_GREEN    10
#define VGA_COLOR_LIGHT_CYAN     11
#define VGA_COLOR_LIGHT_RED      12
#define VGA_COLOR_LIGHT_MAGENTA  13
#define VGA_COLOR_LIGHT_BROWN    14
#define VGA_COLOR_WHITE          15



#endif

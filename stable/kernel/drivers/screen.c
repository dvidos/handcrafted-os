#include "../include/va_list.h"
#include "../include/bits.h"
#include "../klib/string.h"
#include "../logger/logger.h"
#include "../arch/cpu.h"
#include "../arch/cpu.h"
#include "screen.h"


// lots of useful information here:
// https://web.stanford.edu/class/cs140/projects/pintos/specs/freevga/home.htm
// and here: https://wiki.osdev.org/Text_Mode_Cursor

#define VGA_WIDTH  80
#define VGA_HEIGHT 25


u8 screen_row;
u8 screen_column;
u8 screen_color;
u8 *screen_memory;

static inline u8 vga_entry_color(u8 fg, u8 bg) { return fg | bg << 4; }

static inline void put_char(int col, int row, u8 chr) { screen_memory[(row * VGA_WIDTH + col) * 2] = chr; }
static inline u8 get_char(int col, int row) { return screen_memory[(row * VGA_WIDTH + col) * 2]; }
static inline void put_color(int col, int row, u8 color) { screen_memory[(row * VGA_WIDTH + col) * 2 + 1] = color; }
static inline u8 get_color(int col, int row) { return screen_memory[(row * VGA_WIDTH + col) * 2 + 1]; }

static inline int get_offset(int col, int row) { return 2 * (row * VGA_WIDTH + col); }
static inline void get_row_col(int *col, int *row, int offset) { *col = offset % (VGA_WIDTH*2); *row = offset / (VGA_WIDTH*2); }


struct vga_char {
    u8 blink: 1;
    u8 bgcolor: 3;
    u8 fg_color: 4;
    u8 character: 8;
} __attribute__((packed));

// hopefully we can support the following:
// - functions that represent VGA functionality (e.g. fast scrolling)
// - maybe load greek fonts some day (utf-8 support)
// i don't care too much about changing the color palette, fonts, glyphs, num of lines etc
//
// at a higher level, we'd like to be able to maintain various buffers, for various ttys
// and scroll horizontally between them (the way macos is doing)
// also, possibly be able to scroll back a number of lines
// but that all is the realm of a tty device (do we want this?)


#define REG_SCREEN_CTRL 0x3d4
#define REG_SCREEN_DATA 0x3d5


void screen_init(void) {
	screen_color = vga_entry_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
	screen_memory = (u8 *)0xB8000;
    for (int i = 0; i < (VGA_WIDTH * VGA_HEIGHT) * 2; i += 2) {
        #pragma GCC diagnostic ignored "-Wstringop-overflow"
        screen_memory[i] = ' ';
        screen_memory[i + 1] = screen_color;
    }
	screen_row = 0;
	screen_column = 0;
    screen_set_cursor(screen_row, screen_column);
}

inline int screen_rows() {
    return VGA_HEIGHT;
}

inline int screen_cols() {
    return VGA_WIDTH;
}

void screen_get_cursor(u8 *row, u8 *col) {
    /* Use the VGA ports to get the current cursor position
     * 1. Ask for high byte of the cursor offset (data 14)
     * 2. Ask for low byte (data 15)
     */
    // u16 offset = 0;
    // outb(REG_SCREEN_CTRL, 14);
    // offset += (u16)inb(REG_SCREEN_DATA) << 8;
    // outb(REG_SCREEN_CTRL, 15);
    // offset += inb(REG_SCREEN_DATA);
    // if (row != NULL)
    //     *row = offset / VGA_WIDTH;
    // if (col != NULL)
    //     *col = offset % VGA_WIDTH;

    // maybe accessing memory is faster than reading ports?
    if (row != NULL)
        *row = screen_row;
    if (col != NULL)
        *col = screen_column;
}

void screen_set_cursor(u8 row, u8 col) {
    screen_row = row;
    screen_column = col;

    u16 offset = row * VGA_WIDTH + col;    
    outb(REG_SCREEN_CTRL, 14);
    outb(REG_SCREEN_DATA, HIGH_BYTE(offset));
    outb(REG_SCREEN_CTRL, 15);
    outb(REG_SCREEN_DATA, LOW_BYTE(offset));
}

void screen_show_cursor() {
    // Enable cursor (start scanline 14, end scanline 15 for a typical block cursor)
    // This might vary based on the VGA card. Default values are often sufficient.
    outb(0x3D4, 0x0A);
    outb(0x3D5, (inb(0x3D5) & 0xC0) | 14); // Cursor Start Register
    outb(0x3D4, 0x0B);
    outb(0x3D5, (inb(0x3D5) & 0xE0) | 15); // Cursor End Register
}

void screen_hide_cursor() {
    // Disable cursor by moving it off-screen or setting start > end
    outb(0x3D4, 0x0A);
    outb(0x3D5, 0x20); // Set bit 5 to disable cursor
}

u8 screen_get_color() {
	return screen_color;
}

void screen_set_color(u8 color) {
	screen_color = color;
}

inline void screen_draw_char_at(char c, u8 color, u8 col, u8 row) {
    int index = (row * VGA_WIDTH + col) * 2;
	screen_memory[index++] = c;
    screen_memory[index++] = color;
}

void screen_draw_str_at(const char *str, u8 color, u8 col, u8 row) {
    int index = (row * VGA_WIDTH + col) * 2;
    while (*str != '\0') {
    	screen_memory[index++] = *str;
        screen_memory[index++] = color;
        str++;
    }
}

void screen_draw_full_row(char c, u8 color, u8 row) {
    for (int i = 0; i < VGA_WIDTH; i++)
        screen_draw_char_at(c, color, i, row);
}

void screen_copy_buffer_to_screen(char *buffer, int length, u8 col, u8 row) {
    int index = (row * VGA_WIDTH + col) * 2;
    while (length-- > 0) {
    	screen_memory[index++] = *buffer++;
    }
}


static void screen_scroll() {
    for (int i = 0; i < (VGA_WIDTH * (VGA_HEIGHT - 1)) * 2; i += 2) {
        screen_memory[i] = screen_memory[i + (VGA_WIDTH * 2)];
        screen_memory[i + 1] = screen_memory[i + 1 + (VGA_WIDTH * 2)];
    }
    for (int i = 0; i < VGA_WIDTH * 2; i += 2) {
        screen_memory[((VGA_HEIGHT - 1) * VGA_WIDTH) * 2 + i] = ' ';
    }
}

void screen_clear() {
    for (int i = 0; i < (VGA_WIDTH * VGA_HEIGHT) * 2; i += 2) {
        screen_memory[i] = ' ';
        screen_memory[i + 1] = screen_color;
    }
    screen_row = 0;
    screen_column = 0;
    screen_set_cursor(screen_row, screen_column);
}

static void screen_putchar(char c)
{
    if (c == '\n') {
    	if (++screen_row == VGA_HEIGHT) {
            screen_scroll();
            screen_row--;
        }
        screen_column = 0;
    } else if (c == '\r') {
        screen_column = 0;
    } else if (c == '\b') {
        if (screen_column > 0)
            screen_column--;
    } else if (c == '\t') {
        screen_column = ((screen_column / 8) + 1) * 8;
    } else {
        screen_draw_char_at(c, screen_color, screen_column, screen_row);
    	if (++screen_column == VGA_WIDTH) {
    		screen_column = 0;
    		if (++screen_row == VGA_HEIGHT) {
                screen_scroll();
                screen_row--;
            }
    	}
    }

    screen_set_cursor(screen_row, screen_column);
}

void screen_write(const char* data, int len)
{
    while (len-- > 0)
        screen_putchar(*data++);
}

void screen_panic_writer(const char* data)
{
    while (*data != '\0')
        screen_putchar(*data++);
}

void screen_log_appender(void *context, const char *str) {
    screen_write(str, strlen(str));
}

// printk() prints to screen directly using the driver
void printk(char *format, ...) {
    char buffer[128];

    va_list args;
    va_start(args, format);
    vsprintfn(buffer, sizeof(buffer), format, args);
    va_end(args);

    screen_write(buffer, strlen(buffer));
}


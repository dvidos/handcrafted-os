FILES = \
	font2c.c \
	functions.c \
	prepared_font.c \
	import_ttf.c \
	import_bdf.c \
	stb_truetype.c \
	preview.c


font2c: $(FILES)
	$(CC) -O2 -std=c99 -Wall -Wextra -g -o $@ $(FILES) -lm

clean:
	rm -f font2c

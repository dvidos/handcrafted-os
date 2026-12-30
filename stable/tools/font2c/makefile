FILES = font2c.c functions.c stb_truetype.c


# cc -O2 -std=c99 -Wall -Wextra font2c.c -o font2c -lm

font2c: $(FILES)
	$(CC) -O2 -std=c99 -Wall -Wextra -g -o $@ $(FILES) -lm

clean:
	rm -f font2c

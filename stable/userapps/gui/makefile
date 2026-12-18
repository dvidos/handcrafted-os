include ../user-config.mk

OUT=gui
FILES=gui.c
LDFLAGS += -lgfx -lgui

$(OUT): $(FILES) $(LIBC)
	$(CC) $(CFLAGS) -o $@ $(FILES) $(LDFLAGS)

clean:
	rm -f $(OUT)

.PHONY: install
install: $(OUT)
	mkdir -p $(BUILD_DIR)/rootfs/bin
	cp $(OUT) -t $(BUILD_DIR)/rootfs/bin


include ../user-config.mk

OUT=gserver
FILES=gserver.c
LDFLAGS := $(filter-out -lc,$(LDFLAGS)) -lgfx -lgui -lc

$(OUT): $(FILES) $(LIBC) $(LIBGUI) $(LIBGFX)
	$(CC) $(CFLAGS) -o $@ $(FILES) $(LDFLAGS)

clean:
	rm -f $(OUT)

.PHONY: install
install: $(OUT)
	mkdir -p $(BUILD_DIR)/rootfs/bin
	cp $(OUT) -t $(BUILD_DIR)/rootfs/bin


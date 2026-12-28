include ../../config.inc.mk
ifeq ($(strip $(BUILD_DIR)),)
    $(error BUILD_DIR is empty. Check your config.inc.mk)
endif


# pulls includes from both places (e.g. "#include <kernel/syscall.h>")
CFLAGS = -std=gnu99 -ffreestanding   \
	-nostdlib -nostdinc -fno-builtin \
	-Wall -Wextra -Werror  \
	-Wno-unused-parameter \
	-O2 -g \
	-I./include -I$(BUILD_DIR)/rootfs/usr/include

LIB_ARCHIVE=libgui.a
DIRNAME=gui
C_FILES = \
	$(wildcard src/*.c) \
	$(wildcard src/gui/*.c) \
	$(wildcard src/client/*.c) \
	$(wildcard src/server/*.c)

OBJ_FILES = $(C_FILES:.c=.o) 
DEP_FILES = $(C_FILES:.c=.d)


all: $(LIB_ARCHIVE)

$(LIB_ARCHIVE): $(OBJ_FILES) $(LIBC) $(LIBGFX)
	$(AR) rcs $@ $(OBJ_FILES)

%.o: %.c
	$(CROSS_CC) -MD -c $< -o $@ $(CFLAGS)

.PHONY: install
install: $(LIB_ARCHIVE)
	mkdir -p $(BUILD_DIR)/rootfs/usr/lib
	cp -a $(LIB_ARCHIVE) -t $(BUILD_DIR)/rootfs/usr/lib

.PHONY: install_headers
install_headers:
	mkdir -p $(BUILD_DIR)/rootfs/usr/include/$(DIRNAME)
	cp -ar include/* -t $(BUILD_DIR)/rootfs/usr/include/$(DIRNAME)

tests: $(LIB_ARCHIVE)
	# compile and run tests, against the library

clean:
	rm -f $(LIB_ARCHIVE) $(OBJ_FILES) $(LIBC_OBJ_DEPS)

# include depenedencies files, produced by "gcc -MD"
-include $(DEP_FILES)

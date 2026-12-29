include ../config.inc.mk


SUBDIRS := \
	libc \
	libaux \
	libgfx \
	libgui


# mark directories as phony to always build
.PHONY: $(SUBDIRS)

all: $(SUBDIRS)

$(SUBDIRS):
	make -C $@

.PHONY: install
install:
	for d in $(SUBDIRS); do \
		make -C $$d install; \
	done

.PHONY: install_headers
install_headers:
	for d in $(SUBDIRS); do \
		make -C $$d install_headers; \
	done

clean:
	for d in $(SUBDIRS); do \
		make -C $$d clean; \
	done

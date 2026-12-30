#EMU := qemu-system-x86_64
EMU := qemu-system-i386


# run configure.sh to generate the config.inc.mk file
include config.inc.mk


.PHONY: headers tools stage1 stage2 kernel libs userapps rootfs


default: image


config.inc.mk: ./tools/configure.sh
	./tools/configure.sh

config.inc.sh: ./tools/configure.sh
	./tools/configure.sh

config.inc.h: ./tools/configure.sh
	./tools/configure.sh

stage1:
	make -C stage1
	make -C stage1 install

stage2:
	make -C stage2
	make -C stage2 install

kernel:
	make -C kernel
	make -C kernel install
	make -C kernel install_headers


# as each lib builds on top of others (e.g. libs) 
# we need to build and move them to rootfs/usr/include in sequence

headers: 
	make -C kernel      install_headers
	make -C libs/libc   install_headers
	make -C libs/libaux install_headers
	make -C libs/libgfx install_headers
	make -C libs/libgui install_headers

libc:
	make -C libs/libc
	make -C libs/libc install
	make -C libs/libc install_headers

libaux:
	make -C libs/libaux
	make -C libs/libaux install
	make -C libs/libaux install_headers

libgfx:
	make -C libs/libgfx
	make -C libs/libgfx install
	make -C libs/libgfx install_headers

libgui:
	make -C libs/libgui
	make -C libs/libgui install
	make -C libs/libgui install_headers

userapps:
	make -C userapps
	make -C userapps install

tools:
	make -C tools

fonts: tools
	tools/make-fonts.sh

rootfs:
	tools/make-root-fs.sh

image: rootfs stage1 stage2 kernel libc libaux fonts libgfx libgui userapps tools
	tools/make-os-img.sh

run: run-sata
#run: run-with-cpu-diags


run-for-gdb: image
	# run "gdb kernel/kernel.elf", then "target remote :1234", then "tui enable"
	# then "hbreak *0x8000" <-- will break at entry of kernel (the _start symbol)
	# then "c" for continue, it will stop at "_start", then "s" to step into C and the file will appear!!!!
	# then: n=next, s=step, fin=finish, "until 45"=run-to-line, bt=stack, p=print ("set print pretty on"), ptype, 
	# "i lo"=info-locals, "i ar"=info-args, up/down the frames.
	# OR one can launch debugger on vscode for smooth ui!
	$(EMU) -s -S \
		-drive format=raw,file=os.img,if=none,id=disk0 \
		-device ahci,id=ahci0 \
		-device ide-hd,drive=disk0,bus=ahci0.0 \
		-serial stdio -m 4G

# SATA drive
run-sata: image
	$(EMU) \
		-drive format=raw,file=os.img,if=none,id=disk0 \
		-device ahci,id=ahci0 \
		-device ide-hd,drive=disk0,bus=ahci0.0 \
		-serial stdio -m 2G

# ATA / IDE drive
run-ide: image  
	$(EMU) -drive format=raw,file=os.img -serial stdio -m 4G


# lots of diagnostics about the CPU
run-with-cpu-diags: image
	$(EMU) -drive format=raw,file=os.img -m 4G -serial stdio -d int,cpu_reset,guest_errors -no-reboot -no-shutdown -D qemu.log

clean: config.inc.mk
	make -C tools    clean
	make -C libs     clean
	make -C userapps clean
	make -C stage1   clean
	make -C stage2   clean
	make -C kernel   clean
	rm -rf ./build
	rm -f config.inc.mk config.inc.h config.inc.sh os.img

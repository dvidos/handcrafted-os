# roadmap



## Immediate next steps

* Implement 2-3 graphical apps?
  * Perhaps a calendar, a clock
  * Use this as opportunity to make libgfx / libgui more complete
  * Improve graphics with 9-tiles, window borders, shadows, menus etc


* Refactor proc into a table with vtable and defined dependencies
* Improve trap handlers (page error, GPF, interrupt trap etc)
* Use /bin/init as opportunity:
  * Create a parsing.c for parsing text (lines, tokens, line comments etc)
  * Create a list.c for dynamic ArrayLists
  * Maybe add cmd line arguments options to /bin/init, so we can tell it to stop or restart something?
* Fix the error (improve the proc <--> vmm integration)
  * `1.443 PG_ALLOC  page_allocator.c:213 WARN   Asked to release a memory with an already free page, addr=0x2bf9000, num_pages=1`
* Improve dyntable, maybe rename, convert all static arrays into dynamic ones.
* Refactor graphics, tons of opportunities: improve memcpy32, improve ctx push/pop, etc.




## Later

* Make all kernel unit tests pass, pass unit test context in there (e.g. name of test), convert to EXCLUDE_UNIT_TESTS for intellisense.
* Make all usertests pass, expand them
* Shape up the shell a bit, so it works ok
* Minimum editor (kilo), edit files, persist from session to session
* In order to start a graphics manager:
  * ~~IPC~~
  * ~~Shareable physical memory pages~~
* Make VFS vtable driven, with dependencies
* Many Graphical UIs (including NextSTEP & MacOS) are here: http://toastytech.com/guis/indexapple.html


Two prongs:

1. Depth first: build new things (grahpics, editor) exploratory
2. Breadth first: cover all bases (e.g. symlinks) before moving on

The former is more fun...



## still missing

* ~~IPC~~
* signals & handling them
* soft links on filesystem
* devfs

Then the following efforts are possible

* ~~Graphics environment (user-land compositor, IPC, shared mem)~~
* VT100-emulator, and pty devices, in order to create console windows.
* Porting of a small shell like `sash`, or `dash` if we prefer more posix
* Porting of a small C compiler, such as `tcc` which can create ELF executables
* Porting of a small editor, such as `kilo`, `pico`, `nano`, early `elvis` etc
* Porting of `bmake`, BSD's portable make
* Porting of `busybox` (requires posix affinity, provides about 50 tools for a usable system, including shell, editor, etc) - this would create an already usable system
* Bring in and port my interpreter, make it a default for scripts etc.
* Networking using ethernet
* If graphics + network, port a small browser, e.g. `NetSurf`
* Make the system self-sustained, compile kernel et all with bmake and tcc, tools for selection at boot.

Target set of commands:

* ls, cp, mv, mkdir, rmdir, touch
* echo, grep, cat
* clear, stty
* make
* true, false
* ps, free, top, etc
* tar, hexdump
* kill, reboot (through init)
* man (!!!)

## far future, possible library with

* high level programming functionalities (entities, persistence, events)
* Primitives: strings, numbers, booleans, blobs.
* Containers: hashtables, maps, lists, queues, tries, trees, etc.
* Predicates & functional approach
* Parsing/formatting json, yaml
* Key/Value store engine


## completed

* ~~GUI foundation~~
  * ~~Physical pages sharing~~
  * ~~IPC for communicating with gui server~~
  * ~~Graphics primitives~~
  * ~~Fonts and text rendering~~
* ~~Lots of debugging functionality, until we connected vscode debugger~~
* ~~Make the sfs_tool to generate image~~
* ~~Make and verify: fork(), execve(), spawn(), wait(), waitpid(), _exit(), elf loader, syscalls~~
* ~~Make and put the tiniest executables, into the image~~
* ~~Then bring in libc, on top of syscalls, make unit tests~~
* ~~Then bring in the basic programs from : init, shell, edit, etc.~~
* ~~kernel/libc/uapi --> libc/include/kernel --> rootfs/include/kernel~~

* ~~porting sash~~
  * ~~merge branch to main~~
  * ~~fix wait(), waitpid() and read() to not use EAGAIN~~
  * ~~continue with keyboard input, now that we can unblock~~
  * ~~implement readdir()~~
  * ~~keyboard driver + input~~
  * ~~implement O_CREATE etc~~
  * ~~implement attributes, owners, groups~~

* ~~Move from nursery to root, move root to graveyard~~
* ~~make PMM support retain/release page, for shared memory~~
* ~~make VMM support shared memory~~


# Abstractions to target at some point

* Logger & appender
* Physical memory pages pool (with reference counter)
* Memory region - mappable, assignable, copiable, allocatable, releasable, extendable, etc
* Random sized heap allocator
* Output text stream (for debug, etc)
* Block device (disks, partitions)
* Screen (output, scroll, color, cursor, etc)
* File (open/read/write/close) - composability of UI, processes etc?

# roadmap



## Immediate next steps

* Start GUI work.
  * ~~Make /bin/init smart to understand text mode vs graphics mode.~~
  * ~~Use shared memory (shm_create/open/close)~~
  * ~~Service Registry to discover the graphics server pid~~
    * ~~proc_svc() functions.~~
    * ~~expose them via libc~~
  * ~~IPC for the control plane~~
    * ~~functions already exist, expose ipc_xxx() from libc~~
  * ~~Shared memory for the data plane~~
    * ~~proc_shm() functions, shm_id per process, translated from the sending pid to the receiving.~~
    * ~~expose them via libc~~
  * ~~Protocol to bring things together~~
    * ~~gserver registers itself, mallocs the main buffer that will use for fast bliting.~~
    * ~~gdemo grabs the pid and sends a message to server: MSG_SURFACE_CREATE~~
    * the ~~server creates and maps shm buffer, replies the shm_id to client.~~
    * ~~gdemo receives shm_id, maps to its own virtual address space~~
    * ~~At some point, gdemo draws on the buffer, calls gserver:MSG_SURFACE_COMMIT with full dirty rect~~
    * ~~gserver validates, blits into the buffer, then onto framebuffer, and replies.~~
    * upon exiting, gdemo notifies server MSG_SURFACE_DESTROY, unmaps the shared memory, destroys own id
    * gserver unmaps and destroys client's surface / shared memory.
    * on exit, gserver and unregisters the service (though this is not happening...)
* Improve trap handlers (page error, GPF, interrupt trap etc)
* See if int3 in user process can trigger VSCode breakpoint in the trap handler.
* Use /bin/init as opportunity:
  * Create a parsing.c for parsing text (lines, tokens, line comments etc)
  * Create a list.c for dynamic ArrayLists
  * Maybe add cmd line arguments options to /bin/init, so we can tell it to stop or restart something?
* Fix the error (improve the proc <--> vmm integration)
  * `1.443 PG_ALLOC  page_allocator.c:213 WARN   Asked to release a memory with an already free page, addr=0x2bf9000, num_pages=1`
* Improve dyntable, maybe rename, convert all static arrays into dynamic ones.




## Later

* Make all kernel unit tests pass, pass unit test context in there (e.g. name of test), convert to EXCLUDE_UNIT_TESTS for intellisense.
* Make all usertests pass, expand them
* Shape up the shell a bit, so it works ok
* Minimum editor (kilo), edit files, persist from session to session
* In order to start a graphics manager:
  * ~~IPC~~
  * ~~Shareable physical memory pages~~
* Make VFS vtable driven, with dependencies


Two prongs:

1. Depth first: build new things (grahpics, editor) exploratory
2. Breadth first: cover all bases (e.g. symlinks) before moving on

The former is more fun...


## idea

Maybe make interfaces within the kernel? Things that code can depend on?
An output stream, or a logger, or a memory allocator, etc.



## still missing

* IPC
* signals & handling them
* soft links on filesystem
* devfs

Then the following efforts are possible

* Graphics environment (user-land compositor, IPC, shared mem)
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

# uap (user api)

This folder to contain headers exported externally.
Typically libc will use them and expose them to user apps.

They are the stable API of the kernel.
Everything here will endup in the `/usr/include/kernel` directory.

They should use only simple types, not internal ones.
For uint32_t one can use:

```c
#define __UINT32_TYPE__ __os_u32  // or 'u32' or similar
```

Examples are:

* structures for stat, time, dirent, 
* signal numbers, 
* syscall numbers,
* error codes, 
* file mode bits, open flags, seek flags,
* keyboard scan codes etc



## Files needed

To implement a pience of functionality, exported via libc to user land (e.g. service registry), the following are needed:

* Export enums, types, structs, that will be visible to applications, in a header file in `./kernel/include/uapi`
* Implement header file for kernel (e.g. in `./kernel/services`). This include file shall include the `"../include/uapi/xxx.h"` exports file mentioned above.
* Implement source file for kernel (e.g. in `./kernel/services`). This file includes the kernel header and any other utilities (e.g. `string`, `kheap`, etc).
* Assign syscall numbers in `./kernel/include/uapi/syscall.h`
* Handle syscall numbers using `static inline sys_*` functions in `./kernel/syscall/syscall.c`
* Create header file in appropriate folder of **libc**, e.g. `./include/hcos/yyy.h`, if it applies to our OS only. This header file shall include the *uapi* header as `#include <kernel/xxx.h>`, to see the shared structures.
* Update the `libc_internal.h` header, to include both the `<kernel/xxx.h>` file, and the libc header file (`"../include/hcos/yyy.h"`).
* Create source file in **libc**, in the corresponding folder, e.g. maybe in `./src/hcos`. This file should include the `"../libc_internal.h"` header.
* Write the libc functions to call the corresponding `syscall()` numbers.
* Any app wanting to use libc's functionality will include `<hcos/xxx.h>` and write code.

To summarize:

* Kernel
  * Exported structs in `include/uapi/xxx.h`
  * Internal header in `./domain/zzz.h`, includes `"../include/uapi/xxx.h"`
  * Internal source in `./domain/zzz.c`, includes `"zzz.h"`

* Kernel (syscall)
  * Syscall numbers in `include/uapi/syscall.h`
  * Call delegation in `syscall/syscall.c`

* Libc
  * Header file in `include/hcos/yyy.h`, includes `<kernel/xxx.h>`
  * Header `libc_internal.h` includes `"../include/hcos/yyy.h`
  * Source file in `src/hcos/yyy.c`, includes `libc_internal.h`

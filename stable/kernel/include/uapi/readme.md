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


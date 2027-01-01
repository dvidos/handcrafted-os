#pragma once
// minimal definitions shared between kernel, libc, tools etc.



#ifdef __HOST_SYSTEM__

    // these definitions below for compiling on the host system
    // for example the sfs_tool cli tool
    #include <stdint.h>
    #include <stdbool.h>
    #include <stddef.h>

    typedef uint8_t u8;
    typedef uint16_t u16;
    typedef uint32_t u32;
    typedef uint64_t u64;

    typedef int8_t i8;
    typedef int16_t i16;
    typedef int32_t i32;
    typedef int64_t i64;

#else

    // these definitions below for kernel, libc, user apps etc

    typedef unsigned char u8;
    typedef unsigned short int u16;
    typedef unsigned long int u32;
    typedef unsigned long long int u64;

    typedef signed char i8;
    typedef signed short int i16;
    typedef signed long int i32;
    typedef signed long long int i64;

#endif

// in both cases, these must be specific sizes
_Static_assert(sizeof(u8)  == 1, "u8  is expected to have a size of 1 byte");
_Static_assert(sizeof(u16) == 2, "u16 is expected to have a size of 2 bytes");
_Static_assert(sizeof(u32) == 4, "u32 is expected to have a size of 4 bytes");
_Static_assert(sizeof(u64) == 8, "u64 is expected to have a size of 8 bytes");
_Static_assert(sizeof(i8)   == 1, "i8   is expected to have a size of 1 byte");
_Static_assert(sizeof(i16)  == 2, "i16  is expected to have a size of 2 bytes");
_Static_assert(sizeof(i32)  == 4, "i32  is expected to have a size of 4 bytes");
_Static_assert(sizeof(i64)  == 8, "i64  is expected to have a size of 8 bytes");


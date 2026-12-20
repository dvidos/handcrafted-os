#ifndef _KHEAP_H
#define _KHEAP_H

#include "../../include/ctypes.h"


// naive effort, needs to rewrite completely
void init_kernel_heap(void *heap_start, size_t heap_size);

// define DEBUG_HEAP_OPS to help debugging overflows
void *__kmalloc(size_t size, char *expl, char *file, uint16_t line);
char *__kstrdup(const char *str, char *file, uint16_t line);
void *__krealloc(void *old_ptr, size_t new_size, char *expl, char *file, uint16_t line);

// checks magic numbers and logs possible overflow/underflow
void __kcheck(void *ptr, char *name, char *file, int line);

void kfree(void *ptr);

uint32_t kernel_heap_total_size();
uint32_t kernel_heap_free_size();
uint32_t kernel_heap_block_size();

void kernel_heap_dump();
void __kernel_heap_verify(char *file, int line);


#define DEBUG_HEAP_OPS  1
#ifdef DEBUG_HEAP_OPS
    #define kmalloc(size)          __kmalloc(size, #size, __FILE__, __LINE__)
    #define krealloc(old, size)    __krealloc(old, size, #size, __FILE__, __LINE__)
    #define kcheck(ptr, name)      __kcheck(ptr, name, __FILE__, __LINE__)
    #define kernel_heap_verify()   __kernel_heap_verify(__FILE__, __LINE__)
    #define kstrdup(str)           __kstrdup(str, __FILE__, __LINE__)
#else
    #define kmalloc(size)          __kmalloc(size, NULL, NULL, 0)
    #define krealloc(old, size)    __krealloc(old, size, NULL, NULL, 0)
    #define kcheck(ptr, name)      ((void)0)
    #define kernel_heap_verify()   ((void)0)
    #define kstrdup(str)           __kstrdup(str, NULL, NULL)
#endif






#endif

#ifndef _OSK_MM_H_
#define _OSK_MM_H_

#include "types.h"

/* 初始化物理页帧分配器与内核堆 */
void mm_init(uintptr_t heap_start, size_t heap_size);

/* 页级分配与释放（4KB 对齐） */
void *mm_alloc_pages(size_t count);
void  mm_free_pages(void *ptr, size_t count);

/* 字节级内核动态内存分配 */
void *kmalloc(size_t size);
void  kfree(void *ptr);

/* 内存统计信息 */
size_t mm_free_bytes(void);

#endif /* _OSK_MM_H_ */

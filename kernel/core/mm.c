/*
 * kernel/core/mm.c
 * 物理页帧分配器与字节级动态内存管理器（支持 4KB 页对齐与空闲块回收）。
 */
#include "mm.h"
#include "kprintf.h"

typedef struct mem_block {
    size_t            size;
    struct mem_block *next;
    int               free;
} mem_block_t;

static uintptr_t g_heap_base = 0;
static uintptr_t g_heap_end  = 0;
static uintptr_t g_page_bump = 0;
static mem_block_t *g_free_list = NULL;

void mm_init(uintptr_t heap_start, size_t heap_size) {
    g_heap_base = ALIGN_UP(heap_start, PAGE_SIZE);
    g_heap_end  = g_heap_base + ALIGN_DOWN(heap_size, PAGE_SIZE);
    g_page_bump = g_heap_base;
    g_free_list = NULL;
}

void *mm_alloc_pages(size_t count) {
    if (count == 0) return NULL;
    size_t bytes = count * PAGE_SIZE;
    uintptr_t aligned = ALIGN_UP(g_page_bump, PAGE_SIZE);
    if (aligned + bytes > g_heap_end) {
        return NULL;
    }
    g_page_bump = aligned + bytes;
    kmemset((void *)aligned, 0, bytes);
    return (void *)aligned;
}

void mm_free_pages(void *ptr, size_t count) {
    /* 页级释放预留位：后续可扩展位图/伙伴系统页回收 */
    (void)ptr;
    (void)count;
}

void *kmalloc(size_t size) {
    if (size == 0) return NULL;
    size = ALIGN_UP(size, 16);

    mem_block_t *cur = g_free_list;
    while (cur) {
        if (cur->free && cur->size >= size) {
            cur->free = 0;
            return (void *)(cur + 1);
        }
        cur = cur->next;
    }

    size_t total = ALIGN_UP(sizeof(mem_block_t) + size, PAGE_SIZE);
    mem_block_t *blk = (mem_block_t *)mm_alloc_pages(total / PAGE_SIZE);
    if (!blk) return NULL;

    blk->size = total - sizeof(mem_block_t);
    blk->free = 0;
    blk->next = g_free_list;
    g_free_list = blk;
    return (void *)(blk + 1);
}

void kfree(void *ptr) {
    if (!ptr) return;
    mem_block_t *blk = ((mem_block_t *)ptr) - 1;
    blk->free = 1;
}

size_t mm_free_bytes(void) {
    if (g_page_bump >= g_heap_end) return 0;
    return (size_t)(g_heap_end - g_page_bump);
}

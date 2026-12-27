#ifndef _OSK_TYPES_H_
#define _OSK_TYPES_H_

typedef unsigned char      uint8_t;
typedef unsigned short     uint16_t;
typedef unsigned int       uint32_t;
typedef unsigned long long uint64_t;

typedef signed char        int8_t;
typedef signed short       int16_t;
typedef signed int         int32_t;
typedef signed long long   int64_t;

typedef uint64_t           usize_t;
typedef int64_t            isize_t;
typedef uint64_t           uintptr_t;
typedef int64_t            intptr_t;
typedef uint64_t           size_t;
typedef int64_t            ssize_t;
typedef int32_t            pid_t;

#define NULL ((void *)0)
#define true  1
#define false 0
typedef int bool;

#define PAGE_SHIFT 12
#define PAGE_SIZE  (1UL << PAGE_SHIFT)
#define PAGE_MASK  (~(PAGE_SIZE - 1UL))

#define ALIGN_UP(x, a)   (((x) + ((a) - 1UL)) & ~((a) - 1UL))
#define ALIGN_DOWN(x, a) ((x) & ~((a) - 1UL))
#define MIN(a, b)        ((a) < (b) ? (a) : (b))
#define MAX(a, b)        ((a) > (b) ? (a) : (b))

#define PACKED __attribute__((packed))
#define ALIGNED(n) __attribute__((aligned(n)))

#endif /* _OSK_TYPES_H_ */

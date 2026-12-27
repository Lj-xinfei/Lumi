#ifndef _OSK_KPRINTF_H_
#define _OSK_KPRINTF_H_

#include "types.h"

void kputs(const char *s);
void kprintf(const char *fmt, ...);
void kpanic(const char *msg) __attribute__((noreturn));

/* 独立 freestanding 字符串与内存函数 */
void  *kmemset(void *dst, int c, size_t n);
void  *kmemcpy(void *dst, const void *src, size_t n);
void  *kmemmove(void *dst, const void *src, size_t n);
int    kmemcmp(const void *a, const void *b, size_t n);
size_t kstrlen(const char *s);
int    kstrcmp(const char *a, const char *b);
int    kstrncmp(const char *a, const char *b, size_t n);
char  *kstrcpy(char *dst, const char *src);
char  *kstrncpy(char *dst, const char *src, size_t n);
char  *kstrchr(const char *s, int c);
int    kends_with(const char *str, const char *suffix);

#endif /* _OSK_KPRINTF_H_ */

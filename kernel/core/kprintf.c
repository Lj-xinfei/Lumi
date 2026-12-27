/*
 * kernel/core/kprintf.c
 * 独立 freestanding 串口格式化输出与基础内存/字符串库函数。
 */
#include "kprintf.h"
#include "hal.h"
#include <stdarg.h>

void kputs(const char *s) {
    if (!s) return;
    while (*s) {
        if (*s == '\n') hal_putchar('\r');
        hal_putchar(*s++);
    }
}

static void print_uint(uint64_t val, int base, int is_signed) {
    static const char digits[] = "0123456789abcdef";
    char buf[32];
    int i = 0;

    if (is_signed && (int64_t)val < 0) {
        hal_putchar('-');
        val = (uint64_t)(-(int64_t)val);
    }
    if (val == 0) {
        hal_putchar('0');
        return;
    }
    while (val > 0 && i < (int)sizeof(buf)) {
        buf[i++] = digits[val % (uint64_t)base];
        val /= (uint64_t)base;
    }
    while (i > 0) {
        hal_putchar(buf[--i]);
    }
}

void kprintf(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);

    for (const char *p = fmt; p && *p; p++) {
        if (*p != '%') {
            if (*p == '\n') hal_putchar('\r');
            hal_putchar(*p);
            continue;
        }
        p++;
        int long_cnt = 0;
        while (*p == 'l') {
            long_cnt++;
            p++;
        }
        switch (*p) {
        case 'd':
        case 'i': {
            int64_t v = (long_cnt >= 1) ? va_arg(ap, long long) : (int64_t)va_arg(ap, int);
            print_uint((uint64_t)v, 10, 1);
            break;
        }
        case 'u': {
            uint64_t v = (long_cnt >= 1) ? va_arg(ap, unsigned long long) : (uint64_t)va_arg(ap, unsigned int);
            print_uint(v, 10, 0);
            break;
        }
        case 'x':
        case 'p': {
            uint64_t v = (*p == 'p' || long_cnt >= 1) ? va_arg(ap, unsigned long long) : (uint64_t)va_arg(ap, unsigned int);
            print_uint(v, 16, 0);
            break;
        }
        case 's': {
            const char *s = va_arg(ap, const char *);
            kputs(s ? s : "(null)");
            break;
        }
        case 'c': {
            char c = (char)va_arg(ap, int);
            hal_putchar(c);
            break;
        }
        case '%':
            hal_putchar('%');
            break;
        default:
            hal_putchar('%');
            hal_putchar(*p);
            break;
        }
    }
    va_end(ap);
}

void kpanic(const char *msg) {
    kprintf("\n[KERNEL PANIC] %s\n", msg ? msg : "unknown");
    hal_shutdown();
}

void *kmemset(void *dst, int c, size_t n) {
    uint8_t *d = (uint8_t *)dst;
    for (size_t i = 0; i < n; i++) d[i] = (uint8_t)c;
    return dst;
}

void *kmemcpy(void *dst, const void *src, size_t n) {
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    for (size_t i = 0; i < n; i++) d[i] = s[i];
    return dst;
}

void *kmemmove(void *dst, const void *src, size_t n) {
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    if (d < s) {
        for (size_t i = 0; i < n; i++) d[i] = s[i];
    } else if (d > s) {
        for (size_t i = n; i > 0; i--) d[i - 1] = s[i - 1];
    }
    return dst;
}

int kmemcmp(const void *a, const void *b, size_t n) {
    const uint8_t *p = (const uint8_t *)a;
    const uint8_t *q = (const uint8_t *)b;
    for (size_t i = 0; i < n; i++) {
        if (p[i] != q[i]) return (int)p[i] - (int)q[i];
    }
    return 0;
}

size_t kstrlen(const char *s) {
    size_t n = 0;
    while (s && s[n]) n++;
    return n;
}

int kstrcmp(const char *a, const char *b) {
    while (*a && (*a == *b)) { a++; b++; }
    return (int)(uint8_t)*a - (int)(uint8_t)*b;
}

int kstrncmp(const char *a, const char *b, size_t n) {
    for (size_t i = 0; i < n; i++) {
        if (a[i] != b[i] || a[i] == '\0') return (int)(uint8_t)a[i] - (int)(uint8_t)b[i];
    }
    return 0;
}

char *kstrcpy(char *dst, const char *src) {
    char *r = dst;
    while ((*dst++ = *src++) != '\0') {}
    return r;
}

char *kstrncpy(char *dst, const char *src, size_t n) {
    size_t i = 0;
    for (; i < n && src[i] != '\0'; i++) dst[i] = src[i];
    for (; i < n; i++) dst[i] = '\0';
    return dst;
}

char *kstrchr(const char *s, int c) {
    while (*s) {
        if (*s == (char)c) return (char *)s;
        s++;
    }
    return (c == 0) ? (char *)s : NULL;
}

int kends_with(const char *str, const char *suffix) {
    size_t ls = kstrlen(str);
    size_t lf = kstrlen(suffix);
    if (lf > ls) return 0;
    return kstrcmp(str + (ls - lf), suffix) == 0;
}

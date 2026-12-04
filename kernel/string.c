/* SPDX-License-Identifier: MIT */
#include <stddef.h>
#include <stdint.h>

/*
 * Compilers are allowed to emit calls to memcpy/memmove/memset/memcmp even in
 * freestanding code (struct copies, zero-initialisers), so the kernel must
 * provide them. The implementations are deliberately plain byte loops; the
 * attribute stops GCC from turning them back into calls to themselves.
 */
#if defined(__GNUC__) && !defined(__clang__)
#define NO_IDIOMS __attribute__((optimize("no-tree-loop-distribute-patterns")))
#else
#define NO_IDIOMS
#endif

NO_IDIOMS void *memset(void *dst, int value, size_t n) {
    uint8_t *d = dst;
    while (n--) *d++ = (uint8_t)value;
    return dst;
}

NO_IDIOMS void *memcpy(void *restrict dst, const void *restrict src, size_t n) {
    uint8_t *d = dst;
    const uint8_t *s = src;
    while (n--) *d++ = *s++;
    return dst;
}

NO_IDIOMS void *memmove(void *dst, const void *src, size_t n) {
    uint8_t *d = dst;
    const uint8_t *s = src;
    if (d == s || n == 0) return dst;
    if (d < s) {
        while (n--) *d++ = *s++;
    } else {
        d += n; s += n;
        while (n--) *--d = *--s;
    }
    return dst;
}

NO_IDIOMS int memcmp(const void *a, const void *b, size_t n) {
    const uint8_t *x = a, *y = b;
    for (; n; --n, ++x, ++y)
        if (*x != *y) return *x < *y ? -1 : 1;
    return 0;
}

/*
 * strlen is required by the freestanding kernel as well.  GCC may lower an
 * explicit __builtin_strlen() call to an external strlen symbol even when
 * -fno-builtin is used for the rest of the translation unit.
 */
size_t strlen(const char *s) {
    const char *p = s;
    if (!p) return 0;
    while (*p) ++p;
    return (size_t)(p - s);
}

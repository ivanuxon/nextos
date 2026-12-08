/* SPDX-License-Identifier: MIT */
#include "nap.h"
#include <stddef.h>

#define NAP_LINE_MAX 127

/* ---- manifest schema: one row per allowed key ---- */

struct nap_field {
    const char *key;
    size_t offset;      /* where the value lives inside struct nap_manifest */
    size_t capacity;    /* 0 = value is checked, not stored (format) */
};

#define FIELD(k, member) \
    { k, offsetof(struct nap_manifest, member), sizeof(((struct nap_manifest *)0)->member) }

static const struct nap_field fields[] = {
    { "format", 0, 0 },
    FIELD("name",         name),
    FIELD("version",      version),
    FIELD("architecture", architecture),
    FIELD("entry",        entry),
    FIELD("description",  description),
};

#define FIELD_COUNT (sizeof fields / sizeof fields[0])
#define ALL_FIELDS_SEEN ((1u << FIELD_COUNT) - 1u)

/* ---- helpers ---- */

static int str_eq(const char *a, const char *b) {
    while (*a && *a == *b) { ++a; ++b; }
    return *a == *b;
}

/* Does line[0..len) equal the NUL-terminated key? */
static int key_matches(const char *line, size_t len, const char *key) {
    size_t i = 0;
    while (i < len && key[i] && line[i] == key[i]) ++i;
    return i == len && key[i] == 0;
}

static void copy_value(char *dst, const char *src, size_t len) {
    for (size_t i = 0; i < len; ++i) dst[i] = src[i];
    dst[len] = 0;
}

static int is_lower(char c) { return c >= 'a' && c <= 'z'; }
static int is_digit(char c) { return c >= '0' && c <= '9'; }
static int is_alpha(char c) { return is_lower(c) || (c >= 'A' && c <= 'Z'); }

/* ---- value validators ---- */

/* lowercase letters, digits and single hyphens; no leading/trailing hyphen */
static int valid_name(const char *s) {
    if (!*s || *s == '-') return 0;
    int previous_dash = 0;
    for (; *s; ++s) {
        int dash = *s == '-';
        if (!is_lower(*s) && !is_digit(*s) && !dash) return 0;
        if (dash && previous_dash) return 0;
        previous_dash = dash;
    }
    return !previous_dash;
}

/* MAJOR.MINOR.PATCH, decimal, no leading zeros */
static int valid_version(const char *s) {
    unsigned components = 0;
    const char *part = s;
    for (;; ++s) {
        if (is_digit(*s)) continue;
        if (*s != '.' && *s != 0) return 0;
        size_t len = (size_t)(s - part);
        if (!len || (len > 1 && part[0] == '0')) return 0;
        ++components;
        if (*s == 0) break;
        if (components >= 3) return 0;      /* a 4th component would follow */
        part = s + 1;
    }
    return components == 3;
}

/* relative path of safe segments: no empty, "." or ".." segment, no backslash */
static int valid_entry(const char *s) {
    if (!*s || *s == '/') return 0;
    const char *segment = s;
    for (;; ++s) {
        if (*s == '/' || *s == 0) {
            size_t n = (size_t)(s - segment);
            if (!n || (n == 1 && segment[0] == '.') ||
                (n == 2 && segment[0] == '.' && segment[1] == '.'))
                return 0;
            if (*s == 0) return 1;
            segment = s + 1;
        } else if (!is_alpha(*s) && !is_digit(*s) && *s != '_' && *s != '-' && *s != '.') {
            return 0;
        }
    }
}

/* ---- public API ---- */

const char *nap_demo_manifest(void) {
    return "format=NAP1\n"
           "name=hello\n"
           "version=0.1.0\n"
           "architecture=x86_64\n"
           "entry=bin/hello\n"
           "description=Example package manifest for NextOS\n";
}

enum nap_result nap_parse_manifest(const char *text, struct nap_manifest *out) {
    if (!text || !out || !*text) return NAP_ERR_EMPTY;

    struct nap_manifest parsed = {0};
    unsigned seen = 0;
    const char *p = text;

    while (*p) {
        /* Read one line (LF or CRLF terminated; the last line may lack it). */
        char line[NAP_LINE_MAX + 1];
        size_t n = 0;
        while (*p && *p != '\n') {
            if (n == NAP_LINE_MAX) return NAP_ERR_LINE_TOO_LONG;
            line[n++] = *p++;
        }
        if (*p == '\n') ++p;
        if (n && line[n - 1] == '\r') --n;
        if (!n) continue;                           /* blank line */

        size_t eq = 0;
        while (eq < n && line[eq] != '=') ++eq;
        if (eq == 0 || eq == n) return NAP_ERR_SYNTAX;

        size_t index = 0;
        while (index < FIELD_COUNT && !key_matches(line, eq, fields[index].key)) ++index;
        if (index == FIELD_COUNT) return NAP_ERR_UNKNOWN_KEY;

        const struct nap_field *field = &fields[index];
        if (seen & (1u << index)) return NAP_ERR_DUPLICATE_KEY;
        seen |= 1u << index;

        const char *value = line + eq + 1;
        size_t value_len = n - eq - 1;

        if (field->capacity == 0) {                 /* format=NAP1 */
            if (value_len != 4 || value[0] != 'N' || value[1] != 'A' ||
                value[2] != 'P' || value[3] != '1')
                return NAP_ERR_BAD_FORMAT;
        } else {
            if (!value_len) return NAP_ERR_EMPTY_VALUE;
            if (value_len >= field->capacity) return NAP_ERR_VALUE_TOO_LONG;
            copy_value((char *)&parsed + field->offset, value, value_len);
        }
    }

    if (seen != ALL_FIELDS_SEEN) return NAP_ERR_MISSING_FIELD;
    if (!valid_name(parsed.name)) return NAP_ERR_BAD_NAME;
    if (!valid_version(parsed.version)) return NAP_ERR_BAD_VERSION;
    if (!str_eq(parsed.architecture, "x86_64") && !str_eq(parsed.architecture, "any"))
        return NAP_ERR_BAD_ARCH;
    if (!valid_entry(parsed.entry)) return NAP_ERR_BAD_ENTRY;

    *out = parsed;
    return NAP_OK;
}

const char *nap_result_string(enum nap_result result) {
    switch (result) {
    case NAP_OK:                 return "корректный манифест";
    case NAP_ERR_EMPTY:          return "пустой ввод";
    case NAP_ERR_LINE_TOO_LONG:  return "слишком длинная строка";
    case NAP_ERR_SYNTAX:         return "ожидался формат ключ=значение";
    case NAP_ERR_UNKNOWN_KEY:    return "неизвестный ключ";
    case NAP_ERR_DUPLICATE_KEY:  return "повторяющийся ключ";
    case NAP_ERR_VALUE_TOO_LONG: return "слишком длинное значение";
    case NAP_ERR_EMPTY_VALUE:    return "пустое значение";
    case NAP_ERR_BAD_FORMAT:     return "неподдерживаемый формат (ожидался NAP1)";
    case NAP_ERR_BAD_NAME:       return "недопустимое имя пакета";
    case NAP_ERR_BAD_VERSION:    return "недопустимая версия (ожидался формат x.y.z)";
    case NAP_ERR_BAD_ARCH:       return "архитектура не поддерживается";
    case NAP_ERR_BAD_ENTRY:      return "небезопасный или недопустимый путь запуска";
    case NAP_ERR_MISSING_FIELD:  return "отсутствует обязательное поле";
    }
    return "неизвестная ошибка разбора";
}

#include "nap.h"
#include <stddef.h>

#define NAP_LINE_MAX 127

static int str_eq(const char *a, const char *b) {
    while (*a && *b && *a == *b) { ++a; ++b; }
    return *a == 0 && *b == 0;
}

static int key_eq(const char *line, size_t key_len, const char *key) {
    size_t i = 0;
    while (i < key_len && key[i] && line[i] == key[i]) ++i;
    return i == key_len && key[i] == 0;
}

static int copy_value(char *dst, size_t cap, const char *src, size_t len) {
    if (!len || len >= cap) return 0;
    for (size_t i = 0; i < len; ++i) dst[i] = src[i];
    dst[len] = 0;
    return 1;
}

static int valid_name(const char *s) {
    if (!*s || *s == '-') return 0;
    int previous_dash = 0;
    for (; *s; ++s) {
        int dash = *s == '-';
        if (!( (*s >= 'a' && *s <= 'z') ||
               (*s >= '0' && *s <= '9') || dash)) return 0;
        if (dash && previous_dash) return 0;
        previous_dash = dash;
    }
    return !previous_dash;
}

static int valid_version(const char *s) {
    unsigned components = 0;
    const char *part = s;
    if (!*s) return 0;
    for (;; ++s) {
        if ((*s >= '0' && *s <= '9')) continue;
        if (*s == '.' || *s == 0) {
            size_t len = (size_t)(s - part);
            if (!len || (len > 1 && part[0] == '0')) return 0;
            ++components;
            if (*s == 0) break;
            if (components >= 3) return 0;
            part = s + 1;
            continue;
        }
        return 0;
    }
    return components == 3;
}

static int valid_entry(const char *s) {
    if (!*s || *s == '/' || *s == '\\') return 0;
    const char *segment = s;
    for (; ; ++s) {
        if (*s == '\\') return 0;
        if (*s == '/' || *s == 0) {
            size_t n = (size_t)(s - segment);
            if (!n || (n == 1 && segment[0] == '.') ||
                (n == 2 && segment[0] == '.' && segment[1] == '.'))
                return 0;
            if (*s == 0) break;
            segment = s + 1;
        } else if (!( (*s >= 'a' && *s <= 'z') ||
                      (*s >= 'A' && *s <= 'Z') ||
                      (*s >= '0' && *s <= '9') ||
                      *s == '_' || *s == '-' || *s == '.')) return 0;
    }
    return 1;
}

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
    struct nap_manifest parsed = {{0},{0},{0},{0},{0}};
    unsigned seen = 0;
    const char *p = text;

    while (*p) {
        char line[NAP_LINE_MAX + 1];
        size_t n = 0;
        while (*p && *p != '\n') {
            if (n == NAP_LINE_MAX) return NAP_ERR_LINE_TOO_LONG;
            line[n++] = *p++;
        }
        if (*p == '\n') ++p;
        if (n && line[n - 1] == '\r') --n;
        line[n] = 0;
        if (!n) continue;

        size_t eq = 0;
        while (eq < n && line[eq] != '=') ++eq;
        if (eq == 0 || eq == n) return NAP_ERR_SYNTAX;

        unsigned bit;
        char *dst;
        size_t cap;
        if (eq == 6 && key_eq(line, eq, "format")) { bit=1u<<0; dst=0; cap=0; }
        else if (eq == 4 && key_eq(line, eq, "name")) { bit=1u<<1; dst=parsed.name; cap=sizeof(parsed.name); }
        else if (eq == 7 && key_eq(line, eq, "version")) { bit=1u<<2; dst=parsed.version; cap=sizeof(parsed.version); }
        else if (eq == 12 && key_eq(line, eq, "architecture")) { bit=1u<<3; dst=parsed.architecture; cap=sizeof(parsed.architecture); }
        else if (eq == 5 && key_eq(line, eq, "entry")) { bit=1u<<4; dst=parsed.entry; cap=sizeof(parsed.entry); }
        else if (eq == 11 && key_eq(line, eq, "description")) { bit=1u<<5; dst=parsed.description; cap=sizeof(parsed.description); }
        else return NAP_ERR_UNKNOWN_KEY;

        if (seen & bit) return NAP_ERR_DUPLICATE_KEY;
        seen |= bit;
        const char *value = line + eq + 1;
        size_t value_len = n - eq - 1;
        if (bit == (1u<<0)) {
            if (value_len != 4 || value[0]!='N' || value[1]!='A' ||
                value[2]!='P' || value[3]!='1') return NAP_ERR_BAD_FORMAT;
        } else if (!copy_value(dst, cap, value, value_len)) {
            return NAP_ERR_VALUE_TOO_LONG;
        }
    }

    if (seen != 0x3Fu) return NAP_ERR_MISSING_FIELD;
    if (!valid_name(parsed.name)) return NAP_ERR_BAD_NAME;
    if (!valid_version(parsed.version)) return NAP_ERR_BAD_VERSION;
    if (!(str_eq(parsed.architecture, "x86_64") ||
          str_eq(parsed.architecture, "any"))) return NAP_ERR_BAD_ARCH;
    if (!valid_entry(parsed.entry)) return NAP_ERR_BAD_ENTRY;

    *out = parsed;
    return NAP_OK;
}

const char *nap_result_string(enum nap_result result) {
    switch (result) {
        case NAP_OK: return "valid manifest";
        case NAP_ERR_EMPTY: return "empty input";
        case NAP_ERR_LINE_TOO_LONG: return "line too long";
        case NAP_ERR_SYNTAX: return "expected key=value";
        case NAP_ERR_UNKNOWN_KEY: return "unknown key";
        case NAP_ERR_DUPLICATE_KEY: return "duplicate key";
        case NAP_ERR_VALUE_TOO_LONG: return "value too long or empty";
        case NAP_ERR_BAD_FORMAT: return "unsupported format (expected NAP1)";
        case NAP_ERR_BAD_NAME: return "invalid package name";
        case NAP_ERR_BAD_VERSION: return "invalid version (expected x.y.z)";
        case NAP_ERR_BAD_ARCH: return "unsupported architecture";
        case NAP_ERR_BAD_ENTRY: return "unsafe or invalid entry path";
        case NAP_ERR_MISSING_FIELD: return "required field missing";
        default: return "unknown parser error";
    }
}

/* SPDX-License-Identifier: MIT */
#ifndef NEXTOS_NAP_H
#define NEXTOS_NAP_H

/*
 * NAP (Next Application Package) manifest parser. Freestanding: no libc.
 * The manifest format is documented in nap/FORMAT.md.
 */

/* Buffer sizes include the terminating NUL. */
#define NAP_NAME_SIZE         32
#define NAP_VERSION_SIZE      24
#define NAP_ARCH_SIZE         16
#define NAP_ENTRY_SIZE        64
#define NAP_DESCRIPTION_SIZE  96

struct nap_manifest {
    char name[NAP_NAME_SIZE];
    char version[NAP_VERSION_SIZE];
    char architecture[NAP_ARCH_SIZE];
    char entry[NAP_ENTRY_SIZE];
    char description[NAP_DESCRIPTION_SIZE];
};

enum nap_result {
    NAP_OK = 0,
    NAP_ERR_EMPTY,
    NAP_ERR_LINE_TOO_LONG,
    NAP_ERR_SYNTAX,
    NAP_ERR_UNKNOWN_KEY,
    NAP_ERR_DUPLICATE_KEY,
    NAP_ERR_VALUE_TOO_LONG,
    NAP_ERR_BAD_FORMAT,
    NAP_ERR_BAD_NAME,
    NAP_ERR_BAD_VERSION,
    NAP_ERR_BAD_ARCH,
    NAP_ERR_BAD_ENTRY,
    NAP_ERR_MISSING_FIELD,
    NAP_ERR_EMPTY_VALUE
};

/* The built-in example manifest (identical to nap/examples/hello/manifest.nap). */
const char *nap_demo_manifest(void);

/*
 * Parse and validate a NUL-terminated manifest. On NAP_OK, *out is filled in;
 * on any error *out is left untouched.
 */
enum nap_result nap_parse_manifest(const char *text, struct nap_manifest *out);

/* Human-readable, static description of a result code. */
const char *nap_result_string(enum nap_result result);

#endif

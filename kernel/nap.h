#ifndef NEXTOS_NAP_H
#define NEXTOS_NAP_H

struct nap_manifest {
    char name[32];
    char version[24];
    char architecture[16];
    char entry[64];
    char description[96];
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
    NAP_ERR_MISSING_FIELD
};

const char *nap_demo_manifest(void);
enum nap_result nap_parse_manifest(const char *text, struct nap_manifest *out);
const char *nap_result_string(enum nap_result result);

#endif

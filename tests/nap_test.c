#include <stdio.h>
#include <string.h>
#include "nap.h"

static int expect(const char *label, const char *manifest, enum nap_result wanted) {
    struct nap_manifest parsed;
    enum nap_result got = nap_parse_manifest(manifest, &parsed);
    if (got != wanted) {
        printf("FAIL %s: got %s, wanted %s\n", label,
               nap_result_string(got), nap_result_string(wanted));
        return 1;
    }
    printf("PASS %s\n", label);
    return 0;
}

int main(void) {
    int failures = 0;
    const char *valid = nap_demo_manifest();
    failures += expect("demo manifest", valid, NAP_OK);
    failures += expect("duplicate field",
        "format=NAP1\nname=hello\nname=other\nversion=1.0.0\n"
        "architecture=any\nentry=bin/app\ndescription=demo\n",
        NAP_ERR_DUPLICATE_KEY);
    failures += expect("path traversal",
        "format=NAP1\nname=hello\nversion=1.0.0\narchitecture=any\n"
        "entry=../app\ndescription=demo\n",
        NAP_ERR_BAD_ENTRY);
    failures += expect("invalid semantic version",
        "format=NAP1\nname=hello\nversion=01.0.0\narchitecture=any\n"
        "entry=bin/app\ndescription=demo\n",
        NAP_ERR_BAD_VERSION);
    failures += expect("unsupported architecture",
        "format=NAP1\nname=hello\nversion=1.0.0\narchitecture=arm64\n"
        "entry=bin/app\ndescription=demo\n",
        NAP_ERR_BAD_ARCH);
    failures += expect("missing required field",
        "format=NAP1\nname=hello\nversion=1.0.0\narchitecture=any\n"
        "entry=bin/app\n",
        NAP_ERR_MISSING_FIELD);
    failures += expect("unknown key",
        "format=NAP1\nname=hello\nversion=1.0.0\narchitecture=any\n"
        "entry=bin/app\ndescription=demo\nvendor=test\n",
        NAP_ERR_UNKNOWN_KEY);

    struct nap_manifest parsed;
    if (nap_parse_manifest(valid, &parsed) != NAP_OK ||
        strcmp(parsed.name, "hello") || strcmp(parsed.entry, "bin/hello")) {
        puts("FAIL parsed fields");
        ++failures;
    } else puts("PASS parsed fields");
    return failures ? 1 : 0;
}

/* SPDX-License-Identifier: MIT */
#include <stdio.h>
#include <string.h>
#include "check.h"
#include "nap.h"

/* Build a manifest with one value overridden, for table-driven cases. */
#define BASE_HEAD "format=NAP1\nname=hello\n"
#define BASE_TAIL "architecture=any\nentry=bin/app\ndescription=demo\n"

static void expect(const char *label, const char *manifest, enum nap_result wanted) {
    struct nap_manifest parsed;
    enum nap_result got = nap_parse_manifest(manifest, &parsed);
    ++check_total;
    if (got != wanted) {
        ++check_failures;
        printf("FAIL %s: got \"%s\", wanted \"%s\"\n", label,
               nap_result_string(got), nap_result_string(wanted));
    }
}

static void with_version(const char *label, const char *version, enum nap_result wanted) {
    char buf[256];
    snprintf(buf, sizeof buf, BASE_HEAD "version=%s\n" BASE_TAIL, version);
    expect(label, buf, wanted);
}

static void with_name(const char *label, const char *name, enum nap_result wanted) {
    char buf[256];
    snprintf(buf, sizeof buf, "format=NAP1\nname=%s\nversion=1.0.0\n" BASE_TAIL, name);
    expect(label, buf, wanted);
}

static void with_entry(const char *label, const char *entry, enum nap_result wanted) {
    char buf[256];
    snprintf(buf, sizeof buf,
             BASE_HEAD "version=1.0.0\narchitecture=any\nentry=%s\ndescription=demo\n", entry);
    expect(label, buf, wanted);
}

static void test_valid(void) {
    expect("demo manifest", nap_demo_manifest(), NAP_OK);
    expect("no trailing newline",
           "format=NAP1\nname=hello\nversion=1.0.0\narchitecture=any\n"
           "entry=bin/app\ndescription=demo", NAP_OK);
    expect("CRLF line endings",
           "format=NAP1\r\nname=hello\r\nversion=1.0.0\r\narchitecture=x86_64\r\n"
           "entry=bin/app\r\ndescription=demo\r\n", NAP_OK);
    expect("blank lines are ignored",
           "\nformat=NAP1\n\nname=hello\nversion=1.0.0\n\narchitecture=any\n"
           "entry=bin/app\ndescription=demo\n\n", NAP_OK);
    expect("any key order",
           "description=demo\nentry=bin/app\narchitecture=any\nversion=1.0.0\n"
           "name=hello\nformat=NAP1\n", NAP_OK);
    expect("'=' inside a value",
           "format=NAP1\nname=hello\nversion=1.0.0\narchitecture=any\n"
           "entry=bin/app\ndescription=a=b\n", NAP_OK);
}

static void test_values(void) {
    with_version("version 0.0.0", "0.0.0", NAP_OK);
    with_version("version 10.20.30", "10.20.30", NAP_OK);
    with_version("version leading zero", "01.0.0", NAP_ERR_BAD_VERSION);
    with_version("version two parts", "1.0", NAP_ERR_BAD_VERSION);
    with_version("version four parts", "1.0.0.0", NAP_ERR_BAD_VERSION);
    with_version("version empty part", "1..0", NAP_ERR_BAD_VERSION);
    with_version("version trailing dot", "1.0.", NAP_ERR_BAD_VERSION);
    with_version("version letters", "1.0.x", NAP_ERR_BAD_VERSION);
    with_version("version pre-release", "1.0.0-rc1", NAP_ERR_BAD_VERSION);

    with_name("name with dashes", "my-cool-app2", NAP_OK);
    with_name("name uppercase", "Hello", NAP_ERR_BAD_NAME);
    with_name("name underscore", "my_app", NAP_ERR_BAD_NAME);
    with_name("name leading dash", "-app", NAP_ERR_BAD_NAME);
    with_name("name trailing dash", "app-", NAP_ERR_BAD_NAME);
    with_name("name double dash", "a--b", NAP_ERR_BAD_NAME);
    with_name("name with space", "my app", NAP_ERR_BAD_NAME);

    with_entry("entry nested", "bin/tools/run.sh", NAP_OK);
    with_entry("entry dotfile", "bin/.hidden", NAP_OK);
    with_entry("entry traversal", "../app", NAP_ERR_BAD_ENTRY);
    with_entry("entry traversal in the middle", "bin/../../app", NAP_ERR_BAD_ENTRY);
    with_entry("entry absolute", "/bin/app", NAP_ERR_BAD_ENTRY);
    with_entry("entry dot segment", "bin/./app", NAP_ERR_BAD_ENTRY);
    with_entry("entry empty segment", "bin//app", NAP_ERR_BAD_ENTRY);
    with_entry("entry trailing slash", "bin/", NAP_ERR_BAD_ENTRY);
    with_entry("entry backslash", "bin\\app", NAP_ERR_BAD_ENTRY);
    with_entry("entry space", "bin/my app", NAP_ERR_BAD_ENTRY);

    expect("architecture arm64",
           BASE_HEAD "version=1.0.0\narchitecture=arm64\nentry=bin/app\ndescription=demo\n",
           NAP_ERR_BAD_ARCH);
    expect("architecture case matters",
           BASE_HEAD "version=1.0.0\narchitecture=X86_64\nentry=bin/app\ndescription=demo\n",
           NAP_ERR_BAD_ARCH);
}

static void test_structure(void) {
    expect("NULL-like empty input", "", NAP_ERR_EMPTY);
    expect("duplicate field",
           "format=NAP1\nname=hello\nname=other\nversion=1.0.0\n" BASE_TAIL, NAP_ERR_DUPLICATE_KEY);
    expect("duplicate format",
           "format=NAP1\nformat=NAP1\nname=hello\nversion=1.0.0\n" BASE_TAIL, NAP_ERR_DUPLICATE_KEY);
    expect("missing required field",
           "format=NAP1\nname=hello\nversion=1.0.0\narchitecture=any\nentry=bin/app\n",
           NAP_ERR_MISSING_FIELD);
    expect("only a format line", "format=NAP1\n", NAP_ERR_MISSING_FIELD);
    expect("unknown key",
           BASE_HEAD "version=1.0.0\n" BASE_TAIL "vendor=test\n", NAP_ERR_UNKNOWN_KEY);
    expect("key prefix is not a key",
           "format=NAP1\nnam=hello\n", NAP_ERR_UNKNOWN_KEY);
    expect("key is case sensitive",
           "Format=NAP1\n", NAP_ERR_UNKNOWN_KEY);
    expect("line without '='", "format=NAP1\nname\n", NAP_ERR_SYNTAX);
    expect("empty key", "=value\n", NAP_ERR_SYNTAX);
    expect("wrong format version",
           "format=NAP2\nname=hello\nversion=1.0.0\n" BASE_TAIL, NAP_ERR_BAD_FORMAT);
    expect("empty format value",
           "format=\nname=hello\nversion=1.0.0\n" BASE_TAIL, NAP_ERR_BAD_FORMAT);
    expect("empty value",
           "format=NAP1\nname=\nversion=1.0.0\n" BASE_TAIL, NAP_ERR_EMPTY_VALUE);
    expect("lone CR line is blank",
           "\r\nformat=NAP1\nname=hello\nversion=1.0.0\n" BASE_TAIL, NAP_OK);
}

static void test_limits(void) {
    char name[64], buf[512], longline[300];

    /* name[] holds 31 characters plus the NUL. */
    memset(name, 'a', 31); name[31] = 0;
    with_name("name at capacity", name, NAP_OK);
    memset(name, 'a', 32); name[32] = 0;
    with_name("name over capacity", name, NAP_ERR_VALUE_TOO_LONG);

    /* description[] holds 95 characters plus the NUL. */
    memset(longline, 'd', 95); longline[95] = 0;
    snprintf(buf, sizeof buf,
             "format=NAP1\nname=hello\nversion=1.0.0\narchitecture=any\nentry=bin/app\n"
             "description=%s\n", longline);
    expect("description at capacity", buf, NAP_OK);
    memset(longline, 'd', 96); longline[96] = 0;
    snprintf(buf, sizeof buf,
             "format=NAP1\nname=hello\nversion=1.0.0\narchitecture=any\nentry=bin/app\n"
             "description=%s\n", longline);
    expect("description over capacity", buf, NAP_ERR_VALUE_TOO_LONG);

    /* A single line may not exceed 127 characters. */
    memset(longline, 'x', 200); longline[200] = 0;
    snprintf(buf, sizeof buf, "format=NAP1\nname=hello\nversion=1.0.0\n%s\n", longline);
    expect("line too long", buf, NAP_ERR_LINE_TOO_LONG);
}

static void test_output(void) {
    struct nap_manifest m;
    memset(&m, 0x5A, sizeof m);
    ++check_total;
    if (nap_parse_manifest(nap_demo_manifest(), &m) != NAP_OK) {
        ++check_failures; puts("FAIL demo parse");
        return;
    }
    CHECK_STR(m.name, "hello");
    CHECK_STR(m.version, "0.1.0");
    CHECK_STR(m.architecture, "x86_64");
    CHECK_STR(m.entry, "bin/hello");
    CHECK_STR(m.description, "Example package manifest for NextOS");

    /* A failed parse must not modify the caller's structure. */
    struct nap_manifest before = m;
    CHECK(nap_parse_manifest("format=NAP1\nname=Bad\n", &m) != NAP_OK);
    CHECK(memcmp(&before, &m, sizeof m) == 0);
    CHECK(nap_parse_manifest(BASE_HEAD "version=bad\n" BASE_TAIL, &m) == NAP_ERR_BAD_VERSION);
    CHECK(memcmp(&before, &m, sizeof m) == 0);

    CHECK(nap_parse_manifest(NULL, &m) == NAP_ERR_EMPTY);
    CHECK(nap_parse_manifest("format=NAP1\n", NULL) == NAP_ERR_EMPTY);
}

static void test_strings(void) {
    /* Every result code has its own non-empty message. */
    for (int a = NAP_OK; a <= NAP_ERR_EMPTY_VALUE; a++) {
        const char *sa = nap_result_string((enum nap_result)a);
        CHECK(sa && *sa && strcmp(sa, "неизвестная ошибка разбора") != 0);
        for (int b = a + 1; b <= NAP_ERR_EMPTY_VALUE; b++)
            CHECK(strcmp(sa, nap_result_string((enum nap_result)b)) != 0);
    }
    CHECK_STR(nap_result_string((enum nap_result)999), "неизвестная ошибка разбора");
}

/* The shipped example file must stay in sync with the built-in manifest. */
static void test_example_file(void) {
    FILE *f = fopen("nap/examples/hello/manifest.nap", "rb");
    ++check_total;
    if (!f) { ++check_failures; puts("FAIL cannot open nap/examples/hello/manifest.nap (run from repo root)"); return; }
    char buf[512];
    size_t n = fread(buf, 1, sizeof buf - 1, f);
    fclose(f);
    buf[n] = 0;
    CHECK_STR(buf, nap_demo_manifest());
}

int main(void) {
    test_valid();
    test_values();
    test_structure();
    test_limits();
    test_output();
    test_strings();
    test_example_file();
    return check_report("nap_test");
}

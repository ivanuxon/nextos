/* SPDX-License-Identifier: MIT */
#include "check.h"
#include "lang.h"
static void test_language_switch(void) {
    nextos_lang_set(NEXTOS_LANG_RU);
    CHECK_INT(nextos_lang_is_english(), 0);
    CHECK_STR(nextos_tr("РУССКИЙ", "ENGLISH"), "РУССКИЙ");
    nextos_lang_set(NEXTOS_LANG_EN);
    CHECK_INT(nextos_lang_is_english(), 1);
    CHECK_STR(nextos_tr("РУССКИЙ", "ENGLISH"), "ENGLISH");
    nextos_lang_set((enum nextos_language)99);
    CHECK_INT(nextos_lang_is_english(), 0);
}
int main(void) {
    test_language_switch();
    return check_report("lang_test");
}

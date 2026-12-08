/* SPDX-License-Identifier: MIT */
#include "lang.h"
static enum nextos_language current_language = NEXTOS_LANG_RU;
void nextos_lang_set(enum nextos_language language) {
    current_language = language == NEXTOS_LANG_EN ? NEXTOS_LANG_EN : NEXTOS_LANG_RU;
}
enum nextos_language nextos_lang_get(void) { return current_language; }
int nextos_lang_is_english(void) { return current_language == NEXTOS_LANG_EN; }
const char *nextos_tr(const char *ru, const char *en) {
    return nextos_lang_is_english() ? en : ru;
}

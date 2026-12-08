/* SPDX-License-Identifier: MIT */
#ifndef NEXTOS_LANG_H
#define NEXTOS_LANG_H
enum nextos_language { NEXTOS_LANG_RU = 0, NEXTOS_LANG_EN = 1 };
void nextos_lang_set(enum nextos_language language);
enum nextos_language nextos_lang_get(void);
int nextos_lang_is_english(void);
const char *nextos_tr(const char *ru, const char *en);
#endif

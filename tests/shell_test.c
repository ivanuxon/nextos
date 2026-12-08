/* SPDX-License-Identifier: MIT */
#include "check.h"
#include "input.h"
#include "shell.h"

static struct shell sh;

/* Type a string; '\n' presses Enter. Returns the last non-NONE action. */
static enum shell_action type(const char *s) {
    enum shell_action result = SHELL_ACTION_NONE;
    for (; *s; ++s) {
        enum shell_action a = shell_key(&sh, (unsigned char)*s);
        if (a != SHELL_ACTION_NONE) result = a;
    }
    return result;
}

static const char *last(void) { return shell_log_line(&sh, shell_log_count(&sh) - 1); }
static const char *line_from_end(unsigned n) { return shell_log_line(&sh, shell_log_count(&sh) - 1 - n); }

static int log_contains(const char *needle) {
    for (unsigned i = 0; i < shell_log_count(&sh); i++)
        if (strstr(shell_log_line(&sh, i), needle)) return 1;
    return 0;
}

static void fresh(void) { shell_init(&sh); }

static void test_basic_commands(void) {
    fresh();
    type("hostname\n");
    CHECK_STR(line_from_end(1), "C:\\NEXTOS> hostname");
    CHECK_STR(last(), "nextos");

    type("whoami\n");
    CHECK_STR(last(), "guest");

    type("bogus\n");
    CHECK_STR(last(), "Неизвестная команда. Введите HELP.");

    type("uname\n");
    CHECK(log_contains("автономный код на C"));
}

static void test_case_and_spaces(void) {
    fresh();
    type("HELP\n");                 /* the help text says "Type HELP": uppercase must work */
    CHECK(log_contains("ECHO — вывести"));

    fresh();
    type("   HoStNaMe   \n");
    CHECK_STR(last(), "nextos");

    fresh();
    type("echo   Hello   World  \n");
    CHECK_STR(last(), "Hello   World  ");   /* text after the command word is kept verbatim */

    fresh();
    type("echo\n");
    CHECK_STR(last(), "");

    fresh();
    type("   \n");                   /* blank line: echoed, nothing runs */
    CHECK_INT(shell_log_count(&sh), 1);
}

static void test_nap(void) {
    fresh();
    type("nap\n");
    CHECK(log_contains("пакет приложений NextOS"));

    fresh();
    type("NAP LIST\n");
    CHECK_STR(last(), "hello");

    fresh();
    type("nap validate\n");
    CHECK(log_contains("Проверка манифеста NAP1: успешно"));

    fresh();
    type("nap info hello\n");
    CHECK(log_contains("версия:       0.1.0"));
    CHECK(log_contains("запуск:       bin/hello"));
    CHECK(log_contains("Example package manifest for NextOS"));

    fresh();
    type("nap info nothing\n");
    CHECK_STR(last(), "Неизвестный пакет: nothing");

    fresh();
    type("nap frobnicate\n");
    CHECK(log_contains("Использование: NAP"));
    type("nap info\n");
    CHECK_STR(last(), "Использование: NAP [LIST | INFO <имя> | VALIDATE]");
}

static void test_power_actions(void) {
    fresh();
    CHECK_INT(type("shutdown\n"), SHELL_ACTION_POWEROFF);
    CHECK_STR(last(), "Выключение...");
    CHECK_INT(type("reboot\n"), SHELL_ACTION_REBOOT);
    CHECK_STR(last(), "Перезагрузка...");
    CHECK_INT(type("help\n"), SHELL_ACTION_NONE);
}

static void test_editing(void) {
    fresh();
    type("abc");
    shell_key(&sh, '\b');
    CHECK_STR(sh.input, "ab");
    shell_key(&sh, '\b'); shell_key(&sh, '\b'); shell_key(&sh, '\b');   /* extra backspaces are safe */
    CHECK_STR(sh.input, "");
    shell_key(&sh, 1);              /* control characters are ignored */
    shell_key(&sh, 200);
    shell_key(&sh, 0x1F);
    CHECK_STR(sh.input, "");

    /* Input is capped so that prompt + input always fit one log line. */
    for (int i = 0; i < SHELL_INPUT_MAX + 20; i++) shell_key(&sh, 'x');
    CHECK_INT(sh.input_len, SHELL_INPUT_MAX);
    shell_key(&sh, '\n');
    CHECK_INT(strlen(line_from_end(1)), strlen(SHELL_PROMPT) + SHELL_INPUT_MAX);   /* echo not truncated */
    CHECK(strlen(SHELL_PROMPT) + SHELL_INPUT_MAX < SHELL_LOG_COLS);
}


static void test_russian_input(void) {
    fresh();
    shell_key(&sh, KEY_UNICODE_BASE + 0x041F); /* П */
    shell_key(&sh, KEY_UNICODE_BASE + 0x0440); /* р */
    CHECK_STR(sh.input, "Пр");
    CHECK_INT(sh.input_len, 4);
    shell_key(&sh, '\b');
    CHECK_STR(sh.input, "П");
    CHECK_INT(sh.input_len, 2);
}


static void test_russian_command_alias(void) {
    static const unsigned codepoints[] = {0x0441,0x043F,0x0440,0x0430,0x0432,0x043A,0x0430}; /* справка */
    fresh();
    for (unsigned i = 0; i < sizeof(codepoints)/sizeof(codepoints[0]); ++i)
        shell_key(&sh, KEY_UNICODE_BASE + (int)codepoints[i]);
    shell_key(&sh, '\n');
    CHECK(log_contains("СПРАВКА:"));
}

static void test_history(void) {
    fresh();
    type("history\n");              /* a command is recorded before it runs */
    CHECK_STR(last(), "  1  history");

    fresh();
    type("whoami\n");
    type("hostname\n");
    type("\n");                     /* empty line must not disturb history */
    type("   \n");
    CHECK_INT(sh.history_count, 2);

    shell_key(&sh, KEY_UP);
    CHECK_STR(sh.input, "hostname");
    shell_key(&sh, KEY_UP);
    CHECK_STR(sh.input, "whoami");
    shell_key(&sh, KEY_UP);         /* stays on the oldest entry */
    CHECK_STR(sh.input, "whoami");
    shell_key(&sh, KEY_DOWN);
    CHECK_STR(sh.input, "hostname");
    shell_key(&sh, KEY_DOWN);       /* past the newest: back to the empty draft */
    CHECK_STR(sh.input, "");
    CHECK_INT(sh.input_len, 0);
    shell_key(&sh, KEY_DOWN);       /* harmless when not browsing */
    CHECK_STR(sh.input, "");

    /* The text typed before browsing is restored. */
    type("ec");
    shell_key(&sh, KEY_UP);
    CHECK_STR(sh.input, "hostname");
    shell_key(&sh, KEY_DOWN);
    CHECK_STR(sh.input, "ec");

    /* Recalled commands can be edited and run. */
    fresh();
    type("echo one\n");
    shell_key(&sh, KEY_UP);
    shell_key(&sh, '\b'); shell_key(&sh, '\b'); shell_key(&sh, '\b');
    type("two\n");
    CHECK_STR(last(), "two");

    /* Up on an empty history does nothing. */
    fresh();
    shell_key(&sh, KEY_UP);
    CHECK_STR(sh.input, "");
}

static void test_history_list_and_limits(void) {
    fresh();
    type("whoami\n"); type("whoami\n"); type("whoami\n");
    CHECK_INT(sh.history_count, 1);             /* consecutive duplicates collapse */

    fresh();
    char cmd[] = "echo a\n";
    for (int i = 0; i < SHELL_HISTORY + 3; i++) { cmd[5] = (char)('a' + i); type(cmd); }
    CHECK_INT(sh.history_count, SHELL_HISTORY);
    shell_key(&sh, KEY_UP);
    CHECK_STR(sh.input, "echo k");              /* newest kept... */
    for (int i = 0; i < SHELL_HISTORY + 2; i++) shell_key(&sh, KEY_UP);
    CHECK_STR(sh.input, "echo d");              /* ...oldest three (a, b, c) dropped */

    shell_init(&sh);
    type("whoami\n"); type("hostname\n");
    type("history\n");
    CHECK_STR(line_from_end(2), "  1  whoami");
    CHECK_STR(line_from_end(1), "  2  hostname");
    CHECK_STR(last(), "  3  history");
}

static void test_log_ring(void) {
    fresh();
    char text[32];
    for (int i = 0; i < SHELL_LOG_LINES + 10; i++) {
        text[0] = 'L'; text[1] = (char)('0' + (i / 10) % 10); text[2] = (char)('0' + i % 10); text[3] = 0;
        shell_print(&sh, text);
    }
    CHECK_INT(shell_log_count(&sh), SHELL_LOG_LINES);
    CHECK_STR(shell_log_line(&sh, 0), "L10");                       /* first 10 scrolled out */
    CHECK_STR(last(), "L73");
    CHECK_STR(shell_log_line(&sh, SHELL_LOG_LINES), "");            /* out of range is safe */

    shell_clear(&sh);
    CHECK_INT(shell_log_count(&sh), 0);
    shell_print(&sh, "after clear");
    CHECK_STR(shell_log_line(&sh, 0), "after clear");

    /* Long lines are truncated, never overflow. */
    char big[300];
    memset(big, 'z', sizeof big - 1); big[sizeof big - 1] = 0;
    shell_print(&sh, big);
    CHECK_INT(strlen(last()), SHELL_LOG_COLS - 1);

    type("cls\n");
    CHECK_INT(shell_log_count(&sh), 0);
    type("clear\n");
    CHECK_INT(shell_log_count(&sh), 0);
}

int main(void) {
    test_basic_commands();
    test_case_and_spaces();
    test_nap();
    test_power_actions();
    test_editing();
    test_russian_input();
    test_russian_command_alias();
    test_history();
    test_history_list_and_limits();
    test_log_ring();
    return check_report("shell_test");
}

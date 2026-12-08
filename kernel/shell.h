/* SPDX-License-Identifier: MIT */
#ifndef NEXTOS_SHELL_H
#define NEXTOS_SHELL_H

/*
 * Command-line shell: input line editing, history, command execution and the
 * scroll-back log. It never touches hardware, so it is fully host-testable;
 * actions that need the machine (power off, reboot) are returned to the caller.
 */

#define SHELL_PROMPT      "C:\\NEXTOS> "
#define SHELL_LOG_LINES   64
#define SHELL_LOG_COLS    160    /* includes the terminating NUL */
#define SHELL_INPUT_MAX   60    /* prompt + input still fits in one log line */
#define SHELL_HISTORY     8

enum shell_action {
    SHELL_ACTION_NONE = 0,
    SHELL_ACTION_POWEROFF,
    SHELL_ACTION_REBOOT
};

struct shell {
    char log[SHELL_LOG_LINES][SHELL_LOG_COLS];
    unsigned log_start;                 /* ring buffer: index of the oldest line */
    unsigned log_count;

    char input[SHELL_INPUT_MAX + 1];
    unsigned input_len;

    char history[SHELL_HISTORY][SHELL_INPUT_MAX + 1];
    unsigned history_count;
    int history_pos;                    /* -1 = not browsing */
    char cwd[96];
    char draft[SHELL_INPUT_MAX + 1];    /* input saved while browsing history */
};

void shell_init(struct shell *sh);

/* Append one line to the log (truncated to SHELL_LOG_COLS-1 characters). */
void shell_print(struct shell *sh, const char *text);
void shell_clear(struct shell *sh);

/* Log access: index 0 is the oldest retained line. */
unsigned shell_log_count(const struct shell *sh);
const char *shell_log_line(const struct shell *sh, unsigned index);

/* Feed one key code (see input.h). Pressing Enter runs the command line. */
enum shell_action shell_key(struct shell *sh, int key);

#endif

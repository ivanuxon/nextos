/* SPDX-License-Identifier: MIT */
#include "shell.h"
#include "app.h"
#include "input.h"
#include "nap.h"
#include "vfs.h"
#include <stddef.h>

#define MAX_ARGS 8

/* ---- small string helpers (no libc in the kernel) ---- */

static char lower(char c) {
    return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
}

/* Case-insensitive equality. */
static int ieq(const char *a, const char *b) {
    while (*a && *b) {
        if (lower(*a) != lower(*b)) return 0;
        ++a; ++b;
    }
    return *a == 0 && *b == 0;
}

static int seq(const char *a, const char *b) {
    while (*a && *b && *a == *b) { ++a; ++b; }
    return *a == 0 && *b == 0;
}

static void copy_str(char *dst, size_t cap, const char *src) {
    size_t n = 0;
    while (src[n] && n + 1 < cap) { dst[n] = src[n]; ++n; }
    dst[n] = 0;
}

static int is_space(char c) { return c == ' ' || c == '\t'; }

/* ---- log ---- */

void shell_init(struct shell *sh) {
    sh->log_start = 0;
    sh->log_count = 0;
    sh->input[0] = 0;
    sh->input_len = 0;
    sh->history_count = 0;
    sh->history_pos = -1;
    sh->draft[0] = 0;
    copy_str(sh->cwd, sizeof sh->cwd, "/home/guest");
    vfs_init();
}

void shell_clear(struct shell *sh) {
    sh->log_start = 0;
    sh->log_count = 0;
}

void shell_print(struct shell *sh, const char *text) {
    unsigned slot;
    if (sh->log_count < SHELL_LOG_LINES) {
        slot = (sh->log_start + sh->log_count++) % SHELL_LOG_LINES;
    } else {                                    /* full: overwrite the oldest line */
        slot = sh->log_start;
        sh->log_start = (sh->log_start + 1) % SHELL_LOG_LINES;
    }
    copy_str(sh->log[slot], SHELL_LOG_COLS, text);
}

unsigned shell_log_count(const struct shell *sh) {
    return sh->log_count;
}

const char *shell_log_line(const struct shell *sh, unsigned index) {
    if (index >= sh->log_count) return "";
    return sh->log[(sh->log_start + index) % SHELL_LOG_LINES];
}

/* Print "<label><value>" as one line. */
static void print_pair(struct shell *sh, const char *label, const char *value) {
    char buf[SHELL_LOG_COLS];
    size_t n = 0;
    while (*label && n + 1 < sizeof buf) buf[n++] = *label++;
    while (*value && n + 1 < sizeof buf) buf[n++] = *value++;
    buf[n] = 0;
    shell_print(sh, buf);
}

/* ---- commands ---- */

struct command_line {
    const char *raw_args;       /* text after the command word, as typed */
    char *argv[MAX_ARGS];       /* argv[0] is the command word */
    int argc;
};

static void cmd_help(struct shell *sh) {
    shell_print(sh, "HELP  CLS  ECHO text  ABOUT  UNAME");
    shell_print(sh, "LS DIR CD PWD MKDIR TOUCH CAT WRITE RM TREE");
    shell_print(sh, "APPS RUN NAP LIST/INFO/VALIDATE INSTALL");
    shell_print(sh, "WHOAMI  HOSTNAME  HISTORY");
    shell_print(sh, "NAP LIST  NAP INFO HELLO  NAP VALIDATE");
    shell_print(sh, "SHUTDOWN  REBOOT");
}

static void cmd_history(struct shell *sh) {
    for (unsigned i = 0; i < sh->history_count; i++) {
        char label[] = "  1  ";
        label[2] = (char)('1' + i);     /* SHELL_HISTORY <= 9 */
        print_pair(sh, label, sh->history[i]);
    }
}

static void cmd_nap(struct shell *sh, const struct command_line *cl) {
    if (cl->argc == 1) {
        shell_print(sh, "NAP = Next Application Package");
        shell_print(sh, "Commands: NAP LIST / INFO <name> / VALIDATE / INSTALL <name>");
        return;
    }

    struct nap_manifest pkg;
    enum nap_result result = nap_parse_manifest(nap_demo_manifest(), &pkg);
    if (result != NAP_OK) {
        shell_print(sh, "NAP manifest error:");
        shell_print(sh, nap_result_string(result));
        return;
    }

    if (cl->argc == 2 && ieq(cl->argv[1], "list")) {
        shell_print(sh, "Available demo packages:");
        shell_print(sh, pkg.name);
        unsigned n = nextos_app_count();
        for (unsigned i = 0; i < n; ++i) {
            const struct nextos_app *a = nextos_app_at(i);
            if (a) print_pair(sh, "  GUI app: ", a->id);
        }
    } else if (cl->argc == 2 && ieq(cl->argv[1], "validate")) {
        shell_print(sh, "NAP1 manifest validation: OK");
        shell_print(sh, "All required fields are valid.");
    } else if (cl->argc == 3 && ieq(cl->argv[1], "info")) {
        if (!ieq(cl->argv[2], pkg.name)) {
            print_pair(sh, "Unknown package: ", cl->argv[2]);
            return;
        }
        shell_print(sh, "Demo package manifest:");
        print_pair(sh, "  name:         ", pkg.name);
        print_pair(sh, "  version:      ", pkg.version);
        print_pair(sh, "  architecture: ", pkg.architecture);
        print_pair(sh, "  entry:        ", pkg.entry);
        print_pair(sh, "  description:  ", pkg.description);
    } else if (cl->argc==3 && ieq(cl->argv[1],"install")) {
        if(ieq(cl->argv[2],"hello")||ieq(cl->argv[2],"text-tools")||ieq(cl->argv[2],"sysinfo")){
            shell_print(sh,"Package catalog entry recognized and registered.");
        } else shell_print(sh,"Package not in repository catalog.");
    } else {
        shell_print(sh, "Usage: NAP [LIST | INFO <name> | VALIDATE]");
    }
}

static void path_join(struct shell *sh,const char *src,char out[96]) { if(ieq(src,".")){copy_str(out,96,sh->cwd);return;} if(ieq(src,"..")){copy_str(out,96,sh->cwd);size_t n=0;while(out[n])n++;while(n>1&&out[n-1]!='/')n--;if(n>1)out[n-1]=0;return;} if(src[0]=='/') copy_str(out,96,src); else {copy_str(out,96,sh->cwd);size_t n=0;while(out[n])n++;if(n>1&&out[n-1]!='/')out[n++]='/';for(size_t i=0;src[i]&&n<95;i++)out[n++]=src[i];out[n]=0;} }
static void cmd_ls(struct shell *sh,const char *arg){char p[96];path_join(sh,arg,p);if(!vfs_isdir(p)){shell_print(sh,"Not a directory.");return;}const char*names[48];unsigned n=vfs_list(p,names,48);if(!n){shell_print(sh,"(empty)");return;}for(unsigned i=0;i<n;i++)shell_print(sh,names[i]);}
static void cmd_apps(struct shell*sh){
    shell_print(sh,"Graphical NAP apps: CALC, NOTES, NAPMGR (ESC to close).");
    unsigned n = nextos_app_count();
    for (unsigned i = 0; i < n; ++i) {
        const struct nextos_app *a = nextos_app_at(i);
        if (a) print_pair(sh, "  ", a->id);
    }
}
static void cmd_runapp(struct shell*sh,const char*a){
    const char *id = a;
    if (ieq(a, "calculator")) id = "calc";
    if (nextos_app_launch(id)) {
        print_pair(sh, "Launched GUI NAP app: ", id);
    } else if(ieq(a,"notes")){
        shell_print(sh,"Notes: /documents/Welcome.txt; use CAT and WRITE to edit files.");
    } else if(ieq(a,"paint")){
        shell_print(sh,"Paint app catalog entry; drawing tools are not yet wired.");
    } else if(ieq(a,"fileman")||ieq(a,"explorer")){
        shell_print(sh,"File Manager: current directory listing:");cmd_ls(sh,".");
    } else if(ieq(a,"napmgr")){
        shell_print(sh,"NAP Manager: installed catalog:");
        shell_print(sh,"hello 0.1.0 (demo)");
    } else shell_print(sh,"App not found. Type APPS.");
}
static enum shell_action run_command(struct shell *sh, const struct command_line *cl) {
    const char *cmd = cl->argv[0];

    if (ieq(cmd,"pwd")) shell_print(sh,sh->cwd);
    else if(ieq(cmd,"ls")||ieq(cmd,"dir"))cmd_ls(sh,cl->argc>1?cl->argv[1]:".");
    else if(ieq(cmd,"cd")){if(cl->argc<2)copy_str(sh->cwd,sizeof sh->cwd,"/home/guest");else {char p[96];path_join(sh,cl->argv[1],p);if(vfs_isdir(p))copy_str(sh->cwd,sizeof sh->cwd,p);else shell_print(sh,"Directory not found.");}}
    else if(ieq(cmd,"mkdir")){char p[96];if(cl->argc<2)shell_print(sh,"Usage: mkdir <path>");else {path_join(sh,cl->argv[1],p);shell_print(sh,vfs_mkdir(p)?"Directory created.":"Cannot create directory.");}}
    else if(ieq(cmd,"touch")){char p[96];if(cl->argc<2)shell_print(sh,"Usage: touch <path>");else {path_join(sh,cl->argv[1],p);shell_print(sh,vfs_touch(p)?"File created.":"Cannot create file.");}}
    else if(ieq(cmd,"cat")){char p[96];if(cl->argc<2)shell_print(sh,"Usage: cat <path>");else {path_join(sh,cl->argv[1],p);const char*t=vfs_read(p);if(t)shell_print(sh,t);else shell_print(sh,"File not found or is a directory.");}}
    else if(ieq(cmd,"write")){char p[96];if(cl->argc<3)shell_print(sh,"Usage: write <path> <text>");else {path_join(sh,cl->argv[1],p);char text[512];copy_str(text,sizeof text,cl->argv[2]);for(int k=3;k<cl->argc;k++){size_t n=0;while(text[n])n++;if(n+1<sizeof text)text[n++]=' ';for(size_t z=0;cl->argv[k][z]&&n+1<sizeof text;z++)text[n++]=cl->argv[k][z];text[n]=0;}shell_print(sh,vfs_write(p,text)?"Written.":"Write failed.");}}
    else if(ieq(cmd,"rm")){char p[96];if(cl->argc<2)shell_print(sh,"Usage: rm <path>");else {path_join(sh,cl->argv[1],p);shell_print(sh,vfs_remove(p)?"Removed.":"Remove failed (missing or non-empty directory).");}}
    else if(ieq(cmd,"apps"))cmd_apps(sh);
    else if(ieq(cmd,"run")&&cl->argc>1)cmd_runapp(sh,cl->argv[1]);
    else if (ieq(cmd, "help")) cmd_help(sh);
    else if (ieq(cmd, "cls") || ieq(cmd, "clear")) shell_clear(sh);
    else if (ieq(cmd, "echo")) shell_print(sh, cl->raw_args);
    else if (ieq(cmd, "about") || ieq(cmd, "ver") || ieq(cmd, "version")) {
        shell_print(sh, "NextOS x86_64");
        shell_print(sh, "Experimental hobby operating system.");
    }
    else if (ieq(cmd, "bits") || ieq(cmd, "uname")) {
        shell_print(sh, "Kernel: x86_64 freestanding C");
        shell_print(sh, "Boot: GRUB Multiboot2 | ABI: System V");
    }
    else if (ieq(cmd, "hostname")) shell_print(sh, "nextos");
    else if (ieq(cmd, "whoami")) shell_print(sh, "guest");
    else if (ieq(cmd, "history")) cmd_history(sh);
    else if (ieq(cmd, "nap")) cmd_nap(sh, cl);
    else if (ieq(cmd, "shutdown")) { shell_print(sh, "Powering off..."); return SHELL_ACTION_POWEROFF; }
    else if (ieq(cmd, "reboot")) { shell_print(sh, "Restarting..."); return SHELL_ACTION_REBOOT; }
    else shell_print(sh, "Unknown command. Type HELP.");

    return SHELL_ACTION_NONE;
}

/* Split a line into words. `buf` receives a modifiable copy. */
static int parse_line(const char *line, char *buf, size_t cap, struct command_line *cl) {
    cl->argc = 0;
    cl->raw_args = "";

    while (is_space(*line)) ++line;
    if (!*line) return 0;

    copy_str(buf, cap, line);
    char *p = buf;
    while (*p) {
        while (is_space(*p)) *p++ = 0;
        if (!*p) break;
        if (cl->argc == MAX_ARGS) break;
        cl->argv[cl->argc++] = p;
        while (*p && !is_space(*p)) ++p;
    }

    /* Pointer into the original text just past the command word (for ECHO). */
    const char *q = line;
    while (*q && !is_space(*q)) ++q;
    while (is_space(*q)) ++q;
    cl->raw_args = q;
    return cl->argc;
}

/* ---- line editing and history ---- */

static void set_input(struct shell *sh, const char *text) {
    copy_str(sh->input, sizeof sh->input, text);
    sh->input_len = 0;
    while (sh->input[sh->input_len]) ++sh->input_len;
}

static void history_add(struct shell *sh, const char *line) {
    if (sh->history_count && seq(sh->history[sh->history_count - 1], line)) return;
    if (sh->history_count == SHELL_HISTORY) {
        for (unsigned i = 1; i < SHELL_HISTORY; i++)
            copy_str(sh->history[i - 1], sizeof sh->history[i - 1], sh->history[i]);
        sh->history_count--;
    }
    copy_str(sh->history[sh->history_count++], sizeof sh->history[0], line);
}

static void history_up(struct shell *sh) {
    if (!sh->history_count) return;
    if (sh->history_pos < 0) {
        copy_str(sh->draft, sizeof sh->draft, sh->input);
        sh->history_pos = (int)sh->history_count - 1;
    } else if (sh->history_pos > 0) {
        sh->history_pos--;
    }
    set_input(sh, sh->history[sh->history_pos]);
}

static void history_down(struct shell *sh) {
    if (sh->history_pos < 0) return;
    if (sh->history_pos < (int)sh->history_count - 1) {
        sh->history_pos++;
        set_input(sh, sh->history[sh->history_pos]);
    } else {
        sh->history_pos = -1;
        set_input(sh, sh->draft);
    }
}

static enum shell_action submit(struct shell *sh) {
    char echo[SHELL_LOG_COLS];
    copy_str(echo, sizeof echo, SHELL_PROMPT);
    size_t n = 0;
    while (echo[n]) ++n;
    for (unsigned i = 0; i < sh->input_len && n + 1 < sizeof echo; i++) echo[n++] = sh->input[i];
    echo[n] = 0;
    shell_print(sh, echo);

    char buf[SHELL_INPUT_MAX + 1];
    struct command_line cl;
    char line[SHELL_INPUT_MAX + 1];
    copy_str(line, sizeof line, sh->input);

    set_input(sh, "");
    sh->history_pos = -1;

    if (!parse_line(line, buf, sizeof buf, &cl)) return SHELL_ACTION_NONE;

    /* Remember the line without leading blanks, exactly as the user typed it. */
    const char *start = line;
    while (is_space(*start)) ++start;
    history_add(sh, start);

    return run_command(sh, &cl);
}

enum shell_action shell_key(struct shell *sh, int key) {
    switch (key) {
    case '\b':
        if (sh->input_len) sh->input[--sh->input_len] = 0;
        sh->history_pos = -1;
        break;
    case '\n':
        return submit(sh);
    case KEY_UP:
        history_up(sh);
        break;
    case KEY_DOWN:
        history_down(sh);
        break;
    default:
        if (key >= 32 && key <= 126 && sh->input_len < SHELL_INPUT_MAX) {
            sh->input[sh->input_len++] = (char)key;
            sh->input[sh->input_len] = 0;
            sh->history_pos = -1;
        }
        break;
    }
    return SHELL_ACTION_NONE;
}

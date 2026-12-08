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
    shell_print(sh, "СПРАВКА: CLS — очистить экран; ECHO — вывести текст");
    shell_print(sh, "ФАЙЛЫ: LS, CD, PWD, MKDIR, TOUCH, CAT, WRITE, RM, TREE");
    shell_print(sh, "ПРИЛОЖЕНИЯ: APPS, RUN; NAP: LIST, INFO, VALIDATE, INSTALL");
    shell_print(sh, "ПОЛЬЗОВАТЕЛЬ: WHOAMI, HOSTNAME, HISTORY");
    shell_print(sh, "ПИТАНИЕ: SHUTDOWN, REBOOT");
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
        shell_print(sh, "NAP = пакет приложений NextOS");
        shell_print(sh, "Команды: NAP LIST / INFO <имя> / VALIDATE / INSTALL <имя>");
        return;
    }

    struct nap_manifest pkg;
    enum nap_result result = nap_parse_manifest(nap_demo_manifest(), &pkg);
    if (result != NAP_OK) {
        shell_print(sh, "Ошибка манифеста NAP:");
        shell_print(sh, nap_result_string(result));
        return;
    }

    if (cl->argc == 2 && ieq(cl->argv[1], "list")) {
        shell_print(sh, "Доступные демонстрационные пакеты:");
        shell_print(sh, pkg.name);
        unsigned n = nextos_app_count();
        for (unsigned i = 0; i < n; ++i) {
            const struct nextos_app *a = nextos_app_at(i);
            if (a) print_pair(sh, "  Графическое приложение: ", a->id);
        }
    } else if (cl->argc == 2 && ieq(cl->argv[1], "validate")) {
        shell_print(sh, "Проверка манифеста NAP1: успешно");
        shell_print(sh, "Все обязательные поля заполнены корректно.");
    } else if (cl->argc == 3 && ieq(cl->argv[1], "info")) {
        if (!ieq(cl->argv[2], pkg.name)) {
            print_pair(sh, "Неизвестный пакет: ", cl->argv[2]);
            return;
        }
        shell_print(sh, "Манифест демонстрационного пакета:");
        print_pair(sh, "  имя:          ", pkg.name);
        print_pair(sh, "  версия:       ", pkg.version);
        print_pair(sh, "  архитектура:  ", pkg.architecture);
        print_pair(sh, "  запуск:       ", pkg.entry);
        print_pair(sh, "  описание:     ", pkg.description);
    } else if (cl->argc==3 && ieq(cl->argv[1],"install")) {
        if(ieq(cl->argv[2],"hello")||ieq(cl->argv[2],"text-tools")||ieq(cl->argv[2],"sysinfo")){
            shell_print(sh,"Пакет найден в каталоге и зарегистрирован.");
        } else shell_print(sh,"Пакет отсутствует в каталоге репозитория.");
    } else {
        shell_print(sh, "Использование: NAP [LIST | INFO <имя> | VALIDATE]");
    }
}

static void path_join(struct shell *sh,const char *src,char out[96]) { if(ieq(src,".")){copy_str(out,96,sh->cwd);return;} if(ieq(src,"..")){copy_str(out,96,sh->cwd);size_t n=0;while(out[n])n++;while(n>1&&out[n-1]!='/')n--;if(n>1)out[n-1]=0;return;} if(src[0]=='/') copy_str(out,96,src); else {copy_str(out,96,sh->cwd);size_t n=0;while(out[n])n++;if(n>1&&out[n-1]!='/')out[n++]='/';for(size_t i=0;src[i]&&n<95;i++)out[n++]=src[i];out[n]=0;} }
static void cmd_ls(struct shell *sh,const char *arg){char p[96];path_join(sh,arg,p);if(!vfs_isdir(p)){shell_print(sh,"Это не каталог.");return;}const char*names[48];unsigned n=vfs_list(p,names,48);if(!n){shell_print(sh,"(пусто)");return;}for(unsigned i=0;i<n;i++)shell_print(sh,names[i]);}
static void cmd_apps(struct shell*sh){
    shell_print(sh,"Графические приложения NAP: CALC, NOTES, NAPMGR (ESC — закрыть).");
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
        print_pair(sh, "Запущено графическое приложение NAP: ", id);
    } else if(ieq(a,"notes")){
        shell_print(sh,"Заметки: /documents/Welcome.txt; используйте CAT и WRITE для работы с файлами.");
    } else if(ieq(a,"paint")){
        shell_print(sh,"Paint присутствует в каталоге, но инструменты рисования пока не реализованы.");
    } else if(ieq(a,"fileman")||ieq(a,"explorer")){
        shell_print(sh,"Файловый менеджер: содержимое текущего каталога:");cmd_ls(sh,".");
    } else if(ieq(a,"napmgr")){
        shell_print(sh,"Менеджер NAP: установленные пакеты:");
        shell_print(sh,"hello 0.1.0 (demo)");
    } else shell_print(sh,"Приложение не найдено. Введите APPS.");
}
static enum shell_action run_command(struct shell *sh, const struct command_line *cl) {
    const char *cmd = cl->argv[0];

    if (ieq(cmd,"pwd")) shell_print(sh,sh->cwd);
    else if(ieq(cmd,"ls")||ieq(cmd,"dir")||ieq(cmd,"список")||ieq(cmd,"файлы"))cmd_ls(sh,cl->argc>1?cl->argv[1]:".");
    else if(ieq(cmd,"cd")||ieq(cmd,"перейти")){if(cl->argc<2)copy_str(sh->cwd,sizeof sh->cwd,"/home/guest");else {char p[96];path_join(sh,cl->argv[1],p);if(vfs_isdir(p))copy_str(sh->cwd,sizeof sh->cwd,p);else shell_print(sh,"Каталог не найден.");}}
    else if(ieq(cmd,"mkdir")||ieq(cmd,"создать_каталог")){char p[96];if(cl->argc<2)shell_print(sh,"Использование: mkdir <путь>");else {path_join(sh,cl->argv[1],p);shell_print(sh,vfs_mkdir(p)?"Каталог создан.":"Не удалось создать каталог.");}}
    else if(ieq(cmd,"touch")||ieq(cmd,"создать_файл")){char p[96];if(cl->argc<2)shell_print(sh,"Использование: touch <путь>");else {path_join(sh,cl->argv[1],p);shell_print(sh,vfs_touch(p)?"Файл создан.":"Не удалось создать файл.");}}
    else if(ieq(cmd,"cat")||ieq(cmd,"показать")){char p[96];if(cl->argc<2)shell_print(sh,"Использование: cat <путь>");else {path_join(sh,cl->argv[1],p);const char*t=vfs_read(p);if(t)shell_print(sh,t);else shell_print(sh,"Файл не найден или путь указывает на каталог.");}}
    else if(ieq(cmd,"write")||ieq(cmd,"записать")){char p[96];if(cl->argc<3)shell_print(sh,"Использование: write <путь> <текст>");else {path_join(sh,cl->argv[1],p);char text[512];copy_str(text,sizeof text,cl->argv[2]);for(int k=3;k<cl->argc;k++){size_t n=0;while(text[n])n++;if(n+1<sizeof text)text[n++]=' ';for(size_t z=0;cl->argv[k][z]&&n+1<sizeof text;z++)text[n++]=cl->argv[k][z];text[n]=0;}shell_print(sh,vfs_write(p,text)?"Записано.":"Ошибка записи.");}}
    else if(ieq(cmd,"rm")||ieq(cmd,"удалить")){char p[96];if(cl->argc<2)shell_print(sh,"Использование: rm <путь>");else {path_join(sh,cl->argv[1],p);shell_print(sh,vfs_remove(p)?"Удалено.":"Не удалось удалить: объект отсутствует или каталог не пуст.");}}
    else if(ieq(cmd,"apps")||ieq(cmd,"приложения"))cmd_apps(sh);
    else if((ieq(cmd,"run")||ieq(cmd,"запустить"))&&cl->argc>1)cmd_runapp(sh,cl->argv[1]);
    else if (ieq(cmd, "help") || ieq(cmd, "справка") || ieq(cmd, "помощь")) cmd_help(sh);
    else if (ieq(cmd, "cls") || ieq(cmd, "clear") || ieq(cmd, "очистить")) shell_clear(sh);
    else if (ieq(cmd, "echo")) shell_print(sh, cl->raw_args);
    else if (ieq(cmd, "about") || ieq(cmd, "ver") || ieq(cmd, "version")) {
        shell_print(sh, "NextOS x86_64");
        shell_print(sh, "Экспериментальная операционная система.");
    }
    else if (ieq(cmd, "bits") || ieq(cmd, "uname")) {
        shell_print(sh, "Ядро: x86_64, автономный код на C");
        shell_print(sh, "Загрузка: GRUB Multiboot2 | ABI: System V");
    }
    else if (ieq(cmd, "hostname")) shell_print(sh, "nextos");
    else if (ieq(cmd, "whoami")) shell_print(sh, "guest");
    else if (ieq(cmd, "history")) cmd_history(sh);
    else if (ieq(cmd, "nap")) cmd_nap(sh, cl);
    else if (ieq(cmd, "shutdown") || ieq(cmd, "выключить")) { shell_print(sh, "Выключение..."); return SHELL_ACTION_POWEROFF; }
    else if (ieq(cmd, "reboot") || ieq(cmd, "перезагрузить")) { shell_print(sh, "Перезагрузка..."); return SHELL_ACTION_REBOOT; }
    else shell_print(sh, "Неизвестная команда. Введите HELP.");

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

static unsigned utf8_encode(uint32_t cp, char out[4]) {
    if (cp < 0x80u) { out[0]=(char)cp; return 1; }
    if (cp < 0x800u) { out[0]=(char)(0xC0u|(cp>>6)); out[1]=(char)(0x80u|(cp&0x3Fu)); return 2; }
    if (cp < 0x10000u) { out[0]=(char)(0xE0u|(cp>>12)); out[1]=(char)(0x80u|((cp>>6)&0x3Fu)); out[2]=(char)(0x80u|(cp&0x3Fu)); return 3; }
    return 0;
}

static void input_backspace(struct shell *sh) {
    if (!sh->input_len) return;
    unsigned pos = sh->input_len - 1u;
    while (pos && (((unsigned char)sh->input[pos] & 0xC0u) == 0x80u)) --pos;
    sh->input_len = pos;
    sh->input[pos] = 0;
}

enum shell_action shell_key(struct shell *sh, int key) {
    switch (key) {
    case '\b':
        input_backspace(sh);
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
        if (key >= KEY_UNICODE_BASE + 0x400 && key <= KEY_UNICODE_BASE + 0x4FF) {
            char encoded[4]; unsigned count = utf8_encode((uint32_t)(key - KEY_UNICODE_BASE), encoded);
            if (count && sh->input_len + count <= SHELL_INPUT_MAX) {
                for (unsigned i=0;i<count;i++) sh->input[sh->input_len++]=encoded[i];
                sh->input[sh->input_len]=0; sh->history_pos=-1;
            }
        } else if (key >= 32 && key <= 126 && sh->input_len < SHELL_INPUT_MAX) {
            sh->input[sh->input_len++] = (char)key;
            sh->input[sh->input_len] = 0;
            sh->history_pos = -1;
        }
        break;
    }
    return SHELL_ACTION_NONE;
}

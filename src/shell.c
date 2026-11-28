#include "shell.h"
#include "mini_uart.h"
#include "printf.h"
#include "strings.h"
#include "initrd.h"

//temp
#include "timer.h"

typedef int (*cmd_fn)(int argc, char **argv);

struct command {
    const char *name;
    const char *usage;
    const char *desc;
    cmd_fn fn;
};

static int cmd_help(int argc, char **argv);
static int cmd_hello(int argc, char **argv);
static int cmd_ls(int argc, char **argv);
static int cmd_time(int argc, char **argv);
static int cmd_set_timeout(int argc, char **argv);

static const struct command commands[] = {
    { "help",       "help",                       "list commands",                       cmd_help },
    { "hello",      "hello",                      "print Hello World!",                  cmd_hello },
    { "ls",         "ls",                         "list files in initramfs",             cmd_ls },
    { "time",       "time",                       "print seconds since boot",            cmd_time },
    { "setTimeout", "setTimeout MESSAGE SECONDS", "print MESSAGE after SECONDS (async)", cmd_set_timeout },
};

#define NUM_COMMANDS (sizeof(commands) / sizeof(commands[0]))

/* ---------- input ---------- */

/* Read one line with basic echo + backspace. Returns length (without NUL). */
static int read_line(char *buf, int size)
{
    int len = 0;
    while (1) {
        char c = uart_recv();

        if (c == '\r' || c == '\n') {
            uart_send_string("\r\n");
            break;
        }
        if (c == 0x7f || c == '\b') {          /* DEL or backspace */
            if (len > 0) {
                len--;
                uart_send_string("\b \b");
            }
            continue;
        }
        if (c < 0x20 || c > 0x7e)              /* ignore other control chars */
            continue;
        if (len < size - 1) {
            buf[len++] = c;
            uart_send(c);
        }
    }
    buf[len] = '\0';
    return len;
}

/* Split in place on spaces/tabs, skipping runs of whitespace. */
static int tokenize(char *line, char **argv, int max_args)
{
    int argc = 0;
    char *p = line;
    while (*p && argc < max_args) {
        while (*p == ' ' || *p == '\t')
            *p++ = '\0';
        if (!*p)
            break;
        argv[argc++] = p;
        while (*p && *p != ' ' && *p != '\t')
            p++;
    }
    return argc;
}

static int execute(int argc, char **argv)
{
    for (unsigned i = 0; i < NUM_COMMANDS; i++) {
        if (strcmp(argv[0], commands[i].name) == 0)
            return commands[i].fn(argc, argv);
    }
    printf("unknown command: %s (try 'help')\r\n", argv[0]);
    return -1;
}

void shell_run(void)
{
    char line[SHELL_BUF_SIZE];
    char *argv[SHELL_MAX_ARGS];

    printf("\r\nWelcome! Type 'help' for a list of commands.\r\n");
    while (1) {
        uart_send_string("# ");
        read_line(line, sizeof(line));
        int argc = tokenize(line, argv, SHELL_MAX_ARGS);
        if (argc == 0)
            continue;
        execute(argc, argv);
    }
}

/* ---------- helpers ---------- */

static int parse_uint(const char *s, unsigned long *out)
{
    unsigned long v = 0;
    if (!*s)
        return -1;
    for (; *s; s++) {
        if (*s < '0' || *s > '9')
            return -1;
        v = v * 10 + (*s - '0');
    }
    *out = v;
    return 0;
}

static unsigned long read_cntpct(void) { unsigned long v; asm volatile("mrs %0, cntpct_el0" : "=r"(v)); return v; }
static unsigned long read_cntfrq(void) { unsigned long v; asm volatile("mrs %0, cntfrq_el0" : "=r"(v)); return v; }

/* ---------- commands ---------- */

static int cmd_help(int argc, char **argv)
{
    for (unsigned i = 0; i < NUM_COMMANDS; i++)
        printf("  %s\t- %s\r\n", commands[i].usage, commands[i].desc);
    return 0;
}

static int cmd_hello(int argc, char **argv)
{
    printf("Hello World!\r\n");
    return 0;
}

static int cmd_ls(int argc, char **argv)
{
    list_files();
    return 0;
}

static int cmd_time(int argc, char **argv)
{
    unsigned long f = read_cntfrq(), t = read_cntpct();
    printf("%lu.%03lu s since boot\r\n", t / f, (t % f) * 1000 / f);
    return 0;
}

static int cmd_set_timeout(int argc, char **argv)
{
    unsigned long secs;
    if (argc != 3 || parse_uint(argv[2], &secs) != 0) {
        printf("usage: setTimeout MESSAGE SECONDS\r\n");
        return -1;
    }
    /* TODO: register with add_timer() once the timer queue exists.
     * Remember to copy argv[1] -- the line buffer is reused by the next command. */
    timer_arm(secs);
    // printf("setTimeout: would print \"%s\" in %lu s (timer API not implemented yet)\r\n",
    //        argv[1], secs);
    return 0;
}

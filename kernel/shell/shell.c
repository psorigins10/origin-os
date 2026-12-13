/*
 * ORIGIN OS
 * x86-64 Operating System
 *
 * Copyright (c) 2026 ORIGIN OS Contributors
 *
 * Author:     Parav Sharma (PSOrigins)
 * Contact:    psorigins10@gmail.com
 *
 * Licensed under the Apache License, Version 2.0.
 * See the LICENSE file in the project root for details.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "origin/shell/shell.h"
#include "origin/console/console.h"
#include "origin/drivers/input/keyboard.h"
#include "origin/drivers/serial/serial.h"
#include "origin/lib/format.h"
#include "origin/log/log.h"
#include "origin/printk/printk.h"

#define SHELL_LINE_MAX  112U
#define SHELL_ARGS_MAX  8U

static char line[SHELL_LINE_MAX];
static size_t length;
static bool log_mode;

/* ---- small helpers ------------------------------------------------- */

static bool equals(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b)
    {
        ++a;
        ++b;
    }

    return *a == *b;
}

static const char *prompt_text(void)
{
    return log_mode ? "log> " : "origin> ";
}

static void print_prompt(void)
{
    printk_color(prompt_text(), ORIGIN_COLOR_GREEN);
}

static const char *sink_text(uint32_t sinks)
{
    switch (sinks)
    {
    case ORIGIN_LOG_SINK_DISPLAY:    return "the framebuffer display";
    case ORIGIN_LOG_SINK_SERIAL: return "the serial port";
    case ORIGIN_LOG_SINK_BOTH:    return "the framebuffer display and serial port";
    default:                      return "nowhere";
    }
}

/* Parses an unsigned decimal; returns false on any non-digit. */
static bool parse_number(const char *text, uint32_t *value)
{
    uint32_t result = 0;

    if (*text == '\0')
        return false;

    for (; *text != '\0'; ++text)
    {
        if (*text < '0' || *text > '9')
            return false;

        result = result * 10U + (uint32_t)(*text - '0');
    }

    *value = result;
    return true;
}

static int parse_level(const char *text)
{
    static const char *const names[] =
        { "error", "warn", "info", "debug", "trace" };

    for (int i = 0; i < 5; ++i)
    {
        if (equals(text, names[i]))
            return i + 1;
    }

    return -1;
}

/* ---- live log output: keep the prompt tidy --------------------------- */

static void live_begin(void)
{
    char blank[SHELL_LINE_MAX + 16U];
    size_t count = length + 8U;     /* longest prompt is 8 characters */
    size_t i = 0;

    blank[i++] = '\r';
    while (i <= count && i < sizeof(blank) - 2U)
        blank[i++] = ' ';
    blank[i++] = '\r';
    blank[i] = '\0';

    console_writeLine(blank, ORIGIN_COLOR_WHITE);
}

static void live_end(void)
{
    print_prompt();
    printk(line);
}

/* ---- commands ---------------------------------------------------------- */

static void cmd_help(void)
{
    printk_color("Commands\n", ORIGIN_COLOR_GREEN);
    printk("  help                  show this help\n");
    printk("  clear                 clear the screen\n");
    printk("  log                   enter log mode (then: list, show, "
           "watch, exit)\n");
    printk("  log help              help for the log commands\n");
}

static void cmd_log_help(void)
{
    printk_color("Log commands\n", ORIGIN_COLOR_GREEN);
    printk("  log list                          list log components\n");
    printk("  log show <comp|all> [options]     print recorded logs\n");
    printk("  log watch <comp|all> [sink]       stream new logs live\n");
    printk("  log unwatch [comp|all]            stop streaming\n");
    printk("  log clear <comp|all>              forget recorded logs\n");
    printk_color("Where to print\n", ORIGIN_COLOR_GREEN);
    printk("  --display   framebuffer display (default)\n");
    printk("  --serial    COM1 hardware serial port\n");
    printk("  --both      framebuffer display and serial port\n");
    printk_color("Other options for show\n", ORIGIN_COLOR_GREEN);
    printk("  --level <error|warn|info|debug|trace>   hide noisier lines\n");
    printk("  -n <count>                              only the newest lines\n");
    printk("In log mode ('log' with no arguments) leave out the word "
           "'log'; type 'exit' to leave.\n");
}

static void cmd_log_list(void)
{
    printk_color("Log components   (type 'log show <name>')\n",
                 ORIGIN_COLOR_GREEN);
    printk_color("  NAME       LINES  WATCH     DESCRIPTION\n",
                 ORIGIN_COLOR_GRAY);

    for (int i = 0; i < (int)ORIGIN_LOGCH_COUNT; ++i)
    {
        uint32_t watch = origin_log_watching(i);
        const char *watch_text =
            watch == ORIGIN_LOG_SINK_BOTH ? "both" :
            watch == ORIGIN_LOG_SINK_DISPLAY ? "display" :
            watch == ORIGIN_LOG_SINK_SERIAL ? "serial" : "-";

        printkf("  %-9s %5u  %-8s  %s\n", origin_log_name(i),
                (unsigned)origin_log_count(i), watch_text,
                origin_log_description(i));
    }

    printkf("  %-9s %5u  %-8s  %s\n", "all",
            (unsigned)origin_log_count(ORIGIN_LOG_ALL), "",
            origin_log_description(ORIGIN_LOG_ALL));
}

/* Options shared by show, watch, unwatch and clear. */
typedef struct
{
    int component;          /* -1 = not given */
    uint32_t sinks;
    int level;
    uint32_t last_n;
} log_args_t;

/* @return an error message, or NULL when the arguments are fine. */
static const char *parse_log_args(int argc, char **argv, log_args_t *args)
{
    args->component = -1;
    args->sinks = ORIGIN_LOG_SINK_DISPLAY;
    args->level = ORIGIN_LOG_TRACE;
    args->last_n = 0;

    for (int i = 0; i < argc; ++i)
    {
        const char *arg = argv[i];

        if (equals(arg, "--display") || equals(arg, "--qemu"))
            args->sinks = ORIGIN_LOG_SINK_DISPLAY;
        else if (equals(arg, "--serial") || equals(arg, "--console") ||
                 equals(arg, "--terminal"))
            args->sinks = ORIGIN_LOG_SINK_SERIAL;
        else if (equals(arg, "--both") || equals(arg, "--screen"))
            args->sinks = ORIGIN_LOG_SINK_BOTH;
        else if (equals(arg, "--level"))
        {
            if (++i >= argc || (args->level = parse_level(argv[i])) < 0)
                return "--level needs error, warn, info, debug or trace";
        }
        else if (equals(arg, "-n") || equals(arg, "--last"))
        {
            if (++i >= argc || !parse_number(argv[i], &args->last_n))
                return "-n needs a number";
        }
        else if (arg[0] == '-')
            return "unknown option (type 'log help')";
        else if (args->component >= 0)
            return "only one component can be given";
        else if ((args->component = origin_log_find(arg)) < 0)
            return "unknown component (type 'log list')";
    }

    return NULL;
}

static void fail(const char *message)
{
    printkf_color(ORIGIN_COLOR_RED, "%s\n", message);
}

static void cmd_log_show(int argc, char **argv)
{
    log_args_t args;
    const char *error = parse_log_args(argc, argv, &args);

    if (error != NULL)
        {
            fail(error);
            return;
        }

    if (args.component < 0)
        {
            fail("usage: log show <component|all> "
                    "[--display|--serial|--both] [--level L] [-n N]");
            return;
        }

    const char *name = origin_log_name(args.component);

    if (origin_log_count(args.component) == 0)
    {
        printkf("No logs recorded for '%s'.\n", name);
        return;
    }

    if ((args.sinks & ORIGIN_LOG_SINK_SERIAL) != 0)
    {
        char header[64];

        origin_snprintf(header, sizeof(header),
                        "===== ORIGIN OS log: %s =====\n", name);
        serial_write(header);
    }

    uint32_t shown = origin_log_show(args.component, args.sinks,
                                     args.level, args.last_n);

    if ((args.sinks & ORIGIN_LOG_SINK_SERIAL) != 0)
        serial_write("===== end =====\n");

    printkf_color(ORIGIN_COLOR_GRAY, "-- %u line(s) of '%s' shown on %s --\n",
                  (unsigned)shown, name, sink_text(args.sinks));
}

static void cmd_log_watch(int argc, char **argv)
{
    log_args_t args;
    const char *error = parse_log_args(argc, argv, &args);

    if (error != NULL)
        {
            fail(error);
            return;
        }

    if (args.component < 0)
        {
            fail("usage: log watch <component|all> "
                    "[--display|--serial|--both]");
            return;
        }

    origin_log_watch(args.component, args.sinks);

    printkf_color(ORIGIN_COLOR_GRAY,
                  "-- streaming new '%s' logs to %s; "
                  "'log unwatch' stops --\n",
                  origin_log_name(args.component), sink_text(args.sinks));
}

static void cmd_log_unwatch(int argc, char **argv)
{
    log_args_t args;
    const char *error = parse_log_args(argc, argv, &args);

    if (error != NULL)
        {
            fail(error);
            return;
        }

    if (args.component < 0)
        args.component = ORIGIN_LOG_ALL;

    origin_log_watch(args.component, 0);
    printkf_color(ORIGIN_COLOR_GRAY, "-- stopped streaming '%s' --\n",
                  origin_log_name(args.component));
}

static void cmd_log_clear(int argc, char **argv)
{
    log_args_t args;
    const char *error = parse_log_args(argc, argv, &args);

    if (error != NULL)
        {
            fail(error);
            return;
        }

    if (args.component < 0)
        {
            fail("usage: log clear <component|all>");
            return;
        }

    origin_log_clear(args.component);
    printkf_color(ORIGIN_COLOR_GRAY, "-- cleared '%s' --\n",
                  origin_log_name(args.component));
}

/* argv[0] is the subcommand: list, show, watch, ... */
static void run_log(int argc, char **argv)
{
    if (argc == 0 || equals(argv[0], "help"))
        cmd_log_help();
    else if (equals(argv[0], "list") || equals(argv[0], "ls"))
        cmd_log_list();
    else if (equals(argv[0], "show"))
        cmd_log_show(argc - 1, argv + 1);
    else if (equals(argv[0], "watch"))
        cmd_log_watch(argc - 1, argv + 1);
    else if (equals(argv[0], "unwatch"))
        cmd_log_unwatch(argc - 1, argv + 1);
    else if (equals(argv[0], "clear"))
        cmd_log_clear(argc - 1, argv + 1);
    else
        printkf_color(ORIGIN_COLOR_RED,
                      "Unknown log command '%s'. Type 'log help'.\n",
                      argv[0]);
}

static void execute(char *text)
{
    char *argv[SHELL_ARGS_MAX];
    int argc = 0;

    /* Split on spaces in place. */
    while (*text != '\0' && argc < (int)SHELL_ARGS_MAX)
    {
        while (*text == ' ')
            *text++ = '\0';

        if (*text == '\0')
            break;

        argv[argc++] = text;

        while (*text != '\0' && *text != ' ')
            ++text;
    }

    if (argc == 0)
        return;

    if (log_mode)
    {
        if (equals(argv[0], "exit") || equals(argv[0], "back") ||
            equals(argv[0], "quit"))
        {
            log_mode = false;
            printk_color("Left log mode.\n", ORIGIN_COLOR_GRAY);
        }
        else if (equals(argv[0], "log"))
            run_log(argc - 1, argv + 1);
        else
            run_log(argc, argv);

        return;
    }

    if (equals(argv[0], "help"))
        cmd_help();
    else if (equals(argv[0], "clear"))
        console_clear();
    else if (equals(argv[0], "log"))
    {
        if (argc == 1)
        {
            log_mode = true;
            printk_color("Log mode. Try: list, show memory --display, "
                         "help, exit\n", ORIGIN_COLOR_GRAY);
        }
        else
            run_log(argc - 1, argv + 1);
    }
    else
        printkf_color(ORIGIN_COLOR_RED,
                      "Unknown command '%s'. Type 'help'.\n", argv[0]);
}

/* ---- line editing --------------------------------------------------- */

static void handle_char(char c)
{
    char echo[2] = { c, '\0' };

    if (c == '\n')
    {
        printk("\n");
        line[length] = '\0';
        execute(line);
        length = 0;
        line[0] = '\0';
        print_prompt();
    }
    else if (c == '\b')
    {
        if (length > 0)
        {
            line[--length] = '\0';
            printk("\b");
        }
    }
    else if (c >= ' ' && c <= '~' && length < SHELL_LINE_MAX - 1U)
    {
        line[length++] = c;
        line[length] = '\0';
        printk(echo);
    }
}

void shell_init(void)
{
    length = 0;
    line[0] = '\0';
    log_mode = false;

    origin_log_set_live_hooks(live_begin, live_end);
    print_prompt();
}

void shell_service(void)
{
    char c;

    while (keyboard_read_char(&c))
        handle_char(c);
}

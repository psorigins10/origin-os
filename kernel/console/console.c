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
#include <stdint.h>

#include "origin/console/console.h"
#include "origin/video/framebuffer.h"
#include "origin/video/color/framebuffer_color.h"

/*
 * The console stores text as cells rather than treating the framebuffer
 * as the source of truth. This makes scrollback possible: scrolling only
 * changes the viewport, while the history remains intact.
 */
#define CONSOLE_CELL_WIDTH       8U
#define CONSOLE_CELL_HEIGHT      16U
#define CONSOLE_MAX_COLUMNS      256U
#define CONSOLE_MAX_ROWS         128U
#define CONSOLE_HISTORY_LINES   2048U
#define CONSOLE_HEADING_MAX      64U
#define CONSOLE_SCROLL_LIMIT     1000000
#define CONSOLE_TAB_WIDTH        4U

#define CELL_UNKNOWN             0xFFU

typedef struct
{
    char character;
    uint8_t color;
} console_cell_t;

/* Ring buffer of absolute terminal lines. */
static console_cell_t history[CONSOLE_HISTORY_LINES][CONSOLE_MAX_COLUMNS];

/* Last known contents of the visible framebuffer cells. */
static console_cell_t shown[CONSOLE_MAX_ROWS][CONSOLE_MAX_COLUMNS];

static uint32_t console_columns;
static uint32_t console_rows;

static uint32_t cursor_x;
static uint32_t cursor_line;

/* following=true means the viewport tracks the newest output. */
static bool following = true;
static uint32_t view_top;

/*
 * Rendering is lazy while following the live output. Appending text
 * never repaints the whole screen per line: once the log needs to scroll,
 * the framebuffer is marked stale and repainted in one pass, either after
 * a full screen of new lines, from console_flush(), or from the idle loop.
 */
static bool stale;
static uint32_t lines_since_paint;

/* IRQ handlers only enqueue scroll requests; console_service renders them. */
static volatile int32_t pending_scroll;
static volatile bool pending_bottom;

static struct
{
    bool valid;
    char text[CONSOLE_HEADING_MAX];
    uint32_t x;
    uint32_t y;
    uint32_t scale;
    origin_color_t color;
} heading;

/*
 * Save RFLAGS and disable maskable interrupts. Restore only the previous
 * IF state, so calling these helpers from an IRQ never enables interrupts.
 */
static uint64_t interrupts_save(void)
{
    uint64_t flags;
    __asm__ volatile ("pushfq; popq %0; cli" : "=r"(flags) : : "memory");
    return flags;
}

static void interrupts_restore(uint64_t flags)
{
    if ((flags & (1ULL << 9)) != 0)
        __asm__ volatile ("sti" : : : "memory");
}

static uint32_t oldest_line(void)
{
    if (cursor_line >= CONSOLE_HISTORY_LINES)
        return cursor_line - (CONSOLE_HISTORY_LINES - 1U);

    return 0;
}

static uint32_t follow_top(void)
{
    if (cursor_line + 1U > console_rows)
        return cursor_line + 1U - console_rows;

    return 0;
}

static uint32_t current_top(void)
{
    return following ? follow_top() : view_top;
}

static void clear_line(uint32_t line)
{
    console_cell_t *cells = history[line % CONSOLE_HISTORY_LINES];

    for (uint32_t column = 0; column < CONSOLE_MAX_COLUMNS; ++column)
    {
        cells[column].character = 0;
        cells[column].color = (uint8_t)ORIGIN_COLOR_WHITE;
    }
}

static bool is_blank(const console_cell_t *cell)
{
    return cell->character == 0 || cell->character == ' ';
}

static bool cells_match(const console_cell_t *a, const console_cell_t *b)
{
    if (a->color == CELL_UNKNOWN)
        return false;

    /* A blank glyph paints no foreground pixels, so its color is irrelevant. */
    if (is_blank(a) && is_blank(b))
        return true;

    return a->character == b->character && a->color == b->color;
}

static void draw_cell(uint32_t row, uint32_t column,
                      const console_cell_t *cell)
{
    framebuffer_draw_cell(
        cell->character,
        column * CONSOLE_CELL_WIDTH,
        row * CONSOLE_CELL_HEIGHT,
        framebuffer_color_value((origin_color_t)cell->color),
        framebuffer_color_value(ORIGIN_COLOR_BLACK)
    );
}

static void draw_heading(uint32_t top)
{
    if (!heading.valid || console_rows == 0 || heading.scale == 0)
        return;

    uint64_t heading_height = 8ULL * heading.scale;
    int64_t screen_y = (int64_t)heading.y -
                       (int64_t)top * CONSOLE_CELL_HEIGHT;

    /* Keep the heading whole; partially clipped glyphs are not rendered. */
    if (screen_y < 0 ||
        (uint64_t)screen_y + heading_height >
            (uint64_t)console_rows * CONSOLE_CELL_HEIGHT)
        return;

    uint64_t text_width = 0;
    for (uint32_t i = 0; i < CONSOLE_HEADING_MAX &&
                         heading.text[i] != '\0'; ++i)
        text_width += 8ULL * heading.scale;

    if ((uint64_t)heading.x >=
        (uint64_t)console_columns * CONSOLE_CELL_WIDTH)
        return;

    framebuffer_draw_string(
        heading.text,
        heading.x,
        (uint32_t)screen_y,
        heading.scale,
        framebuffer_color_value(heading.color)
    );

    /*
     * The heading is an overlay, not part of the character grid. Mark
     * intersecting cells unknown so a later redraw restores their text.
     */
    uint32_t first_row = (uint32_t)screen_y / CONSOLE_CELL_HEIGHT;
    uint32_t last_row = (uint32_t)(
        ((uint64_t)screen_y + heading_height - 1U) / CONSOLE_CELL_HEIGHT
    );

    uint32_t first_column = heading.x / CONSOLE_CELL_WIDTH;
    uint64_t right = (uint64_t)heading.x + text_width;
    uint32_t last_column = (uint32_t)(
        (right == 0 ? 0 : right - 1U) / CONSOLE_CELL_WIDTH
    );

    if (last_row >= console_rows)
        last_row = console_rows - 1U;
    if (last_column >= console_columns)
        last_column = console_columns - 1U;

    for (uint32_t row = first_row; row <= last_row; ++row)
    {
        for (uint32_t column = first_column;
             column <= last_column; ++column)
        {
            shown[row][column].color = CELL_UNKNOWN;
        }
    }
}

static void redraw_screen(void)
{
    uint32_t top = current_top();
    uint32_t oldest = oldest_line();
    const console_cell_t blank = {
        .character = ' ',
        .color = (uint8_t)ORIGIN_COLOR_WHITE
    };

    for (uint32_t row = 0; row < console_rows; ++row)
    {
        uint32_t line = top + row;
        bool exists = line >= oldest && line <= cursor_line;

        for (uint32_t column = 0; column < console_columns; ++column)
        {
            const console_cell_t *wanted = exists
                ? &history[line % CONSOLE_HISTORY_LINES][column]
                : &blank;

            if (!cells_match(&shown[row][column], wanted))
            {
                draw_cell(row, column, wanted);
                shown[row][column] = *wanted;
            }
        }
    }

    draw_heading(top);

    stale = false;
    lines_since_paint = 0;
}

static void new_line(void)
{
    cursor_x = 0;

    if (cursor_line != UINT32_MAX)
        ++cursor_line;

    clear_line(cursor_line);

    if (following)
    {
        if (cursor_line >= console_rows)
        {
            /* The viewport must scroll; defer the repaint (see above). */
            stale = true;

            if (++lines_since_paint >= console_rows)
                redraw_screen();
        }
    }
    else if (view_top < oldest_line())
    {
        view_top = oldest_line();
        redraw_screen();
    }
}

/* Stores one cell on the cursor line and paints it when it is visible. */
static void write_cell(uint32_t column, char character, origin_color_t color)
{
    if (column >= console_columns)
        return;

    console_cell_t *cell =
        &history[cursor_line % CONSOLE_HISTORY_LINES][column];

    cell->character = character;
    cell->color = (uint8_t)color;

    /* A stale screen is repainted from history later; skip the draw. */
    if (following && !stale)
    {
        uint32_t row = cursor_line - follow_top();
        if (row < console_rows)
        {
            draw_cell(row, column, cell);
            shown[row][column] = *cell;
        }
    }
}

static void put_cell(char character, origin_color_t color)
{
    if (cursor_x >= console_columns)
        return;

    write_cell(cursor_x, character, color);
    ++cursor_x;

    if (cursor_x >= console_columns)
        new_line();
}

static void backspace(void)
{
    if (cursor_x == 0)
        return;

    --cursor_x;
    write_cell(cursor_x, ' ', ORIGIN_COLOR_WHITE);
}

void console_init(ORIGIN_BOOT_INFO *boot_info)
{
    uint64_t flags = interrupts_save();

    console_columns = 0;
    console_rows = 0;

    if (boot_info != 0)
    {
        console_columns = boot_info->fb_width / CONSOLE_CELL_WIDTH;
        console_rows = boot_info->fb_height / CONSOLE_CELL_HEIGHT;

        if (console_columns > CONSOLE_MAX_COLUMNS)
            console_columns = CONSOLE_MAX_COLUMNS;
        if (console_rows > CONSOLE_MAX_ROWS)
            console_rows = CONSOLE_MAX_ROWS;
    }

    cursor_x = 0;
    cursor_line = 0;
    following = true;
    view_top = 0;
    pending_scroll = 0;
    pending_bottom = false;
    heading.valid = false;
    stale = false;
    lines_since_paint = 0;

    clear_line(0);

    for (uint32_t row = 0; row < CONSOLE_MAX_ROWS; ++row)
    {
        for (uint32_t column = 0; column < CONSOLE_MAX_COLUMNS; ++column)
        {
            shown[row][column].character = 0;
            shown[row][column].color = CELL_UNKNOWN;
        }
    }

    interrupts_restore(flags);
}

void console_writeLine(const char *string, origin_color_t color)
{
    if (string == 0 || console_columns == 0 || console_rows == 0)
        return;

    uint64_t flags = interrupts_save();

    while (*string != '\0')
    {
        switch (*string)
        {
        case '\n':
            new_line();
            break;

        case '\r':
            cursor_x = 0;
            break;

        case '\b':
            backspace();
            break;

        case '\t':
            do
                put_cell(' ', color);
            while ((cursor_x % CONSOLE_TAB_WIDTH) != 0);
            break;

        default:
            /* Other control characters have no glyph; drop them. */
            if ((unsigned char)*string >= ' ')
                put_cell(*string, color);
            break;
        }

        ++string;
    }

    interrupts_restore(flags);
}

void console_headLine(const char *string, uint32_t x, uint32_t y,
                      uint32_t scale, origin_color_t color)
{
    if (string == 0 || scale == 0 || console_rows == 0 ||
        scale > UINT32_MAX / 8U)
        return;

    uint64_t flags = interrupts_save();

    uint32_t length = 0;
    while (string[length] != '\0' &&
           length + 1U < CONSOLE_HEADING_MAX)
    {
        heading.text[length] = string[length];
        ++length;
    }

    heading.text[length] = '\0';
    heading.x = x;
    heading.y = y;
    heading.scale = scale;
    heading.color = color;
    heading.valid = true;

    draw_heading(current_top());

    uint64_t target_line =
        ((uint64_t)y + 8ULL * scale + CONSOLE_CELL_HEIGHT - 1U) /
        CONSOLE_CELL_HEIGHT;

    cursor_x = 0;
    while ((uint64_t)cursor_line < target_line &&
           cursor_line != UINT32_MAX)
        new_line();

    interrupts_restore(flags);
}

void console_clear(void)
{
    uint64_t flags = interrupts_save();

    framebuffer_clear(framebuffer_color_value(ORIGIN_COLOR_BLACK));

    cursor_x = 0;
    cursor_line = 0;
    following = true;
    view_top = 0;
    pending_scroll = 0;
    pending_bottom = false;
    heading.valid = false;
    stale = false;
    lines_since_paint = 0;

    clear_line(0);

    for (uint32_t row = 0; row < CONSOLE_MAX_ROWS; ++row)
    {
        for (uint32_t column = 0; column < CONSOLE_MAX_COLUMNS; ++column)
        {
            shown[row][column].character = ' ';
            shown[row][column].color = (uint8_t)ORIGIN_COLOR_WHITE;
        }
    }

    interrupts_restore(flags);
}

void console_scroll(int32_t lines)
{
    uint64_t flags = interrupts_save();
    int64_t total = (int64_t)pending_scroll + lines;

    if (total > CONSOLE_SCROLL_LIMIT)
        total = CONSOLE_SCROLL_LIMIT;
    if (total < -CONSOLE_SCROLL_LIMIT)
        total = -CONSOLE_SCROLL_LIMIT;

    pending_scroll = (int32_t)total;
    interrupts_restore(flags);
}

void console_scroll_to_bottom(void)
{
    uint64_t flags = interrupts_save();
    pending_bottom = true;
    interrupts_restore(flags);
}

void console_get_size(uint32_t *columns, uint32_t *rows)
{
    if (columns != 0)
        *columns = console_columns;

    if (rows != 0)
        *rows = console_rows;
}

uint32_t console_page_lines(void)
{
    return console_rows > 1U ? console_rows - 1U : 1U;
}

/* Positive delta means older output; negative delta means newer output. */
static void apply_scroll(int32_t delta)
{
    int64_t lowest = oldest_line();
    int64_t highest = follow_top();
    int64_t target = (int64_t)current_top() - delta;
    uint32_t before = current_top();

    if (target < lowest)
        target = lowest;

    if (target >= highest)
    {
        following = true;
    }
    else
    {
        following = false;
        view_top = (uint32_t)target;
    }

    if (current_top() != before || stale)
        redraw_screen();
}

void console_flush(void)
{
    if (console_rows == 0)
        return;

    uint64_t flags = interrupts_save();

    if (stale && following)
        redraw_screen();

    interrupts_restore(flags);
}

void console_service(void)
{
    if (console_rows == 0)
        return;

    uint64_t flags = interrupts_save();

    int32_t delta = pending_scroll;
    bool bottom = pending_bottom;

    pending_scroll = 0;
    pending_bottom = false;

    if (delta != 0)
        apply_scroll(delta);

    if (bottom && !following)
    {
        following = true;
        redraw_screen();
    }

    /* Paint any output that arrived since the last repaint. */
    if (stale && following)
        redraw_screen();

    interrupts_restore(flags);
}

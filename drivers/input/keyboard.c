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
#include "origin/drivers/input/keyboard.h"
#include "origin/drivers/input/ps2.h"
#include "origin/log/log.h"

/*
 * Keyboard logging goes to the "keyboard" log component: decoded key
 * presses are DEBUG and raw scancode bytes are
 * TRACE. Decoded characters are queued for the kernel shell, which
 * echoes them; this driver prints nothing itself.
 */

#define KBD_BUFFER_SIZE     128U
#define KBD_CMD_RESET       0xFF
#define KBD_CMD_ENABLE_SCAN 0xF4
#define KBD_RESPONSE_ACK    0xFA
#define KBD_RESPONSE_BAT_OK 0xAA

/* Scancode set 1, US layout, keys 0x00-0x39. */
static const char scancode_lower[] =
    "\0"                    /* 0x00 */
    "\x1B"                  /* 0x01 Escape */
    "1234567890-="          /* 0x02-0x0D */
    "\b\t"                  /* 0x0E-0x0F Backspace, Tab */
    "qwertyuiop[]"          /* 0x10-0x1B */
    "\n"                    /* 0x1C Enter */
    "\0"                    /* 0x1D Ctrl */
    "asdfghjkl;'`"          /* 0x1E-0x29 */
    "\0"                    /* 0x2A Left Shift */
    "\\"                    /* 0x2B */
    "zxcvbnm,./"            /* 0x2C-0x35 */
    "\0"                    /* 0x36 Right Shift */
    "*"                     /* 0x37 Keypad * */
    "\0"                    /* 0x38 Alt */
    " ";                    /* 0x39 Space */

static const char scancode_upper[] =
    "\0"
    "\x1B"
    "!@#$%^&*()_+"
    "\b\t"
    "QWERTYUIOP{}"
    "\n"
    "\0"
    "ASDFGHJKL:\"~"
    "\0"
    "|"
    "ZXCVBNM<>?"
    "\0"
    "*"
    "\0"
    " ";

_Static_assert(sizeof(scancode_lower) == 0x3A + 1,
               "lower scancode table must cover 0x00-0x39");
_Static_assert(sizeof(scancode_upper) == 0x3A + 1,
               "upper scancode table must cover 0x00-0x39");

/* Single-producer (IRQ) / single-consumer ring buffer. */
static volatile char buffer[KBD_BUFFER_SIZE];
static volatile uint32_t head;
static volatile uint32_t tail;

/* Decoder state. */
static bool shift_down;
static bool ctrl_down;
static bool alt_down;
static bool caps_lock;
static bool extended_prefix;
static uint8_t pause_bytes_to_skip;

static void buffer_push(char character)
{
    uint32_t next = (head + 1U) % KBD_BUFFER_SIZE;

    /* Drop the key if the buffer is full. */
    if (next == tail)
        return;

    buffer[head] = character;
    head = next;
}

bool keyboard_read_char(char *character)
{
    if (tail == head)
        return false;

    *character = buffer[tail];
    tail = (tail + 1U) % KBD_BUFFER_SIZE;

    return true;
}

bool keyboard_init(void)
{
    uint8_t response = 0;

    /*
     * Reset the device before enabling scanning. Some real keyboards
     * power up in a state that does not accept F4 until reset; relying
     * on the emulator's clean power-on state made that failure invisible.
     */
    if (!ps2_write_kbd(KBD_CMD_RESET))
    {
        KLOG_WARN(KBD, "could not send keyboard reset command");
        return false;
    }

    if (!ps2_read_data(&response, ORIGIN_PS2_TIMEOUT_NORMAL) ||
        response != KBD_RESPONSE_ACK)
    {
        KLOG_WARN(KBD, "keyboard reset was not acknowledged (response 0x%02x)",
                  (unsigned)response);
        return false;
    }

    if (!ps2_read_data(&response, ORIGIN_PS2_TIMEOUT_RESET) ||
        response != KBD_RESPONSE_BAT_OK)
    {
        KLOG_WARN(KBD, "keyboard self-test failed or timed out (response 0x%02x)",
                  (unsigned)response);
        return false;
    }

    if (!ps2_write_kbd(KBD_CMD_ENABLE_SCAN) ||
        !ps2_read_data(&response, ORIGIN_PS2_TIMEOUT_NORMAL) ||
        response != KBD_RESPONSE_ACK)
    {
        KLOG_WARN(KBD, "keyboard did not acknowledge scanning enable (0x%02x)",
                  (unsigned)response);
        return false;
    }

    KLOG_INFO(KBD, "PS/2 keyboard reset, self-test and scanning enabled");
    return true;
}

/* Human-readable name of a decoded key for log lines. */
static const char *key_label(char character, char scratch[4])
{
    switch (character)
    {
    case '\n': return "Enter";
    case '\b': return "Backspace";
    case '\t': return "Tab";
    case ' ':  return "Space";
    case 0x1B: return "Esc";
    default:   break;
    }

    if (character >= ' ' && character <= '~')
    {
        scratch[0] = character;
        scratch[1] = '\0';
    }
    else
    {
        /* Control characters from Ctrl+letter print as ^A, ^B, ... */
        scratch[0] = '^';
        scratch[1] = (char)(character + '@');
        scratch[2] = '\0';
    }

    return scratch;
}

void keyboard_handle_byte(uint8_t byte)
{
    KLOG_TRACE(KBD, "scancode byte 0x%02x", (unsigned)byte);

    /* Pause/Break sends E1 followed by five more bytes. */
    if (pause_bytes_to_skip != 0)
    {
        --pause_bytes_to_skip;
        return;
    }

    if (byte == 0xE1)
    {
        pause_bytes_to_skip = 5;
        return;
    }

    if (byte == 0xE0)
    {
        extended_prefix = true;
        return;
    }

    /* Ignore command acknowledgements, resend requests and errors. */
    if (byte == 0xFA || byte == 0xFE || byte == 0xFF || byte == 0x00)
        return;

    bool released = (byte & 0x80U) != 0;
    uint8_t code = byte & 0x7FU;
    bool extended = extended_prefix;

    extended_prefix = false;

    /* Modifier keys. E0-prefixed variants (right Ctrl/Alt) count too. */
    switch (code)
    {
    case 0x2A:
    case 0x36:
        /* E0 2A / E0 36 are fake shifts from Print Screen; skip them. */
        if (!extended)
        {
            shift_down = !released;
            KLOG_TRACE(KBD, "shift %s", released ? "released" : "pressed");
        }
        return;

    case 0x1D:
        ctrl_down = !released;
        KLOG_TRACE(KBD, "ctrl %s", released ? "released" : "pressed");
        return;

    case 0x38:
        alt_down = !released;
        KLOG_TRACE(KBD, "alt %s", released ? "released" : "pressed");
        return;

    case 0x3A:
        if (!released && !extended)
        {
            caps_lock = !caps_lock;
            KLOG_DEBUG(KBD, "caps lock %s", caps_lock ? "on" : "off");
        }
        return;

    default:
        break;
    }

    /*
     * Extended navigation keys control the console viewport. The actual
     * framebuffer redraw is deferred to console_service() in the idle loop.
     */
    if (extended && !released)
    {
        switch (code)
        {
        case 0x49: /* Page Up */
            KLOG_DEBUG(KBD, "Page Up: scroll console back");
            console_scroll((int32_t)console_page_lines());
            break;

        case 0x51: /* Page Down */
            KLOG_DEBUG(KBD, "Page Down: scroll console forward");
            console_scroll(-(int32_t)console_page_lines());
            break;

        case 0x47: /* Home: oldest retained output */
            KLOG_DEBUG(KBD, "Home: jump to oldest output");
            console_scroll(1000000);
            break;

        case 0x4F: /* End: return to live output */
            KLOG_DEBUG(KBD, "End: jump to live output");
            console_scroll_to_bottom();
            break;

        default:
            break;
        }

        return;
    }

    /* Only key presses of the main block produce characters. */
    if (released || extended || code >= 0x3A)
        return;

    char base = scancode_lower[code];
    bool is_letter = (base >= 'a' && base <= 'z');

    /* Caps Lock inverts the shift state for letters only. */
    bool use_upper = is_letter ? (shift_down != caps_lock) : shift_down;
    char character = use_upper ? scancode_upper[code] : base;

    if (character == '\0')
        return;

    if (ctrl_down && is_letter)
        character = (char)(base & 0x1F);

    (void)alt_down;

    buffer_push(character);

    {
        char scratch[4];

        KLOG_DEBUG(KBD, "key %s (scancode 0x%02x%s%s)",
                   key_label(character, scratch), (unsigned)code,
                   shift_down ? " +shift" : "",
                   ctrl_down ? " +ctrl" : "");
    }

    /* Interactive typing returns the terminal to its live output. */
    console_scroll_to_bottom();
}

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

#ifndef ORIGIN_SHELL_SHELL_H
#define ORIGIN_SHELL_SHELL_H

/*
 * Minimal kernel command line.
 *
 * Reads typed characters from the keyboard driver, edits a line
 * (Backspace works), echoes it on the framebuffer console and runs
 * commands such as "help" and "log list".
 */

/* Prints the first prompt and registers the live-log hooks. */
void shell_init(void);

/* Consumes pending keyboard input. Call from the kernel main loop. */
void shell_service(void);

#endif

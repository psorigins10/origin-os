#ifndef SERIAL_H
#define SERIAL_H

/*
 * Initialize the serial port (COM1).
 *
 * Configures the UART so the kernel can transmit
 * characters through the serial port.
 *
 * The implementation uses polling and does not require interrupts.
 * Transmission is best-effort: a bounded wait prevents an unavailable
 * UART from stalling early boot or fatal-error reporting.
 */
void serial_init(void);

/*
 * Transmit a single character through the serial port.
 *
 * Waits for the UART transmit-holding register to become ready, subject
 * to an implementation-defined polling limit. The character is dropped
 * if the device does not become ready before that limit.
 *
 * @param character The character to transmit.
 */
void serial_write_char(const char character);

/*
 * Transmit a null-terminated string through the serial port.
 *
 * Sends each character in the message until the
 * null terminator ('\0') is reached.
 *
 * @param message Pointer to the string to transmit.
 */
void serial_write(const char *message);

#endif

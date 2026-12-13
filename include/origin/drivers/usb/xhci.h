/*
 * ORIGIN OS
 * x86-64 Operating System
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef ORIGIN_DRIVERS_USB_XHCI_H
#define ORIGIN_DRIVERS_USB_XHCI_H

/*
 * Polled xHCI (USB 3 host controller) driver for HID boot-protocol
 * keyboards and mice plugged directly into a port.
 *
 * Not supported: hubs and hot-plugging. Devices must be connected
 * before the kernel starts.
 */
void usb_init(void);

/* Processes finished input reports. Call from the main loop. */
void usb_poll(void);

unsigned int usb_controller_count(void);
unsigned int usb_keyboard_count(void);
unsigned int usb_mouse_count(void);

#endif

/*
 * ORIGIN OS
 * x86-64 Operating System
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Minimal polled xHCI driver with HID boot-protocol keyboard and mouse
 * support. Relies on the UEFI identity mapping: every address handed to
 * the controller and every MMIO register is used as is.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "origin/arch/x86_64/port_io.h"
#include "origin/drivers/input/keyboard.h"
#include "origin/drivers/input/mouse.h"
#include "origin/drivers/usb/xhci.h"
#include "origin/log/log.h"

#define MAX_CONTROLLERS     2U
#define MAX_DEVICES         6U
#define MAX_INTERFACES      2U      /* HID interfaces per device */
#define SCRATCH_PAGES       192U    /* shared by all controllers */

#define CMD_RING_SIZE       64U
#define EVENT_RING_SIZE     256U
#define EP_RING_SIZE        32U

/* TRB types. */
#define TRB_NORMAL          1U
#define TRB_SETUP           2U
#define TRB_DATA            3U
#define TRB_STATUS          4U
#define TRB_LINK            6U
#define TRB_ENABLE_SLOT     9U
#define TRB_DISABLE_SLOT    10U
#define TRB_ADDRESS_DEVICE  11U
#define TRB_CONFIGURE_EP    12U
#define TRB_EVALUATE_CTX    13U
#define TRB_TRANSFER_EVENT  32U
#define TRB_COMMAND_EVENT   33U

#define TRB_TYPE(t)         ((uint32_t)(t) << 10)
#define TRB_IOC             (1U << 5)
#define TRB_IDT             (1U << 6)
#define TRB_TOGGLE_CYCLE    (1U << 1)

#define CC_SUCCESS          1U
#define CC_SHORT_PACKET     13U

/* Operational registers. */
#define OP_USBCMD           0x00U
#define OP_USBSTS           0x04U
#define OP_CRCR             0x18U
#define OP_DCBAAP           0x30U
#define OP_CONFIG           0x38U
#define OP_PORTSC(port)     (0x400U + 0x10U * ((port) - 1U))

#define CMD_RUN             (1U << 0)
#define CMD_RESET           (1U << 1)
#define STS_HALTED          (1U << 0)
#define STS_NOT_READY       (1U << 11)

#define PORT_CONNECTED      (1U << 0)
#define PORT_ENABLED        (1U << 1)
#define PORT_RESET          (1U << 4)
#define PORT_POWER          (1U << 9)
#define PORT_RESET_CHANGE   (1U << 21)
#define PORT_CHANGE_BITS    0x00FE0000U

#define SPEED_FULL          1U
#define SPEED_LOW           2U
#define SPEED_HIGH          3U

typedef struct
{
    uint64_t parameter;
    uint32_t status;
    uint32_t control;
} trb_t;

typedef struct
{
    volatile trb_t *trbs;
    uint32_t size;
    uint32_t enqueue;
    uint32_t cycle;
} ring_t;

typedef struct
{
    volatile uint64_t dcbaa[256] __attribute__((aligned(4096)));
    volatile trb_t command[CMD_RING_SIZE] __attribute__((aligned(4096)));
    volatile trb_t events[EVENT_RING_SIZE] __attribute__((aligned(4096)));
    volatile uint64_t scratch_array[512] __attribute__((aligned(4096)));
    volatile uint64_t erst[2] __attribute__((aligned(64)));
} controller_memory_t;

typedef struct
{
    uintptr_t op;
    uintptr_t runtime;
    uintptr_t doorbells;
    uint32_t context_size;
    uint32_t max_ports;
    ring_t command;
    uint32_t event_dequeue;
    uint32_t event_cycle;
    controller_memory_t *mem;
} xhci_t;

typedef struct
{
    volatile uint32_t input[33 * 16] __attribute__((aligned(4096)));
    volatile uint32_t output[32 * 16] __attribute__((aligned(4096)));
    volatile trb_t control_ring[EP_RING_SIZE] __attribute__((aligned(4096)));
    volatile trb_t int_ring[MAX_INTERFACES][EP_RING_SIZE]
        __attribute__((aligned(4096)));
    volatile uint8_t report[MAX_INTERFACES][64] __attribute__((aligned(64)));
    volatile uint8_t buffer[512] __attribute__((aligned(512)));
} device_memory_t;

typedef struct
{
    uint8_t protocol;           /* 1 keyboard, 2 mouse */
    uint8_t number;             /* interface number */
    uint8_t endpoint;           /* endpoint address */
    uint8_t interval;
    uint16_t max_packet;
    uint8_t dci;                /* device context index */
    uint8_t previous[8];        /* last keyboard report */
    ring_t ring;
} hid_interface_t;

typedef struct
{
    xhci_t *controller;
    uint8_t slot;
    uint32_t interface_count;
    hid_interface_t interfaces[MAX_INTERFACES];
    ring_t control;
    device_memory_t *mem;
} usb_device_t;

static controller_memory_t controller_memory[MAX_CONTROLLERS];
static device_memory_t device_memory[MAX_DEVICES];
static uint8_t scratch_pool[SCRATCH_PAGES][4096] __attribute__((aligned(4096)));
static uint32_t scratch_used;

static xhci_t controllers[MAX_CONTROLLERS];
static usb_device_t devices[MAX_DEVICES];
static uint32_t controller_count;
static uint32_t device_count;
static uint32_t keyboard_count;
static uint32_t mouse_count;

/* ---- low level ------------------------------------------------------- */

/* A read of the POST port takes about one microsecond on a PC. */
static void delay_us(uint32_t microseconds)
{
    while (microseconds-- != 0)
        (void)inb(0x80);
}

static void delay_ms(uint32_t milliseconds)
{
    delay_us(milliseconds * 1000U);
}

static void out32(uint16_t port, uint32_t value)
{
    __asm__ volatile ("outl %0, %1" : : "a"(value), "Nd"(port));
}

static uint32_t in32(uint16_t port)
{
    uint32_t value;

    __asm__ volatile ("inl %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

static uint32_t read32(uintptr_t address)
{
    return *(volatile uint32_t *)address;
}

static void write32(uintptr_t address, uint32_t value)
{
    *(volatile uint32_t *)address = value;
}

static void write64(uintptr_t address, uint64_t value)
{
    write32(address, (uint32_t)value);
    write32(address + 4U, (uint32_t)(value >> 32));
}

static uint64_t physical(const volatile void *pointer)
{
    return (uint64_t)(uintptr_t)pointer;
}

static void zero(volatile void *memory, size_t length)
{
    volatile uint8_t *bytes = memory;

    for (size_t i = 0; i < length; ++i)
        bytes[i] = 0;
}

static bool wait_bits(uintptr_t address, uint32_t mask, uint32_t wanted,
                      uint32_t milliseconds)
{
    for (uint32_t i = 0; i < milliseconds * 100U; ++i)
    {
        if ((read32(address) & mask) == wanted)
            return true;

        delay_us(10);
    }

    return false;
}

/* ---- rings ----------------------------------------------------------- */

static void ring_init(ring_t *ring, volatile trb_t *trbs, uint32_t size)
{
    zero(trbs, size * sizeof(trb_t));
    ring->trbs = trbs;
    ring->size = size;
    ring->enqueue = 0;
    ring->cycle = 1;
}

static void ring_push(ring_t *ring, uint64_t parameter, uint32_t status,
                      uint32_t control)
{
    volatile trb_t *trb = &ring->trbs[ring->enqueue];

    trb->parameter = parameter;
    trb->status = status;
    __asm__ volatile ("" : : : "memory");
    trb->control = control | ring->cycle;   /* cycle bit hands it over */

    if (++ring->enqueue == ring->size - 1U)
    {
        volatile trb_t *link = &ring->trbs[ring->enqueue];

        link->parameter = physical(ring->trbs);
        link->status = 0;
        __asm__ volatile ("" : : : "memory");
        link->control = TRB_TYPE(TRB_LINK) | TRB_TOGGLE_CYCLE | ring->cycle;
        ring->enqueue = 0;
        ring->cycle ^= 1U;
    }
}

static void doorbell(xhci_t *hc, uint32_t slot, uint32_t target)
{
    __asm__ volatile ("" : : : "memory");
    write32(hc->doorbells + 4U * slot, target);
}

static bool next_event(xhci_t *hc, trb_t *out)
{
    volatile trb_t *trb = &hc->mem->events[hc->event_dequeue];
    uint32_t control = trb->control;

    if ((control & 1U) != hc->event_cycle)
        return false;

    __asm__ volatile ("" : : : "memory");
    out->parameter = trb->parameter;
    out->status = trb->status;
    out->control = control;

    if (++hc->event_dequeue == EVENT_RING_SIZE)
    {
        hc->event_dequeue = 0;
        hc->event_cycle ^= 1U;
    }

    /* Return the entry and clear the Event Handler Busy bit. */
    write64(hc->runtime + 0x38U,
            physical(&hc->mem->events[hc->event_dequeue]) | 8U);

    return true;
}

/* ---- HID reports ----------------------------------------------------- */

/* Converts a HID usage ID to a set 1 scancode; bit 8 means E0 prefix. */
static uint16_t usage_to_scancode(uint8_t usage)
{
    static const uint8_t main_block[] =
    {
        /* 0x04-0x1D: a-z */
        0x1E, 0x30, 0x2E, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17, 0x24,
        0x25, 0x26, 0x32, 0x31, 0x18, 0x19, 0x10, 0x13, 0x1F, 0x14,
        0x16, 0x2F, 0x11, 0x2D, 0x15, 0x2C,
        /* 0x1E-0x27: 1-9, 0 */
        0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B,
        /* 0x28-0x39: Enter ... Caps Lock */
        0x1C, 0x01, 0x0E, 0x0F, 0x39, 0x0C, 0x0D, 0x1A, 0x1B, 0x2B,
        0x2B, 0x27, 0x28, 0x29, 0x33, 0x34, 0x35, 0x3A
    };

    if (usage >= 0x04 && usage <= 0x39)
        return main_block[usage - 0x04];

    switch (usage)
    {
    case 0x4A: return 0x147;    /* Home */
    case 0x4B: return 0x149;    /* Page Up */
    case 0x4D: return 0x14F;    /* End */
    case 0x4E: return 0x151;    /* Page Down */
    case 0x55: return 0x37;     /* Keypad * */
    case 0x58: return 0x1C;     /* Keypad Enter */
    default:   return 0;
    }
}

/* Feeds the existing keyboard decoder, so both keyboards behave alike. */
static void send_key(uint16_t code, bool pressed)
{
    if (code == 0)
        return;

    if ((code & 0x100U) != 0)
        keyboard_handle_byte(0xE0);

    keyboard_handle_byte((uint8_t)((code & 0x7FU) | (pressed ? 0 : 0x80U)));
}

static bool contains(const uint8_t *keys, uint8_t usage)
{
    for (uint32_t i = 2; i < 8; ++i)
    {
        if (keys[i] == usage)
            return true;
    }

    return false;
}

static void keyboard_report(hid_interface_t *hid, const uint8_t *report)
{
    /* Modifier bits: LCtrl LShift LAlt LGUI RCtrl RShift RAlt RGUI. */
    static const uint16_t modifiers[8] =
        { 0x1D, 0x2A, 0x38, 0, 0x11D, 0x36, 0x138, 0 };

    /* Usage 1 = too many keys held; the report carries no real keys. */
    if (report[2] == 0x01)
        return;

    for (uint32_t bit = 0; bit < 8; ++bit)
    {
        bool now = (report[0] >> bit) & 1U;
        bool before = (hid->previous[0] >> bit) & 1U;

        if (now != before)
            send_key(modifiers[bit], now);
    }

    for (uint32_t i = 2; i < 8; ++i)
    {
        uint8_t old_key = hid->previous[i];

        if (old_key > 1 && !contains(report, old_key))
            send_key(usage_to_scancode(old_key), false);
    }

    for (uint32_t i = 2; i < 8; ++i)
    {
        if (report[i] > 1 && !contains(hid->previous, report[i]))
            send_key(usage_to_scancode(report[i]), true);
    }

    for (uint32_t i = 0; i < 8; ++i)
        hid->previous[i] = report[i];
}

static void queue_report(usb_device_t *device, uint32_t index)
{
    hid_interface_t *hid = &device->interfaces[index];
    uint32_t length = hid->max_packet < 64U ? hid->max_packet : 64U;

    /* IOC plus "interrupt on short packet". */
    ring_push(&hid->ring, physical(device->mem->report[index]), length,
              TRB_TYPE(TRB_NORMAL) | TRB_IOC | (1U << 2));
    doorbell(device->controller, device->slot, hid->dci);
}

static void handle_event(xhci_t *hc, const trb_t *event)
{
    if (((event->control >> 10) & 0x3FU) != TRB_TRANSFER_EVENT)
        return;

    uint8_t slot = (uint8_t)(event->control >> 24);
    uint8_t dci = (uint8_t)((event->control >> 16) & 0x1FU);
    uint32_t code = event->status >> 24;

    for (uint32_t d = 0; d < device_count; ++d)
    {
        usb_device_t *device = &devices[d];

        if (device->controller != hc || device->slot != slot)
            continue;

        for (uint32_t i = 0; i < device->interface_count; ++i)
        {
            hid_interface_t *hid = &device->interfaces[i];

            if (hid->dci != dci)
                continue;

            if (code != CC_SUCCESS && code != CC_SHORT_PACKET)
            {
                KLOG_WARN(USB, "input endpoint stopped, code %u",
                          (unsigned)code);
                return;
            }

            uint32_t requested =
                hid->max_packet < 64U ? hid->max_packet : 64U;
            uint32_t length = requested - (event->status & 0xFFFFFFU);
            uint8_t report[8] = { 0 };

            for (uint32_t b = 0; b < 8 && b < length; ++b)
                report[b] = device->mem->report[i][b];

            if (hid->protocol == 1 && length >= 8)
            {
                keyboard_report(hid, report);
            }
            else if (hid->protocol == 2 && length >= 3)
            {
                mouse_apply((int8_t)report[1], (int8_t)report[2],
                            length >= 4 ? (int8_t)report[3] : 0,
                            report[0] & 0x1FU);
            }

            queue_report(device, i);
            return;
        }
    }
}

/* ---- commands and control transfers ---------------------------------- */

/* Waits for one kind of event; other events are handled as usual. */
static bool wait_event(xhci_t *hc, uint32_t type, uint8_t slot, trb_t *out)
{
    for (uint32_t i = 0; i < 100000U; ++i)      /* about one second */
    {
        while (next_event(hc, out))
        {
            bool match = ((out->control >> 10) & 0x3FU) == type;

            if (match && type == TRB_TRANSFER_EVENT)
            {
                match = (uint8_t)(out->control >> 24) == slot &&
                        ((out->control >> 16) & 0x1FU) == 1U;
            }

            if (match)
                return true;

            handle_event(hc, out);
        }

        delay_us(10);
    }

    return false;
}

static bool run_command(xhci_t *hc, uint64_t parameter, uint32_t control,
                        uint8_t *slot)
{
    trb_t event;

    ring_push(&hc->command, parameter, 0, control);
    doorbell(hc, 0, 0);

    if (!wait_event(hc, TRB_COMMAND_EVENT, 0, &event) ||
        (event.status >> 24) != CC_SUCCESS)
    {
        KLOG_WARN(USB, "command %u failed", (unsigned)((control >> 10) & 0x3F));
        return false;
    }

    if (slot != NULL)
        *slot = (uint8_t)(event.control >> 24);

    return true;
}

/* A request on endpoint 0. Any data goes through device->mem->buffer. */
static bool control_transfer(usb_device_t *device, uint8_t request_type,
                             uint8_t request, uint16_t value,
                             uint16_t index, uint16_t length)
{
    uint64_t setup = (uint64_t)request_type |
                     ((uint64_t)request << 8) |
                     ((uint64_t)value << 16) |
                     ((uint64_t)index << 32) |
                     ((uint64_t)length << 48);
    bool in = (request_type & 0x80U) != 0;
    uint32_t transfer_type = length == 0 ? 0U : in ? 3U : 2U;
    trb_t event;

    ring_push(&device->control, setup, 8,
              TRB_TYPE(TRB_SETUP) | TRB_IDT | (transfer_type << 16));

    if (length != 0)
    {
        ring_push(&device->control, physical(device->mem->buffer), length,
                  TRB_TYPE(TRB_DATA) | (in ? (1U << 16) : 0U));
    }

    ring_push(&device->control, 0, 0,
              TRB_TYPE(TRB_STATUS) | TRB_IOC |
              ((length != 0 && in) ? 0U : (1U << 16)));
    doorbell(device->controller, device->slot, 1);

    if (!wait_event(device->controller, TRB_TRANSFER_EVENT,
                    device->slot, &event))
    {
        return false;
    }

    uint32_t code = event.status >> 24;

    return code == CC_SUCCESS || code == CC_SHORT_PACKET;
}

/* Context "index" inside an input or output context block. */
static volatile uint32_t *context(const xhci_t *hc, volatile uint32_t *base,
                                  uint32_t index)
{
    return base + index * (hc->context_size / 4U);
}

static void set_endpoint(volatile uint32_t *ep, uint32_t type,
                         uint32_t max_packet, uint32_t interval,
                         const ring_t *ring)
{
    uint64_t dequeue = physical(ring->trbs) | 1U;

    ep[0] = interval << 16;
    ep[1] = (3U << 1) | (type << 3) | (max_packet << 16);
    ep[2] = (uint32_t)dequeue;
    ep[3] = (uint32_t)(dequeue >> 32);
    ep[4] = type == 4U ? 8U : (max_packet | (max_packet << 16));
}

/* xHCI wants the polling period as a power of two of 125 us units. */
static uint32_t endpoint_interval(uint32_t speed, uint8_t b_interval)
{
    if (speed != SPEED_FULL && speed != SPEED_LOW)
        return b_interval > 0 ? (uint32_t)(b_interval - 1U) & 15U : 0U;

    uint32_t exponent = 3;

    while (exponent < 10 && (2U << exponent) <= (uint32_t)b_interval * 8U)
        ++exponent;

    return exponent;
}

/* Finds boot keyboard and mouse interfaces in a configuration. */
static void parse_configuration(usb_device_t *device, uint32_t length)
{
    volatile uint8_t *data = device->mem->buffer;
    hid_interface_t *current = NULL;

    device->interface_count = 0;

    for (uint32_t at = 0; at + 2U <= length;)
    {
        uint32_t size = data[at];
        uint8_t type = data[at + 1U];

        if (size < 2U || at + size > length)
            break;

        if (type == 4 && size >= 9)         /* interface */
        {
            current = NULL;

            if (device->interface_count < MAX_INTERFACES &&
                data[at + 3] == 0 &&        /* alternate setting 0 */
                data[at + 5] == 3 &&        /* HID */
                data[at + 6] == 1 &&        /* boot subclass */
                (data[at + 7] == 1 || data[at + 7] == 2))
            {
                current = &device->interfaces[device->interface_count];
                current->number = data[at + 2];
                current->protocol = data[at + 7];
            }
        }
        else if (type == 5 && size >= 7 && current != NULL &&
                 (data[at + 2] & 0x80U) != 0 && (data[at + 3] & 3U) == 3U)
        {
            current->endpoint = data[at + 2];
            current->max_packet =
                (uint16_t)((data[at + 4] | (data[at + 5] << 8)) & 0x7FF);
            current->interval = data[at + 6];
            current->dci = (uint8_t)((current->endpoint & 0x0FU) * 2U + 1U);
            ++device->interface_count;
            current = NULL;
        }

        at += size;
    }
}

/* Addresses the device in "device->slot" and starts it if it is HID. */
static bool setup_device(usb_device_t *device, uint32_t port, uint32_t speed)
{
    xhci_t *hc = device->controller;
    device_memory_t *mem = device->mem;
    uint32_t max_packet = speed == SPEED_HIGH ? 64U : speed > SPEED_HIGH ? 512U : 8U;
    uint32_t slot_control = (uint32_t)device->slot << 24;

    zero(mem->input, sizeof(mem->input));
    zero(mem->output, sizeof(mem->output));
    ring_init(&device->control, mem->control_ring, EP_RING_SIZE);

    volatile uint32_t *add = context(hc, mem->input, 0);
    volatile uint32_t *slot = context(hc, mem->input, 1);
    volatile uint32_t *ep0 = context(hc, mem->input, 2);

    add[1] = 3U;                            /* slot and endpoint 0 */
    slot[0] = (speed << 20) | (1U << 27);
    slot[1] = port << 16;
    set_endpoint(ep0, 4, max_packet, 0, &device->control);

    hc->mem->dcbaa[device->slot] = physical(mem->output);

    if (!run_command(hc, physical(mem->input),
                     TRB_TYPE(TRB_ADDRESS_DEVICE) | slot_control, NULL))
    {
        return false;
    }

    delay_ms(10);

    /* The first 8 bytes give the real endpoint 0 packet size. */
    if (!control_transfer(device, 0x80, 6, 0x0100, 0, 8))
        return false;

    if (speed == SPEED_FULL && mem->buffer[7] != max_packet)
    {
        add[1] = 2U;
        set_endpoint(ep0, 4, mem->buffer[7], 0, &device->control);

        if (!run_command(hc, physical(mem->input),
                         TRB_TYPE(TRB_EVALUATE_CTX) | slot_control, NULL))
        {
            return false;
        }
    }

    if (!control_transfer(device, 0x80, 6, 0x0200, 0, 9))
        return false;

    uint32_t total = (uint32_t)mem->buffer[2] | ((uint32_t)mem->buffer[3] << 8);

    if (total > sizeof(mem->buffer))
        total = sizeof(mem->buffer);

    if (!control_transfer(device, 0x80, 6, 0x0200, 0, (uint16_t)total))
        return false;

    uint8_t configuration = mem->buffer[5];

    parse_configuration(device, total);

    if (device->interface_count == 0)
        return false;                       /* not a keyboard or mouse */

    /* Describe the interrupt endpoints to the controller. */
    zero(mem->input, sizeof(mem->input));
    add[1] = 1U;

    uint32_t last = 1;
    volatile uint32_t *out_slot = context(hc, mem->output, 0);

    for (uint32_t i = 0; i < 4; ++i)
        slot[i] = out_slot[i];

    for (uint32_t i = 0; i < device->interface_count; ++i)
    {
        hid_interface_t *hid = &device->interfaces[i];

        ring_init(&hid->ring, mem->int_ring[i], EP_RING_SIZE);
        zero(hid->previous, sizeof(hid->previous));
        add[1] |= 1U << hid->dci;

        if (hid->dci > last)
            last = hid->dci;

        set_endpoint(context(hc, mem->input, hid->dci + 1U), 7,
                     hid->max_packet,
                     endpoint_interval(speed, hid->interval), &hid->ring);
    }

    slot[0] = (slot[0] & ~(0x1FU << 27)) | (last << 27);

    if (!run_command(hc, physical(mem->input),
                     TRB_TYPE(TRB_CONFIGURE_EP) | slot_control, NULL) ||
        !control_transfer(device, 0x00, 9, configuration, 0, 0))
    {
        return false;
    }

    /* Ask for the fixed boot report layout. */
    for (uint32_t i = 0; i < device->interface_count; ++i)
    {
        if (!control_transfer(device, 0x21, 0x0B, 0,
                              device->interfaces[i].number, 0))
        {
            return false;
        }
    }

    return true;
}

static void probe_port(xhci_t *hc, uint32_t port)
{
    uintptr_t portsc = hc->op + OP_PORTSC(port);

    if ((read32(portsc) & PORT_CONNECTED) == 0 || device_count >= MAX_DEVICES)
        return;

    /* Writing only these bits never disables the port by accident. */
    write32(portsc, PORT_POWER | PORT_RESET);

    if (!wait_bits(portsc, PORT_RESET_CHANGE, PORT_RESET_CHANGE, 500))
        return;

    write32(portsc, PORT_POWER | (read32(portsc) & PORT_CHANGE_BITS));
    delay_ms(20);

    uint32_t status = read32(portsc);

    if ((status & PORT_ENABLED) == 0)
        return;

    usb_device_t *device = &devices[device_count];

    device->controller = hc;
    device->mem = &device_memory[device_count];
    device->interface_count = 0;

    if (!run_command(hc, 0, TRB_TYPE(TRB_ENABLE_SLOT), &device->slot))
        return;

    if (!setup_device(device, port, (status >> 10) & 0xFU))
    {
        (void)run_command(hc, 0,
                          TRB_TYPE(TRB_DISABLE_SLOT) |
                          ((uint32_t)device->slot << 24), NULL);
        hc->mem->dcbaa[device->slot] = 0;
        return;
    }

    ++device_count;

    for (uint32_t i = 0; i < device->interface_count; ++i)
    {
        bool keyboard = device->interfaces[i].protocol == 1;

        if (keyboard)
            ++keyboard_count;
        else
            ++mouse_count;

        queue_report(device, i);
        KLOG_INFO(USB, "%s ready on port %u",
                  keyboard ? "keyboard" : "mouse", (unsigned)port);
    }
}

/* ---- controller ------------------------------------------------------ */

/* Takes the controller away from the firmware's SMM driver. */
static void bios_handoff(uintptr_t base, uint32_t offset)
{
    for (uint32_t i = 0; offset != 0 && i < 64U; ++i)
    {
        uintptr_t cap = base + offset;
        uint32_t value = read32(cap);

        if ((value & 0xFFU) == 1U)          /* USB legacy support */
        {
            write32(cap, value | (1U << 24));

            if (!wait_bits(cap, 1U << 16, 0, 1000))
                KLOG_WARN(USB, "firmware did not release the controller");

            /* Disable the SMIs and clear their pending bits. */
            uint32_t control = read32(cap + 4U);

            control &= (0x7U << 1) | (0xFFU << 5) | (0x7U << 17);
            write32(cap + 4U, control | (0x7U << 29));
            return;
        }

        uint32_t next = (value >> 8) & 0xFFU;

        if (next == 0)
            return;

        offset += next * 4U;
    }
}

static bool controller_start(xhci_t *hc, controller_memory_t *mem,
                             uintptr_t base)
{
    uintptr_t op = base + (read32(base) & 0xFFU);
    uint32_t params1 = read32(base + 0x04U);
    uint32_t params2 = read32(base + 0x08U);
    uint32_t capability = read32(base + 0x10U);
    uint32_t max_slots = params1 & 0xFFU;
    uint32_t scratch = (((params2 >> 21) & 0x1FU) << 5) | (params2 >> 27);

    hc->op = op;
    hc->max_ports = params1 >> 24;
    hc->context_size = (capability & (1U << 2)) != 0 ? 64U : 32U;
    hc->doorbells = base + (read32(base + 0x14U) & ~3U);
    hc->runtime = base + (read32(base + 0x18U) & ~0x1FU);
    hc->mem = mem;

    if (scratch > SCRATCH_PAGES - scratch_used || scratch > 512U)
    {
        KLOG_ERROR(USB, "controller needs %u scratch pages", (unsigned)scratch);
        return false;
    }

    bios_handoff(base, (capability >> 16) * 4U);

    write32(op + OP_USBCMD, read32(op + OP_USBCMD) & ~CMD_RUN);

    if (!wait_bits(op + OP_USBSTS, STS_HALTED, STS_HALTED, 100))
        return false;

    write32(op + OP_USBCMD, CMD_RESET);
    delay_ms(1);

    if (!wait_bits(op + OP_USBCMD, CMD_RESET, 0, 1000) ||
        !wait_bits(op + OP_USBSTS, STS_NOT_READY, 0, 1000))
    {
        KLOG_ERROR(USB, "controller reset timed out");
        return false;
    }

    zero(mem, sizeof(*mem));

    for (uint32_t i = 0; i < scratch; ++i, ++scratch_used)
    {
        zero(scratch_pool[scratch_used], 4096);
        mem->scratch_array[i] = physical(scratch_pool[scratch_used]);
    }

    if (scratch != 0)
        mem->dcbaa[0] = physical(mem->scratch_array);

    ring_init(&hc->command, mem->command, CMD_RING_SIZE);
    hc->event_dequeue = 0;
    hc->event_cycle = 1;
    mem->erst[0] = physical(mem->events);
    mem->erst[1] = EVENT_RING_SIZE;

    write32(op + OP_CONFIG, max_slots);
    write64(op + OP_DCBAAP, physical(mem->dcbaa));
    write64(op + OP_CRCR, physical(mem->command) | 1U);
    write32(hc->runtime + 0x28U, 1);                    /* ERSTSZ */
    write64(hc->runtime + 0x38U, physical(mem->events)); /* ERDP */
    write64(hc->runtime + 0x30U, physical(mem->erst));   /* ERSTBA */

    write32(op + OP_USBCMD, CMD_RUN);

    if (!wait_bits(op + OP_USBSTS, STS_HALTED, 0, 100))
        return false;

    for (uint32_t port = 1; port <= hc->max_ports; ++port)
        write32(op + OP_PORTSC(port), PORT_POWER);

    delay_ms(200);                          /* let devices connect */

    for (uint32_t port = 1; port <= hc->max_ports; ++port)
        probe_port(hc, port);

    return true;
}

/* ---- PCI ------------------------------------------------------------- */

static uint32_t pci_read(uint32_t function, uint32_t offset)
{
    out32(0xCF8, 0x80000000U | (function << 8) | (offset & 0xFCU));
    return in32(0xCFC);
}

static void pci_write(uint32_t function, uint32_t offset, uint32_t value)
{
    out32(0xCF8, 0x80000000U | (function << 8) | (offset & 0xFCU));
    out32(0xCFC, value);
}

/* "function" is bus, device and function packed as bus:5:3. */
static void attach_controller(uint32_t function)
{
    uint32_t bar0 = pci_read(function, 0x10);
    uint64_t base = bar0 & ~0xFU;

    if ((bar0 & 0x6U) == 0x4U)              /* 64-bit BAR */
        base |= (uint64_t)pci_read(function, 0x14) << 32;

    if ((bar0 & 1U) != 0 || base == 0)
        return;

    /* Wake the device (power state D0) if it has power management. */
    if ((pci_read(function, 0x04) & (1U << 20)) != 0)
    {
        uint32_t at = pci_read(function, 0x34) & 0xFCU;

        for (uint32_t i = 0; at != 0 && i < 48U; ++i)
        {
            uint32_t header = pci_read(function, at);

            if ((header & 0xFFU) == 0x01U)
            {
                uint32_t pmcsr = pci_read(function, at + 4U);

                if ((pmcsr & 3U) != 0)
                {
                    pci_write(function, at + 4U, pmcsr & 0xFFFF7FFCU);
                    delay_ms(10);
                }

                break;
            }

            at = (header >> 8) & 0xFCU;
        }
    }

    /* Memory space and bus mastering; status bits are left untouched. */
    pci_write(function, 0x04,
              (pci_read(function, 0x04) & 0xFFFFU) | 0x6U);

    if (controller_start(&controllers[controller_count],
                         &controller_memory[controller_count],
                         (uintptr_t)base))
    {
        ++controller_count;
    }
}

void usb_init(void)
{
    for (uint32_t function = 0; function < 0x10000U; ++function)
    {
        if (controller_count >= MAX_CONTROLLERS)
            break;

        if ((pci_read(function & ~7U, 0x00) & 0xFFFFU) == 0xFFFFU)
        {
            function |= 7U;                 /* empty slot */
            continue;
        }

        /* Without the multi-function bit only function 0 exists. */
        if ((function & 7U) != 0 &&
            (pci_read(function & ~7U, 0x0C) & (1U << 23)) == 0)
        {
            function |= 7U;
            continue;
        }

        if ((pci_read(function, 0x00) & 0xFFFFU) == 0xFFFFU)
            continue;

        /* Class 0C (serial bus), subclass 03 (USB), interface 30 (xHCI). */
        if ((pci_read(function, 0x08) >> 8) == 0x0C0330U)
            attach_controller(function);
    }

    KLOG_INFO(USB, "%u controller(s), %u keyboard(s), %u mouse/mice",
              (unsigned)controller_count, (unsigned)keyboard_count,
              (unsigned)mouse_count);
}

void usb_poll(void)
{
    for (uint32_t i = 0; i < controller_count; ++i)
    {
        trb_t event;

        for (uint32_t n = 0; n < 32U && next_event(&controllers[i], &event); ++n)
            handle_event(&controllers[i], &event);
    }
}

unsigned int usb_controller_count(void) { return controller_count; }
unsigned int usb_keyboard_count(void)   { return keyboard_count; }
unsigned int usb_mouse_count(void)      { return mouse_count; }

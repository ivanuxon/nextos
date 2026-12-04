/* SPDX-License-Identifier: MIT */
#ifndef NEXTOS_XHCI_H
#define NEXTOS_XHCI_H

#include <stddef.h>
#include <stdint.h>

#define XHCI_MAX_SLOTS 32u

struct xhci_status {
    uint8_t detected;
    uint8_t started;
    uint8_t port_count;
    uint8_t connected_ports;
    uint16_t vendor_id, device_id;
    uint8_t bus, slot, function;
    uint64_t mmio_base;
};

struct xhci_usb_device {
    uint8_t active;
    uint8_t slot_id;
    uint8_t port_num;      /* 1-based */
    uint8_t speed;         /* xHCI PSI speed */
    uint8_t ep0_mps;       /* EP0 max packet size */
    uint8_t intr_ep_num;   /* 1..15 */
    uint8_t intr_mps;
    uint8_t intr_interval; /* bInterval */
};

struct usb_setup_packet {
    uint8_t bmRequestType;
    uint8_t bRequest;
    uint16_t wValue;
    uint16_t wIndex;
    uint16_t wLength;
} __attribute__((packed));

/* Bring up the first PCI xHCI controller in polling mode. No IRQs are required. */
int xhci_init(struct xhci_status *status);

/* Poll ports, reset newly connected devices, allocate slots and address them. */
void xhci_poll_ports(struct xhci_status *status);

/* Return pointer to addressed USB device for slot_id (1..XHCI_MAX_SLOTS-1), or NULL. */
struct xhci_usb_device *xhci_get_device(uint8_t slot_id);

/* Perform a synchronous control transfer on slot_id's default control pipe (EP0). */
int xhci_control_transfer(uint8_t slot_id, const struct usb_setup_packet *setup,
                          void *data, uint16_t len);

/* Configure an Interrupt IN endpoint and start/arm its transfer ring. */
int xhci_setup_interrupt_in(uint8_t slot_id, uint8_t ep_num, uint16_t max_packet,
                            uint8_t interval, void *report_buf, uint16_t report_len);

/* Non-blocking poll for a completed Interrupt IN transfer on slot_id/ep_num.
 * Returns number of bytes received (>0), 0 if none yet, or -1 on error. */
int xhci_poll_interrupt_in(uint8_t slot_id, uint8_t ep_num, void *report_buf,
                           uint16_t report_len);

#endif

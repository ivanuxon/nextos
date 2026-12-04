/* SPDX-License-Identifier: MIT */
#ifndef NEXTOS_PCI_H
#define NEXTOS_PCI_H
#include <stdint.h>

#define PCI_MAX_USB_CONTROLLERS 32u
#define PCI_CLASS_SERIAL_BUS 0x0Cu
#define PCI_SUBCLASS_USB      0x03u
#define PCI_PROGIF_UHCI       0x00u
#define PCI_PROGIF_OHCI       0x10u
#define PCI_PROGIF_EHCI       0x20u
#define PCI_PROGIF_XHCI       0x30u

struct pci_device {
    uint8_t bus, slot, function;
    uint16_t vendor_id, device_id;
    uint8_t class_code, subclass, prog_if, revision;
    uint32_t bar[6];
};

/* PCI configuration mechanism #1. Requires x86 I/O-port access. */
uint32_t pci_read32(uint8_t bus, uint8_t slot, uint8_t function, uint8_t offset);
void pci_write32(uint8_t bus, uint8_t slot, uint8_t function, uint8_t offset, uint32_t value);
unsigned pci_scan_usb(struct pci_device *out, unsigned capacity);
const char *pci_usb_type(uint8_t prog_if);

#endif

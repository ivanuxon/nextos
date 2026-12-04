/* SPDX-License-Identifier: MIT */
#include "pci.h"
#include "ports.h"

#define PCI_CONFIG_ADDRESS 0xCF8
#define PCI_CONFIG_DATA    0xCFC

uint32_t pci_read32(uint8_t bus, uint8_t slot, uint8_t function, uint8_t offset) {
    uint32_t address = 0x80000000u | ((uint32_t)bus << 16) |
                      ((uint32_t)slot << 11) | ((uint32_t)function << 8) |
                      ((uint32_t)offset & 0xFCu);
    outl(PCI_CONFIG_ADDRESS, address);
    return inl(PCI_CONFIG_DATA);
}

void pci_write32(uint8_t bus, uint8_t slot, uint8_t function, uint8_t offset, uint32_t value) {
    uint32_t address = 0x80000000u | ((uint32_t)bus << 16) |
                      ((uint32_t)slot << 11) | ((uint32_t)function << 8) |
                      ((uint32_t)offset & 0xFCu);
    outl(PCI_CONFIG_ADDRESS, address);
    outl(PCI_CONFIG_DATA, value);
}

static uint16_t word_at(uint32_t value, unsigned shift) {
    return (uint16_t)(value >> shift);
}

unsigned pci_scan_usb(struct pci_device *out, unsigned capacity) {
    unsigned found = 0;
    for (unsigned bus = 0; bus < 256; ++bus) {
        for (unsigned slot = 0; slot < 32; ++slot) {
            uint32_t id0 = pci_read32((uint8_t)bus, (uint8_t)slot, 0, 0x00);
            uint16_t vendor = word_at(id0, 0);
            if (vendor == 0xFFFFu) continue;
            uint32_t header = pci_read32((uint8_t)bus, (uint8_t)slot, 0, 0x0C);
            unsigned functions = (header & 0x00800000u) ? 8u : 1u;
            for (unsigned fn = 0; fn < functions; ++fn) {
                uint32_t id = fn ? pci_read32((uint8_t)bus, (uint8_t)slot, (uint8_t)fn, 0x00) : id0;
                uint16_t fn_vendor = word_at(id, 0);
                if (fn_vendor == 0xFFFFu) continue;
                uint32_t class_reg = pci_read32((uint8_t)bus, (uint8_t)slot, (uint8_t)fn, 0x08);
                uint8_t class_code = (uint8_t)(class_reg >> 24);
                uint8_t subclass = (uint8_t)(class_reg >> 16);
                if (class_code != PCI_CLASS_SERIAL_BUS || subclass != PCI_SUBCLASS_USB) continue;
                if (out && found < capacity) {
                    struct pci_device *d = &out[found];
                    d->bus = (uint8_t)bus; d->slot = (uint8_t)slot; d->function = (uint8_t)fn;
                    d->vendor_id = fn_vendor; d->device_id = word_at(id, 16);
                    d->revision = (uint8_t)class_reg;
                    d->prog_if = (uint8_t)(class_reg >> 8);
                    d->subclass = subclass; d->class_code = class_code;
                    for (unsigned bar = 0; bar < 6; ++bar)
                        d->bar[bar] = pci_read32((uint8_t)bus, (uint8_t)slot, (uint8_t)fn,
                                                (uint8_t)(0x10u + bar * 4u));
                }
                ++found;
            }
        }
    }
    return found;
}

const char *pci_usb_type(uint8_t prog_if) {
    switch (prog_if) {
    case PCI_PROGIF_UHCI: return "UHCI";
    case PCI_PROGIF_OHCI: return "OHCI";
    case PCI_PROGIF_EHCI: return "EHCI";
    case PCI_PROGIF_XHCI: return "xHCI";
    default: return "Unknown USB controller";
    }
}

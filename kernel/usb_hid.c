/* SPDX-License-Identifier: MIT */
#include "usb_hid.h"
#include "input.h"
#include "xhci.h"
#include "serial.h"
#include <stddef.h>
#include <stdint.h>

#define USB_REQ_GET_DESCRIPTOR  6u
#define USB_REQ_SET_CONFIG      9u
#define USB_REQ_SET_PROTOCOL    0x0Bu
#define USB_REQ_SET_IDLE        0x0Au

#define USB_DT_DEVICE           1u
#define USB_DT_CONFIG           2u
#define USB_DT_INTERFACE        4u
#define USB_DT_ENDPOINT         5u

#define USB_CLASS_HID           3u
#define USB_SUBCLASS_BOOT       1u
#define USB_PROTOCOL_KBD        1u
#define USB_PROTOCOL_MOUSE      2u
#define USB_EP_DIR_IN           0x80u
#define USB_EP_XFER_MASK        0x03u
#define USB_EP_XFER_INTR        0x03u

#define HID_BOOT_PROTOCOL       0u
#define MAX_HID_DEVICES         16u

struct usb_device_desc {
    uint8_t bLength;
    uint8_t bDescriptorType;
    uint16_t bcdUSB;
    uint8_t bDeviceClass;
    uint8_t bDeviceSubClass;
    uint8_t bDeviceProtocol;
    uint8_t bMaxPacketSize0;
    uint16_t idVendor;
    uint16_t idProduct;
    uint16_t bcdDevice;
    uint8_t iManufacturer;
    uint8_t iProduct;
    uint8_t iSerialNumber;
    uint8_t bNumConfigurations;
} __attribute__((packed));

struct usb_config_desc {
    uint8_t bLength;
    uint8_t bDescriptorType;
    uint16_t wTotalLength;
    uint8_t bNumInterfaces;
    uint8_t bConfigurationValue;
    uint8_t iConfiguration;
    uint8_t bmAttributes;
    uint8_t bMaxPower;
} __attribute__((packed));

struct usb_iface_desc {
    uint8_t bLength;
    uint8_t bDescriptorType;
    uint8_t bInterfaceNumber;
    uint8_t bAlternateSetting;
    uint8_t bNumEndpoints;
    uint8_t bInterfaceClass;
    uint8_t bInterfaceSubClass;
    uint8_t bInterfaceProtocol;
    uint8_t iInterface;
} __attribute__((packed));

struct usb_ep_desc {
    uint8_t bLength;
    uint8_t bDescriptorType;
    uint8_t bEndpointAddress;
    uint8_t bmAttributes;
    uint16_t wMaxPacketSize;
    uint8_t bInterval;
} __attribute__((packed));

struct hid_binding {
    uint8_t active;
    uint8_t slot_id;
    uint8_t kind;      /* USB_PROTOCOL_KBD or USB_PROTOCOL_MOUSE */
    uint8_t ep_num;
    uint8_t report_len;
    uint8_t prev_keys[6];
    uint8_t prev_buttons;
    uint8_t report_buf[16];
};

static struct hid_binding hid_devs[MAX_HID_DEVICES];
static uint8_t probed_slots[XHCI_MAX_SLOTS];
static uint8_t cfg_buf[512] __attribute__((aligned(64)));

/* USB HID usage (0x04..0x38) -> ASCII mapping */
static const char hid_usage_normal[64] = {
    0,   0,   0,   0,
    'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l',
    'm', 'n', 'o', 'p', 'q', 'r', 's', 't', 'u', 'v', 'w', 'x',
    'y', 'z',
    '1', '2', '3', '4', '5', '6', '7', '8', '9', '0',
    '\r', 0x1B, '\b', '\t', ' ', '-', '=', '[', ']', '\\',
    0, ';', '\'', '`', ',', '.', '/'
};

static const char hid_usage_shift[64] = {
    0,   0,   0,   0,
    'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L',
    'M', 'N', 'O', 'P', 'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X',
    'Y', 'Z',
    '!', '@', '#', '$', '%', '^', '&', '*', '(', ')',
    '\r', 0x1B, '\b', '\t', ' ', '_', '+', '{', '}', '|',
    0, ':', '"', '~', '<', '>', '?'
};

static void zero_bytes(void *dst, size_t n) {
    uint8_t *p = (uint8_t *)dst;
    for (size_t i = 0; i < n; ++i) p[i] = 0;
}

static int key_in_prev(const uint8_t *prev, uint8_t usage) {
    for (unsigned i = 0; i < 6u; ++i) {
        if (prev[i] == usage) return 1;
    }
    return 0;
}

static char usage_to_char(uint8_t usage, uint8_t mods) {
    int shift = ((mods & 0x02u) || (mods & 0x20u)) ? 1 : 0;
    if (usage < 64u) {
        return shift ? hid_usage_shift[usage] : hid_usage_normal[usage];
    }
    return 0;
}

static int alloc_hid_binding(uint8_t slot_id, uint8_t kind, uint8_t ep_num,
                             uint16_t max_pkt, uint8_t interval, uint8_t rpt_len) {
    for (unsigned i = 0; i < MAX_HID_DEVICES; ++i) {
        if (!hid_devs[i].active) {
            zero_bytes(&hid_devs[i], sizeof(hid_devs[i]));
            hid_devs[i].active = 1;
            hid_devs[i].slot_id = slot_id;
            hid_devs[i].kind = kind;
            hid_devs[i].ep_num = ep_num;
            hid_devs[i].report_len = rpt_len;
            if (!xhci_setup_interrupt_in(slot_id, ep_num, max_pkt, interval,
                                         hid_devs[i].report_buf, rpt_len)) {
                hid_devs[i].active = 0;
                return 0;
            }
            return 1;
        }
    }
    return 0;
}

static int probe_slot(uint8_t slot_id) {
    struct xhci_usb_device *dev = xhci_get_device(slot_id);
    if (!dev) return 0;

    struct usb_device_desc ddesc;
    zero_bytes(&ddesc, sizeof(ddesc));
    struct usb_setup_packet req_dev = {
        .bmRequestType = 0x80u,
        .bRequest = USB_REQ_GET_DESCRIPTOR,
        .wValue = (uint16_t)((USB_DT_DEVICE << 8) | 0u),
        .wIndex = 0,
        .wLength = sizeof(ddesc)
    };
    if (!xhci_control_transfer(slot_id, &req_dev, &ddesc, sizeof(ddesc))) {
        serial_text("USB HID: GET_DESCRIPTOR(Device) failed slot=");
        serial_dec(slot_id);
        serial_text("\r\n");
        return 0;
    }

    serial_text("USB HID: slot=");
    serial_dec(slot_id);
    serial_text(" VID=");
    serial_hex(ddesc.idVendor);
    serial_text(" PID=");
    serial_hex(ddesc.idProduct);
    serial_text("\r\n");

    struct usb_config_desc cshort;
    zero_bytes(&cshort, sizeof(cshort));
    struct usb_setup_packet req_cfg0 = {
        .bmRequestType = 0x80u,
        .bRequest = USB_REQ_GET_DESCRIPTOR,
        .wValue = (uint16_t)((USB_DT_CONFIG << 8) | 0u),
        .wIndex = 0,
        .wLength = sizeof(cshort)
    };
    if (!xhci_control_transfer(slot_id, &req_cfg0, &cshort, sizeof(cshort))) {
        return 0;
    }

    uint16_t total = cshort.wTotalLength;
    if (total < sizeof(cshort)) return 0;
    if (total > sizeof(cfg_buf)) total = (uint16_t)sizeof(cfg_buf);

    struct usb_setup_packet req_cfg_full = {
        .bmRequestType = 0x80u,
        .bRequest = USB_REQ_GET_DESCRIPTOR,
        .wValue = (uint16_t)((USB_DT_CONFIG << 8) | 0u),
        .wIndex = 0,
        .wLength = total
    };
    if (!xhci_control_transfer(slot_id, &req_cfg_full, cfg_buf, total)) {
        return 0;
    }

    const struct usb_config_desc *cfg = (const struct usb_config_desc *)cfg_buf;
    struct usb_setup_packet req_set_cfg = {
        .bmRequestType = 0x00u,
        .bRequest = USB_REQ_SET_CONFIG,
        .wValue = cfg->bConfigurationValue,
        .wIndex = 0,
        .wLength = 0
    };
    if (!xhci_control_transfer(slot_id, &req_set_cfg, NULL, 0)) {
        return 0;
    }

    /* Walk descriptors and bind HID Boot keyboard / mouse interfaces.
       A failed endpoint configuration is retried on the next scan. */
    int retry_probe = 0;
    const uint8_t *p = cfg_buf;
    size_t offset = 0;
    const struct usb_iface_desc *cur_iface = NULL;

    while (offset + 2u <= (size_t)total) {
        uint8_t dlen = p[offset];
        uint8_t dtype = p[offset + 1u];
        if (dlen < 2u || offset + dlen > (size_t)total) break;

        if (dtype == USB_DT_INTERFACE && dlen >= sizeof(struct usb_iface_desc)) {
            cur_iface = (const struct usb_iface_desc *)(p + offset);
        } else if (dtype == USB_DT_ENDPOINT && dlen >= sizeof(struct usb_ep_desc) && cur_iface) {
            const struct usb_ep_desc *ep = (const struct usb_ep_desc *)(p + offset);
            int is_hid_boot = (cur_iface->bInterfaceClass == USB_CLASS_HID &&
                               cur_iface->bInterfaceSubClass == USB_SUBCLASS_BOOT &&
                               (cur_iface->bInterfaceProtocol == USB_PROTOCOL_KBD ||
                                cur_iface->bInterfaceProtocol == USB_PROTOCOL_MOUSE));
            int is_intr_in = ((ep->bEndpointAddress & USB_EP_DIR_IN) != 0) &&
                             ((ep->bmAttributes & USB_EP_XFER_MASK) == USB_EP_XFER_INTR);

            if (is_hid_boot && is_intr_in) {
                uint8_t ep_num = ep->bEndpointAddress & 0x0Fu;
                uint16_t mps = ep->wMaxPacketSize & 0x07FFu;
                if (mps == 0) mps = 8u;
                uint8_t rpt_len = (cur_iface->bInterfaceProtocol == USB_PROTOCOL_KBD) ? 8u : 3u;

                /* Select Boot Protocol (0) */
                struct usb_setup_packet set_proto = {
                    .bmRequestType = 0x21u,
                    .bRequest = USB_REQ_SET_PROTOCOL,
                    .wValue = HID_BOOT_PROTOCOL,
                    .wIndex = cur_iface->bInterfaceNumber,
                    .wLength = 0
                };
                (void)xhci_control_transfer(slot_id, &set_proto, NULL, 0);

                if (alloc_hid_binding(slot_id, cur_iface->bInterfaceProtocol, ep_num,
                                      mps, ep->bInterval, rpt_len)) {
                    serial_text(cur_iface->bInterfaceProtocol == USB_PROTOCOL_KBD
                                    ? "USB HID: bound BOOT KEYBOARD on slot "
                                    : "USB HID: bound BOOT MOUSE on slot ");
                    serial_dec(slot_id);
                    serial_text(" EP=");
                    serial_dec(ep_num);
                    serial_text("\r\n");
                } else {
                    retry_probe = 1;
                }
            }
        }
        offset += dlen;
    }
    return retry_probe ? 0 : 1;
}

void usb_hid_init(void) {
    zero_bytes(hid_devs, sizeof(hid_devs));
    zero_bytes(probed_slots, sizeof(probed_slots));
}

void usb_hid_enumerate(void) {
    for (uint8_t s = 1u; s < XHCI_MAX_SLOTS; ++s) {
        struct xhci_usb_device *dev = xhci_get_device(s);
        if (dev && !probed_slots[s]) {
            /* Do not latch a failed probe: retry on the next enumeration pass.
               Some controllers expose the slot before control transfers settle. */
            if (probe_slot(s)) probed_slots[s] = 1u;
        } else if (!dev && probed_slots[s]) {
            probed_slots[s] = 0u;
            for (unsigned i = 0; i < MAX_HID_DEVICES; ++i) {
                if (hid_devs[i].active && hid_devs[i].slot_id == s) {
                    hid_devs[i].active = 0;
                }
            }
        }
    }
}

int usb_hid_poll_key(int *out_key) {
    static uint8_t combo_was_down;
    if (!out_key) return 0;

    for (unsigned i = 0; i < MAX_HID_DEVICES; ++i) {
        struct hid_binding *hb = &hid_devs[i];
        if (!hb->active || hb->kind != USB_PROTOCOL_KBD) continue;

        uint8_t rpt[8];
        zero_bytes(rpt, sizeof(rpt));
        int n = xhci_poll_interrupt_in(hb->slot_id, hb->ep_num, rpt, hb->report_len);
        if (n >= 3) {
            uint8_t mods = rpt[0];
            uint8_t combo_down = (uint8_t)(((mods & 0x22u) != 0u) && ((mods & 0x44u) != 0u));
            if (combo_down && !combo_was_down) { combo_was_down = 1; *out_key = KEY_LAYOUT_TOGGLE; return 1; }
            if (!combo_down) combo_was_down = 0;
            for (unsigned k = 2u; k < (unsigned)n && k < 8u; ++k) {
                uint8_t usage = rpt[k];
                if (usage >= 0x04u && usage < 0x3Fu && !key_in_prev(hb->prev_keys, usage)) {
                    char ch = usage_to_char(usage, mods);
                    for (unsigned p = 0; p < 6u; ++p) {
                        hb->prev_keys[p] = (k - 2u + p < 6u && (2u + p) < (unsigned)n)
                                               ? rpt[2u + p]
                                               : 0u;
                    }
                    if (ch) {
                        *out_key = (int)(uint8_t)ch;
                        return 1;
                    }
                }
            }
            for (unsigned p = 0; p < 6u; ++p) {
                hb->prev_keys[p] = (2u + p < (unsigned)n) ? rpt[2u + p] : 0u;
            }
        }
    }
    return 0;
}

int usb_hid_poll_mouse(struct mouse_event *out_ev) {
    if (!out_ev) return 0;

    for (unsigned i = 0; i < MAX_HID_DEVICES; ++i) {
        struct hid_binding *hb = &hid_devs[i];
        if (!hb->active || hb->kind != USB_PROTOCOL_MOUSE) continue;

        uint8_t rpt[4];
        zero_bytes(rpt, sizeof(rpt));
        int n = xhci_poll_interrupt_in(hb->slot_id, hb->ep_num, rpt, hb->report_len);
        if (n >= 3) {
            uint8_t btns = rpt[0];
            int8_t dx = (int8_t)rpt[1];
            int8_t dy = (int8_t)rpt[2];
            int left = (btns & 0x01u) ? 1 : 0;

            if (dx != 0 || dy != 0 || btns != hb->prev_buttons) {
                hb->prev_buttons = btns;
                out_ev->dx = (int)dx;
                out_ev->dy = (int)dy;
                out_ev->left = left;
                return 1;
            }
        }
    }
    return 0;
}

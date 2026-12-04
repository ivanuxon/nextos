/* SPDX-License-Identifier: MIT */
#include "xhci.h"
#include "pci.h"
#include "ports.h"
#include "serial.h"
#include <stddef.h>
#include <stdint.h>

/* xHCI 1.x register layout. The bootstrap identity-maps the first 4 GiB. */
#define XHCI_MAX_PORTS        64u
#define XHCI_MAX_SCRATCHPAD   32u
#define XHCI_TRBS             128u
#define XHCI_RING_USABLE      (XHCI_TRBS - 1u)
#define XHCI_PAGE_SIZE        4096u
#define XHCI_MAX_EP_CTX       31u

#define PCI_COMMAND           0x04u
#define PCI_COMMAND_MEM       0x0002u
#define PCI_COMMAND_MASTER    0x0004u

#define XHCI_USBCMD           0x00u
#define XHCI_USBSTS           0x04u
#define XHCI_PAGESIZE         0x08u
#define XHCI_CRCR             0x18u
#define XHCI_DCBAAP           0x30u
#define XHCI_CONFIG           0x38u
#define XHCI_PORTSC           0x400u

#define XHCI_CMD_RUN          0x00000001u
#define XHCI_CMD_RESET        0x00000002u
#define XHCI_STS_HALTED       0x00000001u
#define XHCI_STS_NOT_READY    0x00000800u

#define XHCI_PORT_CCS         0x00000001u
#define XHCI_PORT_PED         0x00000002u
#define XHCI_PORT_PR          0x00000010u
#define XHCI_PORT_PRC         0x00000020u
#define XHCI_PORT_CHANGE      0x00FE0000u

#define XHCI_ERDP_EHB         (1ull << 3)
#define XHCI_LEGACY_ID        1u
#define XHCI_LEGACY_HC_OS     (1u << 24)
#define XHCI_LEGACY_HC_BIOS   (1u << 16)

/* TRB types */
#define TRB_TYPE_NORMAL       1u
#define TRB_TYPE_SETUP        2u
#define TRB_TYPE_DATA         3u
#define TRB_TYPE_STATUS       4u
#define TRB_TYPE_LINK         6u
#define TRB_TYPE_ENABLE_SLOT  9u
#define TRB_TYPE_ADDR_DEV     11u
#define TRB_TYPE_CFG_EP       12u
#define TRB_TYPE_TRANSFER_EV  32u
#define TRB_TYPE_CMD_EVENT    33u
#define TRB_TYPE_PORT_EV      34u

/* TRB control flags */
#define TRB_CYCLE             1u
#define TRB_TOGGLE_CYCLE      (1u << 1)
#define TRB_IOC               (1u << 5)
#define TRB_IDT               (1u << 6)
#define TRB_DIR_IN            (1u << 16)

/* Transfer Event completion codes */
#define COMP_SUCCESS          1u
#define COMP_SHORT_PKT        13u

/* Endpoint types */
#define EP_TYPE_ISOCH_OUT     1u
#define EP_TYPE_BULK_OUT      2u
#define EP_TYPE_CTRL          4u
#define EP_TYPE_ISOCH_IN      5u
#define EP_TYPE_BULK_IN       6u
#define EP_TYPE_INTR_IN       7u

struct xhci_trb {
    uint64_t parameter;
    uint32_t status;
    uint32_t control;
} __attribute__((aligned(16)));

struct xhci_erst {
    uint64_t address;
    uint32_t size;
    uint32_t reserved;
} __attribute__((aligned(64)));

struct xhci_ring {
    struct xhci_trb trbs[XHCI_TRBS] __attribute__((aligned(64)));
    unsigned enqueue;
    unsigned cycle;
};

struct xhci_slot_state {
    uint8_t in_use;
    uint8_t port_num;
    uint8_t speed;
    uint8_t ctx_size;
    uint8_t max_dci;
    uint16_t ep0_mps;
    uint8_t dev_ctx[XHCI_MAX_EP_CTX * 64u] __attribute__((aligned(4096)));
    uint8_t in_ctx[XHCI_MAX_EP_CTX * 64u] __attribute__((aligned(4096)));
    struct xhci_ring ep_rings[32]; /* DCI 1..31 */
    uint8_t intr_armed;
    uint8_t intr_dci;
    uint16_t intr_len;
    uint8_t *intr_user_buf;
    uint8_t intr_dma_buf[64] __attribute__((aligned(64)));
    uint8_t intr_ready;
    uint16_t intr_received;
    struct xhci_usb_device usb_dev;
};

static struct xhci_trb command_ring[XHCI_TRBS] __attribute__((aligned(64)));
static struct xhci_trb event_ring[XHCI_TRBS] __attribute__((aligned(64)));
static struct xhci_erst erst __attribute__((aligned(64)));
static uint64_t dcbaa[256] __attribute__((aligned(64)));
static uint64_t scratchpad_ptrs[XHCI_MAX_SCRATCHPAD] __attribute__((aligned(64)));
static uint8_t scratchpads[XHCI_MAX_SCRATCHPAD][XHCI_PAGE_SIZE] __attribute__((aligned(4096)));
static uint8_t ctrl_dma_buf[4096] __attribute__((aligned(4096)));

static struct xhci_slot_state slots[XHCI_MAX_SLOTS];
static volatile uint8_t *xhci_mmio;
static volatile uint8_t *xhci_op;
static volatile uint8_t *xhci_runtime;
static volatile uint8_t *xhci_doorbells;

static uint32_t xhci_ports;
static uint32_t xhci_max_slots;
static uint32_t xhci_hcc1;
static uint32_t xhci_portsc[XHCI_MAX_PORTS];
static uint8_t xhci_slot_ids[XHCI_MAX_PORTS];

static unsigned command_index;
static unsigned command_cycle = 1;
static unsigned event_index;
static unsigned event_cycle = 1;
static unsigned scratchpad_count;
static uint8_t controller_ready;

static void zero_bytes(void *dst, size_t n) {
    uint8_t *p = (uint8_t *)dst;
    for (size_t i = 0; i < n; ++i) p[i] = 0;
}

static void copy_bytes(void *dst, const void *src, size_t n) {
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    for (size_t i = 0; i < n; ++i) d[i] = s[i];
}

static uint32_t mmio_read32(volatile uint8_t *base, uint32_t off) {
    return *(volatile uint32_t *)(base + off);
}

static void mmio_write32(volatile uint8_t *base, uint32_t off, uint32_t value) {
    *(volatile uint32_t *)(base + off) = value;
}

static void mmio_write64(volatile uint8_t *base, uint32_t off, uint64_t value) {
    *(volatile uint64_t *)(base + off) = value;
}

static int wait_mask(volatile uint8_t *base, uint32_t off, uint32_t mask,
                     uint32_t expected, uint32_t spins) {
    while (spins--) {
        if ((mmio_read32(base, off) & mask) == expected) return 1;
        cpu_relax();
    }
    return 0;
}

static uint64_t ptr64(const void *p) {
    return (uint64_t)(uintptr_t)p;
}

static uint32_t scratchpad_buffers(uint32_t hcs2) {
    return (((hcs2 >> 21) & 0x1Fu) << 5) | ((hcs2 >> 27) & 0x1Fu);
}

static void ring_init(struct xhci_ring *r) {
    zero_bytes(r->trbs, sizeof(r->trbs));
    r->trbs[XHCI_RING_USABLE].parameter = ptr64(r->trbs);
    r->trbs[XHCI_RING_USABLE].status = 0;
    r->trbs[XHCI_RING_USABLE].control = (TRB_TYPE_LINK << 10) | TRB_TOGGLE_CYCLE | TRB_CYCLE;
    r->enqueue = 0;
    r->cycle = 1;
}

static uint64_t ring_enqueue(struct xhci_ring *r, uint64_t param, uint32_t status, uint32_t ctrl) {
    struct xhci_trb *trb = &r->trbs[r->enqueue];
    uint64_t addr = ptr64(trb);
    trb->parameter = param;
    trb->status = status;
    __asm__ volatile("" ::: "memory");
    trb->control = (ctrl & ~1u) | (r->cycle & 1u);
    __asm__ volatile("" ::: "memory");

    r->enqueue++;
    if (r->enqueue == XHCI_RING_USABLE) {
        struct xhci_trb *link = &r->trbs[XHCI_RING_USABLE];
        link->parameter = ptr64(r->trbs);
        link->status = 0;
        __asm__ volatile("" ::: "memory");
        link->control = (TRB_TYPE_LINK << 10) | TRB_TOGGLE_CYCLE | (r->cycle & 1u);
        __asm__ volatile("" ::: "memory");
        r->enqueue = 0;
        r->cycle ^= 1u;
    }
    return addr;
}

static void ring_doorbell(uint8_t slot_id, uint32_t target) {
    __asm__ volatile("" ::: "memory");
    mmio_write32(xhci_doorbells, (uint32_t)slot_id * 4u, target);
}

static void claim_bios_handoff(uint32_t hcc1) {
    uint32_t xecp_dwords = (hcc1 >> 16) & 0xFFFFu;
    if (!xecp_dwords) return;
    uint32_t off = xecp_dwords * 4u;
    unsigned guard = 64;
    while (off && guard--) {
        uint32_t cap = mmio_read32(xhci_mmio, off);
        uint8_t cap_id = (uint8_t)(cap & 0xFFu);
        uint8_t next_dwords = (uint8_t)((cap >> 8) & 0xFFu);
        if (cap_id == XHCI_LEGACY_ID) {
            if (cap & XHCI_LEGACY_HC_BIOS) {
                mmio_write32(xhci_mmio, off, cap | XHCI_LEGACY_HC_OS);
                for (uint32_t s = 0; s < 2000000u; ++s) {
                    uint32_t cur = mmio_read32(xhci_mmio, off);
                    if ((cur & XHCI_LEGACY_HC_OS) && !(cur & XHCI_LEGACY_HC_BIOS))
                        break;
                    cpu_relax();
                }
                /* Clear legacy SMI enables at cap + 4 */
                mmio_write32(xhci_mmio, off + 4u, 0);
            }
            return;
        }
        if (!next_dwords) break;
        off += (uint32_t)next_dwords * 4u;
    }
}

static int find_xhci(struct pci_device *found) {
    struct pci_device devices[PCI_MAX_USB_CONTROLLERS];
    unsigned n = pci_scan_usb(devices, PCI_MAX_USB_CONTROLLERS);
    for (unsigned i = 0; i < n && i < PCI_MAX_USB_CONTROLLERS; ++i) {
        if (devices[i].prog_if == PCI_PROGIF_XHCI) {
            *found = devices[i];
            return 1;
        }
    }
    return 0;
}

static int decode_mmio_bar(const struct pci_device *d, uint64_t *address) {
    uint32_t low = d->bar[0];
    if (!low || low == 0xFFFFFFFFu || (low & 1u)) return 0;
    uint64_t base = (uint64_t)(low & ~0xFu);
    if (((low >> 1) & 3u) == 2u) {
        uint64_t high = d->bar[1];
        base |= high << 32;
    }
    if (!base || base >= 0x100000000ull) return 0;
    *address = base;
    return 1;
}

static void process_event_trb(struct xhci_trb *event) {
    uint32_t type = (event->control >> 10) & 0x3Fu;
    uint8_t completion = (uint8_t)(event->status >> 24);
    uint8_t slot_id = (uint8_t)(event->control >> 24);
    uint8_t ep_id = (uint8_t)((event->control >> 16) & 0x1Fu);

    if (type == TRB_TYPE_TRANSFER_EV) {
        if (slot_id > 0 && slot_id < XHCI_MAX_SLOTS) {
            struct xhci_slot_state *st = &slots[slot_id];
            if (st->in_use && st->intr_armed && ep_id == st->intr_dci) {
                uint32_t residual = event->status & 0x00FFFFFFu;
                uint16_t got = 0;
                if (residual <= st->intr_len) {
                    got = (uint16_t)(st->intr_len - residual);
                }
                if (completion == COMP_SUCCESS || completion == COMP_SHORT_PKT) {
                    if (got > sizeof(st->intr_dma_buf)) {
                        got = (uint16_t)sizeof(st->intr_dma_buf);
                    }
                    if (st->intr_user_buf && got > 0) {
                        copy_bytes(st->intr_user_buf, st->intr_dma_buf, got);
                    }
                    st->intr_received = got;
                    st->intr_ready = 1;
                }
                /* Re-arm Interrupt IN transfer */
                uint32_t ctrl = (TRB_TYPE_NORMAL << 10) | TRB_IOC;
                ring_enqueue(&st->ep_rings[st->intr_dci], ptr64(st->intr_dma_buf),
                             st->intr_len, ctrl);
                ring_doorbell(slot_id, st->intr_dci);
            }
        }
    }
}

/* Wait for a specific command TRB completion event, while also forwarding
 * any concurrent transfer events (such as active HID reports). */
static int wait_for_cmd_completion(uint64_t submitted_trb, uint8_t *out_slot,
                                   uint8_t *out_comp) {
    volatile uint8_t *intr0 = xhci_runtime + 0x20u;
    for (uint32_t spin = 0; spin < 10000000u; ++spin) {
        struct xhci_trb *event = &event_ring[event_index];
        __asm__ volatile("" ::: "memory");
        uint32_t event_control = event->control;
        if ((event_control & 1u) == event_cycle) {
            uint32_t type = (event_control >> 10) & 0x3Fu;
            uint8_t completion = (uint8_t)(event->status >> 24);
            uint8_t completed_slot = (uint8_t)(event_control >> 24);
            uint64_t param = event->parameter;

            event_index++;
            if (event_index == XHCI_TRBS) {
                event_index = 0;
                event_cycle ^= 1u;
            }
            mmio_write64(intr0, 0x18u, ptr64(&event_ring[event_index]) | XHCI_ERDP_EHB);

            if (type == TRB_TYPE_CMD_EVENT && param == submitted_trb) {
                if (out_slot) *out_slot = completed_slot;
                if (out_comp) *out_comp = completion;
                return completion == COMP_SUCCESS;
            }
            process_event_trb(event);
        }
        cpu_relax();
    }
    serial_text("xHCI: command completion timeout.\r\n");
    return 0;
}

static int xhci_submit_cmd(uint64_t param, uint32_t status, uint32_t control,
                           uint8_t *out_slot, uint8_t *out_comp) {
    if (!controller_ready) return 0;

    struct xhci_trb *trb = &command_ring[command_index];
    uint64_t submitted_trb = ptr64(trb);
    trb->parameter = param;
    trb->status = status;
    __asm__ volatile("" ::: "memory");
    trb->control = (control & ~1u) | (command_cycle & 1u);
    __asm__ volatile("" ::: "memory");

    mmio_write32(xhci_doorbells, 0, 0);

    command_index++;
    if (command_index == XHCI_RING_USABLE) {
        struct xhci_trb *link = &command_ring[XHCI_RING_USABLE];
        link->parameter = ptr64(command_ring);
        link->status = 0;
        __asm__ volatile("" ::: "memory");
        link->control = (TRB_TYPE_LINK << 10) | TRB_TOGGLE_CYCLE | (command_cycle & 1u);
        __asm__ volatile("" ::: "memory");
        command_index = 0;
        command_cycle ^= 1u;
    }

    return wait_for_cmd_completion(submitted_trb, out_slot, out_comp);
}

static int xhci_enable_slot(uint8_t *slot_id) {
    if (!slot_id) return 0;
    *slot_id = 0;
    uint8_t ev_slot = 0;
    uint8_t comp = 0;
    if (!xhci_submit_cmd(0, 0, TRB_TYPE_ENABLE_SLOT << 10, &ev_slot, &comp)) return 0;
    if (ev_slot == 0 || ev_slot >= XHCI_MAX_SLOTS) return 0;
    *slot_id = ev_slot;
    return 1;
}

static uint16_t default_mps_for_speed(uint8_t speed) {
    switch (speed) {
    case 2u: /* Low-speed */
        return 8u;
    case 4u: /* SuperSpeed */
    case 5u: /* SuperSpeedPlus */
        return 512u;
    case 1u: /* Full-speed */
    case 3u: /* High-speed */
    default:
        return 64u;
    }
}

static uint8_t *ctx_ptr(uint8_t *base, uint8_t ctx_size, unsigned index) {
    return base + (size_t)index * (size_t)ctx_size;
}

static void write_u32(uint8_t *p, unsigned word_idx, uint32_t val) {
    *(volatile uint32_t *)(p + word_idx * 4u) = val;
}

static void write_u64(uint8_t *p, unsigned word_idx, uint64_t val) {
    *(volatile uint64_t *)(p + word_idx * 4u) = val;
}

static int xhci_address_device(uint8_t slot_id, uint8_t port_num, uint8_t speed) {
    if (slot_id == 0 || slot_id >= XHCI_MAX_SLOTS) return 0;
    struct xhci_slot_state *st = &slots[slot_id];
    zero_bytes(st, sizeof(*st));
    st->in_use = 1;
    st->port_num = port_num;
    st->speed = speed;
    st->ctx_size = (xhci_hcc1 & (1u << 2)) ? 64u : 32u;
    st->max_dci = 1u;
    st->ep0_mps = default_mps_for_speed(speed);

    ring_init(&st->ep_rings[1]); /* EP0 is DCI 1 */
    dcbaa[slot_id] = ptr64(st->dev_ctx);

    /* Input Context layout:
     * index 0: Input Control Context
     * index 1: Slot Context
     * index 2: Endpoint Context 0 (DCI 1)
     */
    uint8_t *icc = ctx_ptr(st->in_ctx, st->ctx_size, 0);
    uint8_t *slot_ctx = ctx_ptr(st->in_ctx, st->ctx_size, 1);
    uint8_t *ep0_ctx = ctx_ptr(st->in_ctx, st->ctx_size, 2);

    /* Drop = 0, Add = Slot (bit 0) | EP0 (bit 1) */
    write_u32(icc, 0, 0);
    write_u32(icc, 1, (1u << 0) | (1u << 1));

    /* Slot context: context_entries = 1 (bits 31:27), speed (bits 23:20) */
    uint32_t s0 = (1u << 27) | (((uint32_t)speed & 0xFu) << 20);
    /* Root hub port number (bits 23:16) */
    uint32_t s1 = ((uint32_t)port_num & 0xFFu) << 16;
    write_u32(slot_ctx, 0, s0);
    write_u32(slot_ctx, 1, s1);

    /* EP0 context: CErr=3 (bits 2:1), EP Type=4 Control (bits 5:3), MPS (bits 31:16) */
    uint32_t e1 = (3u << 1) | (EP_TYPE_CTRL << 3) | ((uint32_t)st->ep0_mps << 16);
    uint64_t tr_dequeue = ptr64(st->ep_rings[1].trbs) | 1u; /* DCS = 1 */
    write_u32(ep0_ctx, 0, 0);
    write_u32(ep0_ctx, 1, e1);
    write_u64(ep0_ctx, 2, tr_dequeue);
    write_u32(ep0_ctx, 4, (uint32_t)st->ep0_mps); /* Average TRB Length */

    __asm__ volatile("" ::: "memory");
    uint8_t comp = 0;
    uint32_t ctrl = (TRB_TYPE_ADDR_DEV << 10) | ((uint32_t)slot_id << 24);
    if (!xhci_submit_cmd(ptr64(st->in_ctx), 0, ctrl, NULL, &comp)) {
        serial_text("xHCI: Address Device failed for slot ");
        serial_dec(slot_id);
        serial_text(" comp=");
        serial_dec(comp);
        serial_text("\r\n");
        st->in_use = 0;
        dcbaa[slot_id] = 0;
        return 0;
    }

    st->usb_dev.active = 1;
    st->usb_dev.slot_id = slot_id;
    st->usb_dev.port_num = port_num;
    st->usb_dev.speed = speed;
    st->usb_dev.ep0_mps = (uint8_t)(st->ep0_mps > 255u ? 255u : st->ep0_mps);

    serial_text("xHCI: addressed slot ");
    serial_dec(slot_id);
    serial_text(" on port ");
    serial_dec(port_num);
    serial_text("\r\n");
    return 1;
}

struct xhci_usb_device *xhci_get_device(uint8_t slot_id) {
    if (slot_id == 0 || slot_id >= XHCI_MAX_SLOTS) return NULL;
    if (!slots[slot_id].in_use || !slots[slot_id].usb_dev.active) return NULL;
    return &slots[slot_id].usb_dev;
}

static int wait_for_transfer_event(uint64_t expected_trb_addr, uint8_t *out_comp,
                                   uint32_t *out_residual) {
    volatile uint8_t *intr0 = xhci_runtime + 0x20u;
    for (uint32_t spin = 0; spin < 10000000u; ++spin) {
        struct xhci_trb *event = &event_ring[event_index];
        __asm__ volatile("" ::: "memory");
        uint32_t event_control = event->control;
        if ((event_control & 1u) == event_cycle) {
            uint32_t type = (event_control >> 10) & 0x3Fu;
            uint8_t completion = (uint8_t)(event->status >> 24);
            uint32_t residual = event->status & 0x00FFFFFFu;
            uint64_t param = event->parameter;

            event_index++;
            if (event_index == XHCI_TRBS) {
                event_index = 0;
                event_cycle ^= 1u;
            }
            mmio_write64(intr0, 0x18u, ptr64(&event_ring[event_index]) | XHCI_ERDP_EHB);

            if (type == TRB_TYPE_TRANSFER_EV && param == expected_trb_addr) {
                if (out_comp) *out_comp = completion;
                if (out_residual) *out_residual = residual;
                return completion == COMP_SUCCESS || completion == COMP_SHORT_PKT;
            }
            process_event_trb(event);
        }
        cpu_relax();
    }
    return 0;
}

int xhci_control_transfer(uint8_t slot_id, const struct usb_setup_packet *setup,
                          void *data, uint16_t len) {
    if (!controller_ready || !setup) return 0;
    if (slot_id == 0 || slot_id >= XHCI_MAX_SLOTS || !slots[slot_id].in_use) return 0;
    if (len > sizeof(ctrl_dma_buf)) return 0;

    struct xhci_slot_state *st = &slots[slot_id];
    struct xhci_ring *ep0 = &st->ep_rings[1];

    uint64_t setup_data = 0;
    copy_bytes(&setup_data, setup, sizeof(*setup));

    int dir_in = (setup->bmRequestType & 0x80u) != 0;
    uint32_t trt = 0u; /* No Data Stage */
    if (len > 0) {
        trt = dir_in ? 3u : 2u; /* IN Data Stage : OUT Data Stage */
        if (!dir_in && data) {
            copy_bytes(ctrl_dma_buf, data, len);
        }
    }

    uint32_t setup_ctrl = (TRB_TYPE_SETUP << 10) | TRB_IDT | (trt << 16);
    ring_enqueue(ep0, setup_data, 8u, setup_ctrl);

    if (len > 0) {
        uint32_t data_ctrl = (TRB_TYPE_DATA << 10) | (dir_in ? TRB_DIR_IN : 0u);
        ring_enqueue(ep0, ptr64(ctrl_dma_buf), len, data_ctrl);
    }

    /* Status stage direction is opposite to data stage (or IN if no data stage). */
    uint32_t status_dir = (len > 0 && dir_in) ? 0u : TRB_DIR_IN;
    uint32_t status_ctrl = (TRB_TYPE_STATUS << 10) | status_dir | TRB_IOC;
    uint64_t status_trb_addr = ring_enqueue(ep0, 0, 0, status_ctrl);

    ring_doorbell(slot_id, 1u);

    uint8_t comp = 0;
    uint32_t residual = 0;
    if (!wait_for_transfer_event(status_trb_addr, &comp, &residual)) {
        return 0;
    }
    if (len > 0 && dir_in && data) {
        uint16_t got = (residual <= len) ? (uint16_t)(len - residual) : len;
        if (got > 0) copy_bytes(data, ctrl_dma_buf, got);
    }
    return 1;
}

int xhci_setup_interrupt_in(uint8_t slot_id, uint8_t ep_num, uint16_t max_packet,
                            uint8_t interval, void *report_buf, uint16_t report_len) {
    if (!controller_ready || !report_buf || report_len == 0) return 0;
    if (slot_id == 0 || slot_id >= XHCI_MAX_SLOTS || !slots[slot_id].in_use) return 0;
    if (ep_num == 0 || ep_num > 15u) return 0;
    if (report_len > sizeof(slots[slot_id].intr_dma_buf)) return 0;

    struct xhci_slot_state *st = &slots[slot_id];
    uint8_t dci = (uint8_t)(ep_num * 2u + 1u); /* IN endpoint DCI = 2*ep + 1 */
    if (dci >= 32u) return 0;

    ring_init(&st->ep_rings[dci]);
    if (dci > st->max_dci) st->max_dci = dci;

    /* Prepare Input Context for Configure Endpoint */
    zero_bytes(st->in_ctx, sizeof(st->in_ctx));
    uint8_t *icc = ctx_ptr(st->in_ctx, st->ctx_size, 0);
    uint8_t *slot_ctx = ctx_ptr(st->in_ctx, st->ctx_size, 1);
    uint8_t *ep_ctx = ctx_ptr(st->in_ctx, st->ctx_size, dci);
    const uint8_t *cur_slot = ctx_ptr(st->dev_ctx, st->ctx_size, 1);

    write_u32(icc, 0, 0);
    write_u32(icc, 1, (1u << 0) | (1u << dci));

    uint32_t s0 = *(const volatile uint32_t *)(cur_slot + 0);
    s0 &= ~(0x1Fu << 27);
    s0 |= ((uint32_t)st->max_dci & 0x1Fu) << 27;
    write_u32(slot_ctx, 0, s0);
    write_u32(slot_ctx, 1, *(const volatile uint32_t *)(cur_slot + 4));

    uint8_t intr_exp = interval;
    if (st->speed == 1u || st->speed == 2u) {
        /* Full/Low speed interrupt interval in frames -> 125us microframes (2^3 = 8) */
        uint8_t clamped = interval ? interval : 1u;
        uint8_t exp = 3u;
        uint16_t frames = clamped;
        while (frames > 1u && exp < 10u) {
            frames >>= 1;
            exp++;
        }
        intr_exp = exp;
    } else if (intr_exp > 0) {
        intr_exp = (uint8_t)(intr_exp - 1u);
    }

    uint32_t e0 = ((uint32_t)intr_exp & 0xFFu) << 16;
    uint32_t e1 = (3u << 1) | (EP_TYPE_INTR_IN << 3) | (((uint32_t)max_packet & 0xFFFFu) << 16);
    uint64_t tr_dequeue = ptr64(st->ep_rings[dci].trbs) | 1u;

    write_u32(ep_ctx, 0, e0);
    write_u32(ep_ctx, 1, e1);
    write_u64(ep_ctx, 2, tr_dequeue);
    write_u32(ep_ctx, 4, report_len);

    __asm__ volatile("" ::: "memory");
    uint8_t comp = 0;
    uint32_t ctrl = (TRB_TYPE_CFG_EP << 10) | ((uint32_t)slot_id << 24);
    if (!xhci_submit_cmd(ptr64(st->in_ctx), 0, ctrl, NULL, &comp)) {
        serial_text("xHCI: Configure Endpoint failed slot=");
        serial_dec(slot_id);
        serial_text(" dci=");
        serial_dec(dci);
        serial_text(" comp=");
        serial_dec(comp);
        serial_text("\r\n");
        return 0;
    }

    st->intr_armed = 1;
    st->intr_dci = dci;
    st->intr_len = report_len;
    st->intr_user_buf = (uint8_t *)report_buf;
    st->intr_ready = 0;
    st->intr_received = 0;

    st->usb_dev.intr_ep_num = ep_num;
    st->usb_dev.intr_mps = (uint8_t)(max_packet > 255u ? 255u : max_packet);
    st->usb_dev.intr_interval = interval;

    uint32_t norm_ctrl = (TRB_TYPE_NORMAL << 10) | TRB_IOC;
    ring_enqueue(&st->ep_rings[dci], ptr64(st->intr_dma_buf), report_len, norm_ctrl);
    ring_doorbell(slot_id, dci);
    return 1;
}

int xhci_poll_interrupt_in(uint8_t slot_id, uint8_t ep_num, void *report_buf,
                           uint16_t report_len) {
    if (!controller_ready || !report_buf || report_len == 0) return -1;
    if (slot_id == 0 || slot_id >= XHCI_MAX_SLOTS || !slots[slot_id].in_use) return -1;
    uint8_t dci = (uint8_t)(ep_num * 2u + 1u);
    struct xhci_slot_state *st = &slots[slot_id];
    if (!st->intr_armed || st->intr_dci != dci) return -1;

    volatile uint8_t *intr0 = xhci_runtime + 0x20u;
    while (1) {
        struct xhci_trb *event = &event_ring[event_index];
        __asm__ volatile("" ::: "memory");
        uint32_t event_control = event->control;
        if ((event_control & 1u) != event_cycle) break;

        event_index++;
        if (event_index == XHCI_TRBS) {
            event_index = 0;
            event_cycle ^= 1u;
        }
        mmio_write64(intr0, 0x18u, ptr64(&event_ring[event_index]) | XHCI_ERDP_EHB);
        process_event_trb(event);
    }

    if (st->intr_ready) {
        uint16_t got = st->intr_received;
        if (got > report_len) got = report_len;
        copy_bytes(report_buf, st->intr_dma_buf, got);
        st->intr_ready = 0;
        st->intr_received = 0;
        return (int)got;
    }
    return 0;
}

static void ring_link_init(void) {
    zero_bytes(command_ring, sizeof(command_ring));
    command_ring[XHCI_RING_USABLE].parameter = ptr64(command_ring);
    command_ring[XHCI_RING_USABLE].control = (TRB_TYPE_LINK << 10) | TRB_TOGGLE_CYCLE | TRB_CYCLE;

    zero_bytes(event_ring, sizeof(event_ring));
    event_index = 0;
    event_cycle = 1;
    command_cycle = 1;
    command_index = 0;

    for (unsigned i = 0; i < XHCI_MAX_PORTS; ++i) {
        xhci_portsc[i] = 0;
        xhci_slot_ids[i] = 0;
    }
    for (unsigned i = 0; i < XHCI_MAX_SLOTS; ++i) {
        slots[i].in_use = 0;
    }
}

static int reset_controller(void) {
    uint32_t cmd = mmio_read32(xhci_op, XHCI_USBCMD);
    mmio_write32(xhci_op, XHCI_USBCMD, cmd & ~XHCI_CMD_RUN);
    if (!wait_mask(xhci_op, XHCI_USBSTS, XHCI_STS_HALTED, XHCI_STS_HALTED, 10000000u))
        return 0;
    mmio_write32(xhci_op, XHCI_USBCMD, mmio_read32(xhci_op, XHCI_USBCMD) | XHCI_CMD_RESET);
    if (!wait_mask(xhci_op, XHCI_USBCMD, XHCI_CMD_RESET, 0, 10000000u)) return 0;
    if (!wait_mask(xhci_op, XHCI_USBSTS, XHCI_STS_NOT_READY, 0, 10000000u)) return 0;
    return 1;
}

static int setup_controller(void) {
    uint32_t caplen = xhci_mmio[0];
    uint32_t hcs1 = mmio_read32(xhci_mmio, 0x04);
    uint32_t hcs2 = mmio_read32(xhci_mmio, 0x08);
    uint32_t hcc1 = mmio_read32(xhci_mmio, 0x10);
    uint32_t dboff = mmio_read32(xhci_mmio, 0x14) & ~3u;
    uint32_t rtsoff = mmio_read32(xhci_mmio, 0x18) & ~0x1Fu;

    xhci_hcc1 = hcc1;
    xhci_max_slots = hcs1 & 0xFFu;
    xhci_ports = (hcs1 >> 24) & 0xFFu;
    if (!xhci_ports || xhci_ports > XHCI_MAX_PORTS || !xhci_max_slots) return 0;
    if (xhci_max_slots >= XHCI_MAX_SLOTS) xhci_max_slots = XHCI_MAX_SLOTS - 1u;

    xhci_op = xhci_mmio + caplen;
    xhci_runtime = xhci_mmio + rtsoff;
    xhci_doorbells = xhci_mmio + dboff;

    claim_bios_handoff(hcc1);
    if (!reset_controller()) return 0;

    uint32_t page_size = mmio_read32(xhci_op, XHCI_PAGESIZE);
    if (!(page_size & 1u)) return 0;

    scratchpad_count = scratchpad_buffers(hcs2);
    if (scratchpad_count > XHCI_MAX_SCRATCHPAD) return 0;
    for (unsigned i = 0; i < scratchpad_count; ++i) {
        scratchpad_ptrs[i] = ptr64(scratchpads[i]);
    }

    ring_link_init();
    zero_bytes(dcbaa, sizeof(dcbaa));
    dcbaa[0] = scratchpad_count ? ptr64(scratchpad_ptrs) : 0;

    erst.address = ptr64(event_ring);
    erst.size = XHCI_TRBS;
    erst.reserved = 0;

    mmio_write64(xhci_op, XHCI_DCBAAP, ptr64(dcbaa));
    mmio_write64(xhci_op, XHCI_CRCR, ptr64(command_ring) | command_cycle);
    mmio_write32(xhci_op, XHCI_CONFIG, xhci_max_slots);

    volatile uint8_t *intr0 = xhci_runtime + 0x20u;
    mmio_write32(intr0, 0x00, 0);
    mmio_write32(intr0, 0x04, 0);
    mmio_write32(intr0, 0x08, 1);
    mmio_write64(intr0, 0x10, ptr64(&erst));
    mmio_write64(intr0, 0x18, ptr64(event_ring));

    mmio_write32(xhci_op, XHCI_USBCMD, mmio_read32(xhci_op, XHCI_USBCMD) | XHCI_CMD_RUN);
    if (!wait_mask(xhci_op, XHCI_USBSTS, XHCI_STS_HALTED, 0, 10000000u)) return 0;
    return 1;
}

int xhci_init(struct xhci_status *status) {
    controller_ready = 0;
    struct pci_device dev;
    uint64_t base = 0;
    if (status) {
        status->detected = status->started = status->port_count = status->connected_ports = 0;
        status->mmio_base = 0;
    }
    if (!find_xhci(&dev)) {
        serial_text("xHCI: no PCI xHCI controller found.\r\n");
        return 0;
    }
    if (status) {
        status->detected = 1;
        status->vendor_id = dev.vendor_id;
        status->device_id = dev.device_id;
        status->bus = dev.bus;
        status->slot = dev.slot;
        status->function = dev.function;
    }
    if (!decode_mmio_bar(&dev, &base)) {
        serial_text("xHCI: unsupported or invalid MMIO BAR (must be below 4 GiB).\r\n");
        return 0;
    }
    uint32_t command = pci_read32(dev.bus, dev.slot, dev.function, PCI_COMMAND) & 0xFFFFu;
    pci_write32(dev.bus, dev.slot, dev.function, PCI_COMMAND,
                command | PCI_COMMAND_MEM | PCI_COMMAND_MASTER);
    xhci_mmio = (volatile uint8_t *)(uintptr_t)base;
    if (status) status->mmio_base = base;

    serial_text("xHCI: controller found, MMIO=");
    serial_hex(base);
    serial_text("\r\n");

    if (!setup_controller()) {
        serial_text("xHCI: controller initialization failed.\r\n");
        return 0;
    }
    controller_ready = 1;
    if (status) {
        status->started = 1;
        status->port_count = (uint8_t)xhci_ports;
    }
    serial_text("xHCI: host controller running in polling mode; ports=");
    serial_dec(xhci_ports);
    serial_text("\r\n");
    return 1;
}

void xhci_poll_ports(struct xhci_status *status) {
    if (!controller_ready) return;
    unsigned connected = 0;

    for (unsigned i = 0; i < xhci_ports; ++i) {
        uint32_t off = XHCI_PORTSC + i * 0x10u;
        uint32_t v = mmio_read32(xhci_op, off);
        uint8_t speed = (uint8_t)((v >> 10) & 0xFu);

        if (v & XHCI_PORT_CCS) {
            ++connected;
            if (!(xhci_portsc[i] & XHCI_PORT_CCS)) {
                serial_text("xHCI: device connected on port ");
                serial_dec(i + 1);
                serial_text(" speed=");
                serial_dec(speed);
                serial_text("\r\n");
                if (!(v & XHCI_PORT_PED) && !(v & XHCI_PORT_PR)) {
                    mmio_write32(xhci_op, off, (v & ~XHCI_PORT_CHANGE) | XHCI_PORT_PR);
                }
            }

            if ((v & XHCI_PORT_PED) && !xhci_slot_ids[i]) {
                uint8_t slot = 0;
                if (xhci_enable_slot(&slot)) {
                    xhci_slot_ids[i] = slot;
                    serial_text("xHCI: enabled slot ");
                    serial_dec(slot);
                    serial_text(" for port ");
                    serial_dec(i + 1);
                    serial_text("\r\n");
                    if (!xhci_address_device(slot, (uint8_t)(i + 1u), speed)) {
                        xhci_slot_ids[i] = 0;
                    }
                } else {
                    serial_text("xHCI: Enable Slot failed for port ");
                    serial_dec(i + 1);
                    serial_text("\r\n");
                }
            }
        } else if (xhci_portsc[i] & XHCI_PORT_CCS) {
            serial_text("xHCI: device disconnected from port ");
            serial_dec(i + 1);
            serial_text("\r\n");
            uint8_t old_slot = xhci_slot_ids[i];
            if (old_slot > 0 && old_slot < XHCI_MAX_SLOTS) {
                slots[old_slot].in_use = 0;
                slots[old_slot].usb_dev.active = 0;
                dcbaa[old_slot] = 0;
            }
            xhci_slot_ids[i] = 0;
        }

        if (v & XHCI_PORT_CHANGE) {
            uint32_t writable = v & ((1u << 9) | (0xFu << 5) | (3u << 14) | (1u << 16) | (7u << 25));
            mmio_write32(xhci_op, off, writable | (v & XHCI_PORT_CHANGE));
        }
        xhci_portsc[i] = v;
    }

    if (status) status->connected_ports = (uint8_t)connected;
}

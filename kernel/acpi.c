/* SPDX-License-Identifier: MIT */
#include "acpi.h"
#include "ports.h"
#include "serial.h"
#include <stddef.h>

#define ACPI_RSDP_SIG "RSD PTR "
#define ACPI_SMI_ENABLE 0xA0u
#define ACPI_ENABLE_WAIT 1000000u

struct rsdp_v1 {
    char signature[8]; uint8_t checksum; char oemid[6]; uint8_t revision;
    uint32_t rsdt_address;
} __attribute__((packed));
struct rsdp_v2 {
    struct rsdp_v1 v1; uint32_t length; uint64_t xsdt_address;
    uint8_t ext_checksum; uint8_t reserved[3];
} __attribute__((packed));
struct sdt_header {
    char signature[4]; uint32_t length; uint8_t revision; uint8_t checksum;
    char oemid[6]; char oem_table_id[8]; uint32_t oem_revision;
    uint32_t creator_id; uint32_t creator_revision;
} __attribute__((packed));
struct gas {
    uint8_t space_id, bit_width, bit_offset, access_size;
    uint64_t address;
} __attribute__((packed));

static volatile struct sdt_header *fadt;
static volatile uint32_t pm1a_cnt, pm1b_cnt, smi_cmd;
static volatile uint8_t acpi_enable_cmd, pm1_cnt_len;
static uint16_t slp_typa, slp_typb;
static int ready;

static int checksum_ok(const volatile uint8_t *p, uint32_t n) {
    uint8_t sum=0; for(uint32_t i=0;i<n;i++) sum=(uint8_t)(sum+p[i]);
    return sum==0;
}
static int sig(const volatile char *p,const char *s,unsigned n) {
    for(unsigned i=0;i<n;i++) if(p[i]!=s[i]) return 0;
    return 1;
}
static volatile struct rsdp_v1 *find_rsdp(void) {
    /* EBDA first, then the BIOS area mandated by ACPI. */
    uint16_t ebda_seg=*(volatile uint16_t *)(uintptr_t)0x40E;
    uint32_t ebda=(uint32_t)ebda_seg<<4;
    uint32_t starts[2]={ebda,0xE0000u};
    uint32_t limits[2]={ebda+1024u,0x100000u};
    for(int r=0;r<2;r++) {
        if(!starts[r] || starts[r]>=0x100000u) continue;
        for(uint32_t a=starts[r];a+sizeof(struct rsdp_v1)<=limits[r];a+=16) {
            volatile struct rsdp_v1 *p=(volatile struct rsdp_v1 *)(uintptr_t)a;
            if(sig(p->signature,ACPI_RSDP_SIG,8) && checksum_ok((volatile uint8_t*)p,20)) return p;
        }
    }
    return 0;
}
static volatile struct sdt_header *find_table(volatile struct sdt_header *root,
                                               const char *name,int xsdt) {
    if(!root || root->length<sizeof(*root)) return 0;
    uint32_t step=xsdt?8u:4u;
    uint32_t count=(root->length-(uint32_t)sizeof(*root))/step;
    volatile uint8_t *entries=(volatile uint8_t*)root+sizeof(*root);
    for(uint32_t i=0;i<count;i++) {
        uint64_t addr=0;
        if(xsdt) addr=*(volatile uint64_t *)(entries+i*step);
        else addr=*(volatile uint32_t *)(entries+i*step);
        if(!addr || addr>=0x100000000ull) continue;
        volatile struct sdt_header *h=(volatile struct sdt_header *)(uintptr_t)addr;
        if(sig(h->signature,name,4) && h->length>=sizeof(*h) && h->length<0x100000u &&
           checksum_ok((volatile uint8_t*)h,h->length)) return h;
    }
    return 0;
}
static int find_s5(volatile struct sdt_header *dsdt,uint16_t *a,uint16_t *b) {
    if(!dsdt || dsdt->length<sizeof(*dsdt)) return 0;
    volatile uint8_t *p=(volatile uint8_t*)dsdt+sizeof(*dsdt);
    uint32_t n=dsdt->length-(uint32_t)sizeof(*dsdt);
    /* AML NameOp "_S5_" PackageOp: accept the common small package encoding. */
    for(uint32_t i=0;i+8<n;i++) {
        if(p[i]==0x08 && p[i+1]=='_' && p[i+2]=='S' && p[i+3]=='5' && p[i+4]=='_') {
            uint32_t q=i+5;
            if(p[q]==0x12) q++;
            uint8_t pkg=p[q++];
            if((pkg&0xC0u)==0x40u) q+=(pkg>>6);
            if(q+3>n) return 0;
            uint8_t elems=p[q++];
            if(elems<2) return 0;
            uint8_t x=p[q++],y=p[q++];
            if(x==0x0A && q<n) x=p[q++];
            if(y==0x0A && q<n) y=p[q++];
            if(x>7 || y>7) return 0;
            *a=(uint16_t)x; *b=(uint16_t)y;
            return 1;
        }
    }
    return 0;
}
int acpi_init(void) {
    ready=0; fadt=0; pm1a_cnt=pm1b_cnt=smi_cmd=0;
    volatile struct rsdp_v1 *r=find_rsdp();
    if(!r) { serial_text("ACPI: RSDP not found\r\n"); return 0; }
    volatile struct sdt_header *root=0; int xsdt=0;
    if(r->revision>=2) {
        volatile struct rsdp_v2 *r2=(volatile struct rsdp_v2*)r;
        if(r2->length>=sizeof(*r2) && r2->length<4096u &&
           checksum_ok((volatile uint8_t*)r2,r2->length) &&
           r2->xsdt_address && r2->xsdt_address<0x100000000ull) {
            root=(volatile struct sdt_header *)(uintptr_t)r2->xsdt_address;
            xsdt=1;
        }
    }
    if(!root && r->rsdt_address) root=(volatile struct sdt_header *)(uintptr_t)r->rsdt_address;
    if(!root || root->length<sizeof(*root) || root->length>0x100000u ||
       !checksum_ok((volatile uint8_t*)root,root->length)) {
        serial_text("ACPI: invalid RSDT/XSDT\r\n"); return 0;
    }
    fadt=find_table(root,"FACP",xsdt);
    if(!fadt || fadt->length<90) { serial_text("ACPI: FADT missing/short\r\n"); return 0; }
    volatile uint8_t *f=(volatile uint8_t*)fadt;
    pm1a_cnt=*(volatile uint32_t*)(f+64);
    pm1b_cnt=*(volatile uint32_t*)(f+68);
    smi_cmd=*(volatile uint32_t*)(f+48);
    acpi_enable_cmd=f[52]; pm1_cnt_len=f[89];
    /* Prefer extended GAS blocks when they describe system I/O. */
    if(fadt->length>=184) {
        volatile struct gas *ga=(volatile struct gas*)(f+172);
        if(ga->space_id==1 && ga->address && ga->address<=0xFFFFu) pm1a_cnt=(uint32_t)ga->address;
        volatile struct gas *gb=(volatile struct gas*)(f+184);
        if(fadt->length>=196 && gb->space_id==1 && gb->address && gb->address<=0xFFFFu) pm1b_cnt=(uint32_t)gb->address;
    }
    if(!pm1a_cnt || pm1a_cnt>0xFFFFu || pm1_cnt_len<2) {
        serial_text("ACPI: PM1 control I/O block unavailable\r\n"); return 0;
    }
    if(smi_cmd && acpi_enable_cmd && !(inw((uint16_t)pm1a_cnt)&1u)) {
        outb((uint16_t)smi_cmd,acpi_enable_cmd);
        for(unsigned i=0;i<ACPI_ENABLE_WAIT;i++) if(inw((uint16_t)pm1a_cnt)&1u) break;
    }
    if (!(inw((uint16_t)pm1a_cnt) & 1u)) {
        serial_text("ACPI: firmware did not enable SCI_EN; poweroff disabled\\r\\n");
        return 0;
    }
    volatile uint32_t dsdt_addr=*(volatile uint32_t*)(f+40);
    if(fadt->length>=148) {
        uint64_t xdsdt=*(volatile uint64_t*)(f+140);
        if(xdsdt && xdsdt<0x100000000ull) dsdt_addr=(uint32_t)xdsdt;
    }
    if(!dsdt_addr) return 0;
    volatile struct sdt_header *dsdt=(volatile struct sdt_header *)(uintptr_t)dsdt_addr;
    if(dsdt->length<sizeof(*dsdt) || dsdt->length>0x100000u ||
       !checksum_ok((volatile uint8_t*)dsdt,dsdt->length) ||
       !find_s5(dsdt,(uint16_t*)&slp_typa,(uint16_t*)&slp_typb)) {
        serial_text("ACPI: _S5_ sleep package not found\r\n"); return 0;
    }
    slp_typa=(uint16_t)(slp_typa<<10); slp_typb=(uint16_t)(slp_typb<<10);
    ready=1;
    serial_text("ACPI: S5 power management ready\r\n");
    return 1;
}
int acpi_available(void) { return ready; }
int acpi_poweroff(void) {
    if(!ready || !pm1a_cnt) return 0;
    __asm__ volatile("cli");
    uint16_t a=(uint16_t)(inw((uint16_t)pm1a_cnt)&~(uint16_t)0x3C00u);
    outw((uint16_t)pm1a_cnt,(uint16_t)(a|slp_typa|0x2000u));
    if(pm1b_cnt && pm1b_cnt<=0xFFFFu) {
        uint16_t b=(uint16_t)(inw((uint16_t)pm1b_cnt)&~(uint16_t)0x3C00u);
        outw((uint16_t)pm1b_cnt,(uint16_t)(b|slp_typb|0x2000u));
    }
    for(volatile unsigned i=0;i<1000000u;i++) __asm__ volatile("pause");
    return 1;
}

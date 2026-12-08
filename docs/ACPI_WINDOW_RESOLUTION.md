# ACPI, window controls and display modes

## ACPI shutdown
The kernel scans the EBDA and BIOS ROM area for the ACPI RSDP, validates the
RSDT/XSDT and FADT/DSDT checksums, enables ACPI mode through the FADT SMI
command when needed, reads the AML `_S5_` sleep types, and writes SLP_TYP /
SLP_EN to the PM1a and optional PM1b control registers. If ACPI tables or S5
are unavailable, the kernel retains QEMU/Bochs/VirtualBox legacy shutdown
ports. The ACPI table scan currently assumes ACPI tables are identity-mapped
below 4 GiB by the bootstrap page tables.

## Window controls
- Terminal window: drag its title bar; drag the bottom-right grip to resize.
- NAP GUI windows: drag the title bar; drag the bottom-right grip to resize.
- Minimum dimensions and screen-edge clamping prevent windows from being lost
  outside the framebuffer. NAP content controls currently use fixed offsets;
  larger windows provide more space but do not yet implement responsive
  reflow for every individual app.

## Display resolutions
GRUB now requests the highest listed mode it can actually provide and passes
the selected framebuffer with `gfxpayload=keep`. Added boot entries include
1440x900, 1600x900, 1680x1050, 1920x1200 and 2560x1440. The framebuffer
renderer accepts up to 2560x1440.

A boot menu entry cannot force a resolution that the graphics adapter, GRUB
video driver, firmware, or VM virtual GPU does not expose. Select
"GRUB - Available video modes" to inspect the modes supported by the current
boot environment. If the VM exposes only 800x600, increase its virtual video
memory / enable 3D or use a virtual graphics adapter with larger mode support.

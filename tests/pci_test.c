#include "pci.h"
#include "check.h"
int main(void) {
    CHECK_STR(pci_usb_type(PCI_PROGIF_UHCI), "UHCI");
    CHECK_STR(pci_usb_type(PCI_PROGIF_OHCI), "OHCI");
    CHECK_STR(pci_usb_type(PCI_PROGIF_EHCI), "EHCI");
    CHECK_STR(pci_usb_type(PCI_PROGIF_XHCI), "xHCI");
    CHECK_STR(pci_usb_type(0x7F), "Unknown USB controller");
    return check_report("pci_test");
}

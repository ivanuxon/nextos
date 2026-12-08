/* SPDX-License-Identifier: MIT */
#ifndef NEXTOS_ACPI_H
#define NEXTOS_ACPI_H
#include <stdint.h>
/* Discover ACPI tables and enable the ACPI power-management interface. */
int acpi_init(void);
/* Request S5 soft-off. Returns 1 if a valid ACPI power-off command was issued. */
int acpi_poweroff(void);
int acpi_available(void);
#endif

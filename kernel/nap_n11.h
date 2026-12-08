/* SPDX-License-Identifier: MIT */
#ifndef NXOS_NAP_N11_H
#define NXOS_NAP_N11_H
void nap_n11_init(void);
void nap_n11_render(void);
void nap_n11_shutdown(void);
/* Route pointer input to the NAP window selected by NWM. */
void nap_n11_pointer(int x,int y,int down,int pressed,int released);
#endif

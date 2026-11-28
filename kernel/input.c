/* SPDX-License-Identifier: MIT */
#include "input.h"

#define SC_LSHIFT_MAKE  0x2A
#define SC_RSHIFT_MAKE  0x36
#define SC_CAPS_MAKE    0x3A
#define SC_EXT_PREFIX   0xE0
#define SC_EXT_UP       0x48
#define SC_EXT_DOWN     0x50
#define SC_BREAK_BIT    0x80
#define SC_TABLE_SIZE   58

/* US layout, scancode set 1 (index = make code). 0 = no character. */
static const char keymap_plain[SC_TABLE_SIZE] = {
    [2]='1',[3]='2',[4]='3',[5]='4',[6]='5',[7]='6',[8]='7',[9]='8',[10]='9',[11]='0',
    [12]='-',[13]='=',[14]='\b',
    [16]='q',[17]='w',[18]='e',[19]='r',[20]='t',[21]='y',[22]='u',[23]='i',[24]='o',[25]='p',
    [26]='[',[27]=']',[28]='\n',
    [30]='a',[31]='s',[32]='d',[33]='f',[34]='g',[35]='h',[36]='j',[37]='k',[38]='l',
    [39]=';',[40]='\'',[41]='`',[43]='\\',
    [44]='z',[45]='x',[46]='c',[47]='v',[48]='b',[49]='n',[50]='m',
    [51]=',',[52]='.',[53]='/',[57]=' '
};

static const char keymap_shift[SC_TABLE_SIZE] = {
    [2]='!',[3]='@',[4]='#',[5]='$',[6]='%',[7]='^',[8]='&',[9]='*',[10]='(',[11]=')',
    [12]='_',[13]='+',[14]='\b',
    [16]='Q',[17]='W',[18]='E',[19]='R',[20]='T',[21]='Y',[22]='U',[23]='I',[24]='O',[25]='P',
    [26]='{',[27]='}',[28]='\n',
    [30]='A',[31]='S',[32]='D',[33]='F',[34]='G',[35]='H',[36]='J',[37]='K',[38]='L',
    [39]=':',[40]='"',[41]='~',[43]='|',
    [44]='Z',[45]='X',[46]='C',[47]='V',[48]='B',[49]='N',[50]='M',
    [51]='<',[52]='>',[53]='?',[57]=' '
};

void kbd_decoder_init(struct kbd_decoder *d) {
    d->shift = 0;
    d->caps = 0;
    d->extended = 0;
}

static int is_letter(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

int kbd_decode(struct kbd_decoder *d, uint8_t sc) {
    if (sc == SC_EXT_PREFIX) { d->extended = 1; return 0; }

    if (d->extended) {
        d->extended = 0;
        if (sc == SC_EXT_UP) return KEY_UP;
        if (sc == SC_EXT_DOWN) return KEY_DOWN;
        return 0;   /* other extended keys and fake-shift sequences are ignored */
    }

    if (sc == SC_LSHIFT_MAKE || sc == SC_RSHIFT_MAKE) { d->shift = 1; return 0; }
    if (sc == (SC_LSHIFT_MAKE | SC_BREAK_BIT) || sc == (SC_RSHIFT_MAKE | SC_BREAK_BIT)) {
        d->shift = 0;
        return 0;
    }
    if (sc == SC_CAPS_MAKE) { d->caps ^= 1; return 0; }
    if (sc & SC_BREAK_BIT) return 0;
    if (sc >= SC_TABLE_SIZE) return 0;

    char c = d->shift ? keymap_shift[sc] : keymap_plain[sc];
    if (c && is_letter(c) && d->caps) {
        /* Caps Lock inverts the case of letters only. */
        c = (char)(c >= 'a' ? c - 'a' + 'A' : c - 'A' + 'a');
    }
    return (unsigned char)c;
}

void mouse_decoder_init(struct mouse_decoder *d) {
    d->cycle = 0;
}

int mouse_decode(struct mouse_decoder *d, uint8_t byte, struct mouse_event *ev) {
    if (d->cycle == 0 && !(byte & 0x08)) return 0;   /* out of sync: bit 3 is always set */

    d->packet[d->cycle++] = byte;
    if (d->cycle < 3) return 0;
    d->cycle = 0;

    uint8_t flags = d->packet[0];
    ev->dx = 0;
    ev->dy = 0;
    if (!(flags & 0x40)) ev->dx = (int8_t)d->packet[1];    /* ignore X overflow */
    if (!(flags & 0x80)) ev->dy = -(int8_t)d->packet[2];   /* PS/2 Y grows upwards */
    ev->left = (flags & 0x01) != 0;
    ev->right = (flags & 0x02) != 0;
    return 1;
}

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

static const char keymap_russian_shift[SC_TABLE_SIZE] = {
    [2]='!',[3]='"',[4]='#',[5]=';',[6]='%',[7]=':',[8]='?',[9]='*',
    [10]='(',[11]=')',[12]='_',[13]='+'
};

static const uint16_t keymap_russian[SC_TABLE_SIZE] = {
    [16]=0x0439,[17]=0x0446,[18]=0x0443,[19]=0x043A,[20]=0x0435,[21]=0x043D,
    [22]=0x0433,[23]=0x0448,[24]=0x0449,[25]=0x0437,[26]=0x0445,[27]=0x044A,
    [30]=0x0444,[31]=0x044B,[32]=0x0432,[33]=0x0430,[34]=0x043F,[35]=0x0440,
    [36]=0x043E,[37]=0x043B,[38]=0x0434,[39]=0x0436,[40]=0x044D,[41]=0x0451,
    [44]=0x044F,[45]=0x0447,[46]=0x0441,[47]=0x043C,[48]=0x0438,[49]=0x0442,
    [50]=0x044C,[51]=0x0431,[52]=0x044E,[53]='.'
};

static int is_letter(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

static uint32_t ru_upper(uint32_t cp) {
    if (cp == 0x0451u) return 0x0401u;
    if (cp >= 0x0430u && cp <= 0x044Fu) return cp - 0x20u;
    return cp;
}

void kbd_decoder_init(struct kbd_decoder *d) {
    d->shift = 0; d->caps = 0; d->extended = 0;
    d->alt = 0; d->layout = 1; d->combo_latched = 0;
}

void kbd_toggle_layout(struct kbd_decoder *d) { d->layout ^= 1u; }
int kbd_is_russian(const struct kbd_decoder *d) { return d->layout != 0; }

static int maybe_toggle_combo(struct kbd_decoder *d) {
    if (d->alt && d->shift) {
        if (!d->combo_latched) { d->combo_latched = 1; return 1; }
    } else d->combo_latched = 0;
    return 0;
}

int kbd_translate_ascii(const struct kbd_decoder *d, int key) {
    if (!d || !d->layout || key < 32 || key > 126) return key;
    char c = (char)key;
    int upper = (c >= 'A' && c <= 'Z') || c == '{' || c == '}' || c == ':' ||
                c == '"' || c == '~' || c == '<' || c == '>';
    if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
    /* USB HID emits US-layout characters; map the physical QWERTY letter. */
    static const char *us = "qwertyuiopasdfghjklzxcvbnm";
    static const uint16_t ru[] = {
        0x0439,0x0446,0x0443,0x043A,0x0435,0x043D,0x0433,0x0448,0x0449,0x0437,
        0x0445,0x0444,0x044B,0x0432,0x0430,0x043F,0x0440,0x043E,0x043B,0x0434,
        0x044F,0x0447,0x0441,0x043C,0x0438,0x0442
    };
    for (unsigned i=0; us[i]; ++i) if (c == us[i]) {
        uint32_t cp = ru[i];
        if (upper) cp = ru_upper(cp);
        return KEY_UNICODE_BASE + (int)cp;
    }
    switch (c) {
    case '@': return '"';
    case '$': return ';';
    case '^': return ':';
    case '&': return '?';
    case '[': case '{': return KEY_UNICODE_BASE + (upper ? 0x0425 : 0x0445);
    case ']': case '}': return KEY_UNICODE_BASE + (upper ? 0x042A : 0x044A);
    case ';': case ':': return KEY_UNICODE_BASE + (upper ? 0x0416 : 0x0436);
    case '\'': case '"': return KEY_UNICODE_BASE + (upper ? 0x042D : 0x044D);
    case '`': case '~': return KEY_UNICODE_BASE + (upper ? 0x0401 : 0x0451);
    case ',': case '<': return KEY_UNICODE_BASE + (upper ? 0x0411 : 0x0431);
    case '.': case '>': return KEY_UNICODE_BASE + (upper ? 0x042E : 0x044E);
    case '/': return '/';
    case '?': return ',';
    default: return key;
    }
}

int kbd_decode(struct kbd_decoder *d, uint8_t sc) {
    if (sc == SC_EXT_PREFIX) { d->extended = 1; return 0; }
    if (d->extended) {
        d->extended = 0;
        if (sc == 0x38u) { d->alt = 1; return maybe_toggle_combo(d) ? KEY_LAYOUT_TOGGLE : 0; }
        if (sc == 0xB8u) { d->alt = 0; (void)maybe_toggle_combo(d); return 0; }
        if (sc == SC_EXT_UP) return KEY_UP;
        if (sc == SC_EXT_DOWN) return KEY_DOWN;
        return 0;
    }
    if (sc == 0x38u) { d->alt = 1; return maybe_toggle_combo(d) ? KEY_LAYOUT_TOGGLE : 0; }
    if (sc == 0xB8u) { d->alt = 0; (void)maybe_toggle_combo(d); return 0; }
    if (sc == SC_LSHIFT_MAKE || sc == SC_RSHIFT_MAKE) {
        d->shift = 1; return maybe_toggle_combo(d) ? KEY_LAYOUT_TOGGLE : 0;
    }
    if (sc == (SC_LSHIFT_MAKE | SC_BREAK_BIT) || sc == (SC_RSHIFT_MAKE | SC_BREAK_BIT)) {
        d->shift = 0; (void)maybe_toggle_combo(d); return 0;
    }
    if (sc == SC_CAPS_MAKE) { d->caps ^= 1; return 0; }
    if (sc & SC_BREAK_BIT) return 0;
    if (sc >= SC_TABLE_SIZE) return 0;

    if (d->layout && d->shift && keymap_russian_shift[sc])
        return (unsigned char)keymap_russian_shift[sc];
    if (d->layout && keymap_russian[sc]) {
        uint32_t cp = keymap_russian[sc];
        if (cp < 0x80u) {
            if (d->shift && sc == 53u) return ',';
            return (int)cp;
        }
        if (d->shift ^ d->caps) cp = ru_upper(cp);
        return KEY_UNICODE_BASE + (int)cp;
    }
    char c = d->shift ? keymap_shift[sc] : keymap_plain[sc];
    if (c && is_letter(c) && d->caps)
        c = (char)(c >= 'a' ? c - 'a' + 'A' : c - 'A' + 'a');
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

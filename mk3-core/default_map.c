/* default_map.c - mk3d default note/CC assignment, as verified in
 * unified_driver/mk3d.c: pads -> notes 36-51 (bottom-up), buttons -> CC 20+
 * in bit order over all named buttons (knob touch bits 72-79 excluded),
 * knobs -> CC 71-78, strip -> CC 1, encoder rotation -> CC 119. */
#include "default_map.h"

uint8_t mk3_pad_note(int pad)
{
    int row_from_bottom = 3 - pad / 4;
    int col = pad % 4;
    return (uint8_t)(36 + row_from_bottom * 4 + col);
}

int32_t mk3_default_note_or_cc(const struct mk3_control *c)
{
    if (!c)
        return -1;
    switch (c->kind) {
    case MK3_K_PAD:
        return mk3_pad_note(c->aux);
    case MK3_K_KNOB:
        return 71 + c->aux;
    case MK3_K_STRIP:
        return 1;
    case MK3_K_ENCODER:
        return 119;
    case MK3_K_BUTTON:
        break;
    }
    if (c->bit < 0)
        return -1;   /* A-H, VARIATION: input unverified */
    /* CC 20+ in bit order over all named buttons (touch bits excluded) */
    int cc = 20;
    for (int i = 0; i < MK3_CONTROL_COUNT; i++) {
        const struct mk3_control *o = &mk3_controls[i];
        if (o->kind != MK3_K_BUTTON || o->bit < 0 || o->bit >= 72)
            continue;
        if (o->bit == c->bit)
            return cc;
        cc++;
    }
    return -1;
}

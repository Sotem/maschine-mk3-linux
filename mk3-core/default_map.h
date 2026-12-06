/* default_map.h - mk3d default note/CC assignment. */
#ifndef MK3_DEFAULT_MAP_H
#define MK3_DEFAULT_MAP_H

#include "mk3_core.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Pad index (0 = top-left) -> MIDI note; note rows run bottom-up
 * (bottom-left pad "1" = note 36). */
uint8_t mk3_pad_note(int pad);

/* Default note/CC for a control: pads 36-51, buttons CC 20+ in bit order
 * (touch bits 72-79 excluded), knobs 71-78, strip CC 1, encoder CC 119.
 * -1 if unmapped. */
int32_t mk3_default_note_or_cc(const struct mk3_control *c);

#ifdef __cplusplus
}
#endif

#endif /* MK3_DEFAULT_MAP_H */

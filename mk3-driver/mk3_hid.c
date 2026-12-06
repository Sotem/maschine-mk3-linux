// mk3_hid.c - HID driver for the MK3 control surface (USB interface 4).
//
// Binds the hid_device usbhid creates, decodes input reports 0x01
// (buttons/knobs/strip/4D-encoder) and 0x02 (pads) in raw_event, and emits
// MIDI on the sequencer Out port, evdev events on the input device, and
// press-state for LED rendering. Decoding replicates the verified mk3-gui/
// mk3d logic, including the decay-tail pad release heuristic.
#include <linux/module.h>
#include <linux/hid.h>
#include <linux/jiffies.h>

#include "mk3.h"

static int mk3_hid_probe(struct hid_device *hdev, const struct hid_device_id *id)
{
    struct mk3_device *mk3;
    int ret;

    ret = hid_parse(hdev);
    if (ret) {
        hid_err(hdev, "hid_parse failed: %d\n", ret);
        return ret;
    }
    /* HIDDEV: a hid_driver is attached. On 6.18 usbhid only submits the
     * interrupt IN URB on open (or with HID_QUIRK_ALWAYS_POLL), so open
     * the device here to start polling for input reports. */
    ret = hid_hw_start(hdev, HID_CONNECT_HIDRAW | HID_CONNECT_HIDDEV);
    if (ret) {
        hid_err(hdev, "hid_hw_start failed: %d\n", ret);
        return ret;
    }
    ret = hid_hw_open(hdev);
    if (ret) {
        hid_hw_stop(hdev);
        hid_err(hdev, "hid_hw_open failed: %d\n", ret);
        return ret;
    }
    mk3 = mk3_alloc(hdev);
    if (!mk3) {
        hid_hw_stop(hdev);
        return -ENOMEM;
    }
    ret = mk3_device_start(mk3);
    if (ret) {
        hid_hw_stop(hdev);
        return ret;
    }
    mk3_usb_set_device(mk3);
    hid_info(hdev, "Maschine MK3 control surface bound\n");
    return 0;
}

static void mk3_hid_remove(struct hid_device *hdev)
{
    struct mk3_device *mk3 = hid_get_drvdata(hdev);

    if (mk3) {
        mk3_usb_set_device(NULL);
        mk3_device_stop(mk3);   /* also cancels the render work */
    }
    hid_hw_close(hdev);
    hid_hw_stop(hdev);
    hid_info(hdev, "Maschine MK3 control surface released\n");
}

static const struct hid_device_id mk3_hid_ids[] = {
    { HID_USB_DEVICE(MK3_VID, MK3_PID) },
    { }
};
MODULE_DEVICE_TABLE(hid, mk3_hid_ids);

static struct hid_driver mk3_hid_driver = {
    .name = "mk3",
    .id_table = mk3_hid_ids,
    .probe = mk3_hid_probe,
    .remove = mk3_hid_remove,
    .raw_event = mk3_raw_event,
};

int mk3_hid_init(void)
{
    return hid_register_driver(&mk3_hid_driver);
}

void mk3_hid_exit(void)
{
    hid_unregister_driver(&mk3_hid_driver);
}

/* ---------------- input decoding ---------------- */

static void mk3_mark_input(struct mk3_device *mk3)
{
    mk3->last_input_jiffies = jiffies;
}

/* The device retransmits recent events in following reports. On fast
 * re-presses a stale release of the previous press arrives right after
 * the fresh strike; releases within this window of a pad's strike are
 * skipped -- the retransmission (or the real release) still ends the
 * note. One scan interval is ~25ms, so this covers the same and the
 * next report. */
#define MK3_RELEASE_GUARD_MS 30

/* One three-byte pad event slot: pad index, state byte, value.
 * States (verified, see driver/protocol.md):
 *   strike: b2 in 0x00..0x1f (velocity)
 *   pressure: b2 in 0x40..0x4f (nibble 0-15) on a held pad
 *   release: b2 == 0x40 && b3 == 0
 *   decay tail: b2 0x20/0x30 with b3 == 0 on a held pad = release
 * The hardware appends a stale pressure sample after the release in the
 * same report; pressure bytes must never re-strike. */
static void mk3_handle_pad_slot(struct mk3_device *mk3, int pad,
                                uint8_t b2, uint8_t b3)
{
    bool decay_tail = (b2 == 0x20 || b2 == 0x30) && b3 == 0;
    bool release = (b2 == MK3_PAD_RELEASE && b3 == 0);
    unsigned long flags;
    int idx;

    if (pad >= MK3_PAD_COUNT)
        return;
    idx = mk3_control_index_of(MK3_K_PAD, (uint8_t)pad);
    if (idx < 0)
        return;
    mk3_mark_input(mk3);

    spin_lock_irqsave(&mk3->state_lock, flags);
    if (release || (decay_tail && mk3->pad_down[pad])) {
        if (mk3->pad_down[pad] &&
            time_before(jiffies, mk3->pad_strike_jiffies[pad] +
                        msecs_to_jiffies(MK3_RELEASE_GUARD_MS))) {
            /* stale release tail right after a re-press */
            spin_unlock_irqrestore(&mk3->state_lock, flags);
            return;
        }
        if (mk3->pad_down[pad]) {
            uint8_t channel, note;
            mk3->pad_down[pad] = false;
            mk3->pad_pressure[pad] = 0;
            mk3->pressed[idx / 8] &= (uint8_t)~(1u << (idx % 8));
            channel = (uint8_t)mk3_cfg_channel(&mk3->cfg, idx);
            note = (uint8_t)mk3_cfg_note_or_cc(&mk3->cfg, idx);
            if (mk3_midi_enabled(mk3, idx)) {
                mk3_seq_emit(mk3, SNDRV_SEQ_EVENT_NOTEOFF, channel, note, 64);
                mk3_seq_emit_pressure(mk3);
            }
            mk3_input_pad(mk3, pad, 0);
        }
        spin_unlock_irqrestore(&mk3->state_lock, flags);
        mk3_leds_schedule(mk3);
        return;
    }
    if (b2 <= 0x1f) {
        uint16_t strike = (uint16_t)((b2 << 8) | b3);
        uint8_t channel, note, vel;
        bool held = mk3->pad_down[pad];

        /* the device retransmits recent strikes in following reports, and
         * the retransmissions of an older strike interleave with a newer
         * one: a key matching either of the last two accepted strikes is
         * a retransmission, not a new press */
        if (held && (mk3->pad_last_strike[pad] == strike ||
                     mk3->pad_prev_strike[pad] == strike)) {
            spin_unlock_irqrestore(&mk3->state_lock, flags);
            return;
        }
        channel = (uint8_t)mk3_cfg_channel(&mk3->cfg, idx);
        note = (uint8_t)mk3_cfg_note_or_cc(&mk3->cfg, idx);
        /* a differing strike while held is a re-press that arrived
         * before the previous release: retrigger */
        if (held && mk3_midi_enabled(mk3, idx))
            mk3_seq_emit(mk3, SNDRV_SEQ_EVENT_NOTEOFF, channel, note, 64);
        vel = mk3->vel_lut[b2];
        mk3->pad_down[pad] = true;
        mk3->pad_pressure[pad] = 0;
        mk3->pad_prev_strike[pad] = mk3->pad_last_strike[pad];
        mk3->pad_last_strike[pad] = strike;
        mk3->pad_strike_jiffies[pad] = jiffies;
        mk3->pressed[idx / 8] |= (uint8_t)(1u << (idx % 8));
        if (mk3_midi_enabled(mk3, idx)) {
            mk3_seq_emit(mk3, SNDRV_SEQ_EVENT_NOTEON, channel, note,
                         vel == 0 ? 1 : vel);
            mk3_seq_emit_pressure(mk3);
        }
        mk3_input_pad(mk3, pad, 1);
        spin_unlock_irqrestore(&mk3->state_lock, flags);
        mk3_leds_schedule(mk3);
        return;
    }
    if (b2 >= 0x40 && b2 <= 0x4f && mk3->pad_down[pad]) {
        mk3->pad_pressure[pad] = (uint8_t)(b2 & 0x0f);
        if (mk3_midi_enabled(mk3, idx))
            mk3_seq_emit_pressure(mk3);
    }
    spin_unlock_irqrestore(&mk3->state_lock, flags);
}

/* pad report 0x02 (64 bytes): report ID at [0], then three-byte pad event
 * slots (pad index, state byte, value) at offsets 1, 4, 7, ... Events for
 * pads struck in the same scan arrive packed into one report; unused slots
 * are all-zero and can appear anywhere, so skip them, not stop. Real
 * events always carry a nonzero byte (state or value), so an all-zero slot
 * is never a valid event. */
static void mk3_handle_pad(struct mk3_device *mk3, const uint8_t *r, int size)
{
    int off;

    for (off = 1; off + 2 < size; off += 3) {
        if (r[off] == 0 && r[off + 1] == 0 && r[off + 2] == 0)
            continue;
        mk3_handle_pad_slot(mk3, r[off], r[off + 1], r[off + 2]);
    }
}

/* control-surface report 0x01: buttons (10 bytes), 4D-encoder nibble,
 * 8 knobs (u16), strip position (u16 x2). */
static void mk3_handle_r1(struct mk3_device *mk3, const uint8_t *r)
{
    uint8_t buttons[MK3_BUTTON_COUNT / 8];
    unsigned long flags;
    int byte, bit, b, i;

    for (byte = 0; byte < MK3_BUTTON_COUNT / 8; byte++)
        buttons[byte] = r[MK3_R1_BUTTONS + byte];

    mk3_mark_input(mk3);
    spin_lock_irqsave(&mk3->state_lock, flags);
    if (!mk3->have_prev) {
        /* first report mid-session: treat all buttons as untouched so only
         * real transitions emit */
        memcpy(mk3->prev_buttons, buttons, sizeof buttons);
        memset(buttons, 0, sizeof buttons);
        mk3->have_prev = true;
    }

    for (byte = 0; byte < MK3_BUTTON_COUNT / 8; byte++) {
        uint8_t changed = buttons[byte] ^ mk3->prev_buttons[byte];
        if (!changed)
            continue;
        for (bit = 0; bit < 8; bit++) {
            int ctrl;
            b = byte * 8 + bit;
            if (!(changed & (1 << bit)))
                continue;
            if (b >= 72)
                continue;   /* knob touch-sense bits: not mapped */
            ctrl = -1;
            for (i = 0; i < MK3_CONTROL_COUNT; i++)
                if (mk3_controls[i].bit == b) {
                    ctrl = i;
                    break;
                }
            if (ctrl < 0)
                continue;
            if (buttons[byte] & (1 << bit))
                mk3->pressed[ctrl / 8] |= (uint8_t)(1u << (ctrl % 8));
            else
                mk3->pressed[ctrl / 8] &= (uint8_t)~(1u << (ctrl % 8));
            if (mk3_midi_enabled(mk3, ctrl))
                mk3_seq_emit(mk3, SNDRV_SEQ_EVENT_CONTROLLER,
                             (uint8_t)mk3_cfg_channel(&mk3->cfg, ctrl),
                             (uint8_t)mk3_cfg_note_or_cc(&mk3->cfg, ctrl),
                             buttons[byte] & (1 << bit) ? 127 : 0);
            mk3_input_button(mk3, ctrl, buttons[byte] & (1 << bit) ? 1 : 0);
        }
    }
    memcpy(mk3->prev_buttons, buttons, sizeof buttons);

    /* knobs: absolute 0..999 -> CC */
    for (i = 0; i < MK3_KNOB_COUNT; i++) {
        uint16_t v = (uint16_t)(r[MK3_R1_ENCODERS + 2 * i] |
                                (r[MK3_R1_ENCODERS + 2 * i + 1] << 8));
        int idx;
        if (!mk3->knob_seen[i]) {
            mk3->knob_seen[i] = true;
            mk3->knobs[i] = v;
            continue;
        }
        if (v == mk3->knobs[i])
            continue;
        mk3->knobs[i] = v;
        idx = mk3_control_index_of(MK3_K_KNOB, (uint8_t)i);
        if (idx >= 0 && mk3_midi_enabled(mk3, idx)) {
            mk3_seq_emit(mk3, SNDRV_SEQ_EVENT_CONTROLLER,
                         (uint8_t)mk3_cfg_channel(&mk3->cfg, idx),
                         (uint8_t)mk3_cfg_note_or_cc(&mk3->cfg, idx),
                         (uint8_t)((v * 127) / MK3_KNOB_MAX));
        }
        if (idx >= 0)
            mk3_input_axis(mk3, mk3_controls[idx].evdev, v);
    }

    /* touch strip: pos1024 != 0 means touched */
    {
        uint16_t pos16 = (uint16_t)(r[MK3_R1_STRIP] | (r[MK3_R1_STRIP + 1] << 8));
        uint16_t pos1024 = (uint16_t)(r[MK3_R1_STRIP + 2] | (r[MK3_R1_STRIP + 3] << 8));
        bool touched = pos1024 != 0;
        int idx = mk3_control_index("TOUCH_STRIP");

        if (touched) {
            mk3->strip_touched = true;
            mk3->strip_pos = pos1024;
            if (idx >= 0 && mk3_midi_enabled(mk3, idx))
                mk3_seq_emit(mk3, SNDRV_SEQ_EVENT_CONTROLLER,
                             (uint8_t)mk3_cfg_channel(&mk3->cfg, idx),
                             (uint8_t)mk3_cfg_note_or_cc(&mk3->cfg, idx),
                             (uint8_t)((pos1024 * 127) / 1024));
            if (idx >= 0)
                mk3_input_axis(mk3, mk3_controls[idx].evdev,
                               (pos1024 * 127) / 1024);
            mk3_leds_schedule(mk3);
        } else if (mk3->strip_touched) {
            mk3->strip_touched = false;
        }
        (void)pos16;
    }

    /* 4D-encoder rotation: 4-bit nibble counter */
    {
        uint8_t n = r[MK3_R1_NIBBLE] & 0x0F;
        if (!mk3->nibble_seen) {
            mk3->nibble_seen = true;
            mk3->nibble_last = n;
        } else if (n != mk3->nibble_last) {
            /* signed 4-bit ring: shortest path between nibble values */
            int delta = (int8_t)(uint8_t)(n - mk3->nibble_last);
            int idx = mk3_control_index("NAV_ENCODER");
            mk3->nibble_last = n;
            if (idx >= 0 && mk3_midi_enabled(mk3, idx)) {
                int ticks = delta < 0 ? -delta : delta;
                for (i = 0; i < ticks; i++)
                    mk3_seq_emit(mk3, SNDRV_SEQ_EVENT_CONTROLLER,
                                 (uint8_t)mk3_cfg_channel(&mk3->cfg, idx),
                                 (uint8_t)mk3_cfg_note_or_cc(&mk3->cfg, idx),
                                 delta > 0 ? 1 : 127);
            }
            mk3_input_wheel(mk3, delta);
        }
    }
    spin_unlock_irqrestore(&mk3->state_lock, flags);
    mk3_leds_schedule(mk3);
}

int mk3_raw_event(struct hid_device *hdev, struct hid_report *report,
                  u8 *data, int size)
{
    struct mk3_device *mk3 = hid_get_drvdata(hdev);

    if (!mk3)
        return 0;
    if (size < 1)
        return 0;
    if (data[0] == 0x01 && size >= MK3_R1_SIZE)
        mk3_handle_r1(mk3, data);
    else if (data[0] == 0x02 && size >= 4)
        mk3_handle_pad(mk3, data, size);
    return 0;
}

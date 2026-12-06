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
#include <linux/timer.h>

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

/* The device retransmits a strike byte-identically (same velocity, same
 * raw sample) for up to seconds after the hit -- pad 11 of the 2026-12-06
 * capture re-emitted one strike in every report for 3.2s. A genuine
 * re-press always differs in the raw sample. Strikes matching the last
 * seen bytes within this sliding window are retransmissions: the window
 * slides on every match, so it stays open while a stream runs and closes
 * this long after it stops. */
#define MK3_STRIKE_RETX_MS 400

/* A release that arrives within this long of the accepted strike is not
 * processed immediately: a stale release of the previous press can land
 * right after a fast re-press. Instead of dropping it (which permanently
 * lost the only release of taps shorter than the window -- the stuck-pad
 * bug), it is held pending and resolved by the pressure stream or the
 * flush timer below. */
#define MK3_RELEASE_GUARD_MS 30
/* Flush deadline extension granted per pressure sample seen while a
 * release is pending; a held pad streams pressure every ~25ms, so two
 * samples distinguish "held" from the single stale sample a tap can emit
 * after its release. */
#define MK3_RELEASE_FLUSH_MS 30

/* A slot's value is 12-bit: the low nibble of b2 is the high 4 bits,
 * b3 the low 8 (verified against live captures and consistent with
 * r00tman's Mikro MK3 decoding and autotel's MK3 driver). */
static inline uint16_t mk3_slot_value(uint8_t b2, uint8_t b3)
{
    return (uint16_t)(((b2 & 0x0f) << 8) | b3);
}

/* process a pad release (state_lock held) */
static void mk3_pad_release(struct mk3_device *mk3, int pad)
{
    int idx = mk3_control_index_of(MK3_K_PAD, (uint8_t)pad);
    uint8_t channel, note;

    if (idx < 0)
        return;
    mk3->pad_down[pad] = false;
    mk3->pad_pressure[pad] = 0;
    mk3->pad_release_pending[pad] = false;
    mk3->pressed[idx / 8] &= (uint8_t)~(1u << (idx % 8));
    channel = (uint8_t)mk3_cfg_channel(&mk3->cfg, idx);
    note = (uint8_t)mk3_cfg_note_or_cc(&mk3->cfg, idx);
    if (mk3_midi_enabled(mk3, idx)) {
        mk3_seq_emit(mk3, SNDRV_SEQ_EVENT_NOTEOFF, channel, note, 64);
        mk3_seq_emit_pressure(mk3);
    }
    mk3_input_pad(mk3, pad, 0);
}

/* flush releases whose pending deadline passed while no pressure arrived:
 * the tap genuinely ended inside the guard window */
static void mk3_release_timer_fn(struct timer_list *t)
{
    struct mk3_device *mk3 = timer_container_of(mk3, t, release_timer);
    unsigned long flags, next = 0;
    bool flushed = false;
    int pad;

    spin_lock_irqsave(&mk3->state_lock, flags);
    for (pad = 0; pad < MK3_PAD_COUNT; pad++) {
        if (!mk3->pad_release_pending[pad])
            continue;
        if (time_before(jiffies, mk3->pad_release_due_jiffies[pad])) {
            if (next == 0 ||
                time_before(mk3->pad_release_due_jiffies[pad], next))
                next = mk3->pad_release_due_jiffies[pad];
            continue;
        }
        mk3_pad_release(mk3, pad);
        flushed = true;
    }
    spin_unlock_irqrestore(&mk3->state_lock, flags);
    if (next)
        mod_timer(&mk3->release_timer, next);
    if (flushed)
        mk3_leds_schedule(mk3);
}

void mk3_release_timer_init(struct mk3_device *mk3)
{
    timer_setup(&mk3->release_timer, mk3_release_timer_fn, 0);
}

/* One three-byte pad event slot: pad index, state byte, value. The high
 * nibble of b2 is the event class, the low nibble plus b3 a 12-bit value
 * (mk3_slot_value). Classes (verified on live captures; matches autotel's
 * MK3 and r00tman's Mikro MK3 decoding):
 *   0x00/0x10: finger down / strike (value = 12-bit velocity)
 *   0x40: aftertouch (value = 12-bit pressure); value 0 trails the
 *          release retransmitted and is treated as a release here
 *   0x20/0x30: finger lifted / note off -- always value 0, never
 *          retransmitted; ends the note
 * Taps shorter than one scan can end with a 0x20/0x30 event alone. */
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
        unsigned long due = mk3->pad_strike_jiffies[pad] +
                            msecs_to_jiffies(MK3_RELEASE_GUARD_MS);

        if (mk3->pad_down[pad] && time_before(jiffies, due)) {
            /* inside the guard window: hold the release pending; the
             * pressure stream cancels it, the timer flushes it */
            if (!mk3->pad_release_pending[pad]) {
                mk3->pad_release_pending[pad] = true;
                mk3->pad_release_pressure_count[pad] = 0;
            }
            if (time_after(due, mk3->pad_release_due_jiffies[pad]))
                mk3->pad_release_due_jiffies[pad] = due;
            mod_timer(&mk3->release_timer,
                      mk3->pad_release_due_jiffies[pad]);
            spin_unlock_irqrestore(&mk3->state_lock, flags);
            return;
        }
        if (mk3->pad_down[pad]) {
            mk3_pad_release(mk3, pad);
            spin_unlock_irqrestore(&mk3->state_lock, flags);
            mk3_leds_schedule(mk3);
            return;
        }
        spin_unlock_irqrestore(&mk3->state_lock, flags);
        return;
    }
    if (b2 <= 0x1f) {
        uint8_t channel, note, vel;
        int e;

        /* deep byte memory: a held pad's accepted strike and ignored
         * re-presses can all have retransmission streams running when
         * the pad releases; every one must keep matching. A genuine
         * re-press differs in the raw sample. */
        for (e = 0; e < MK3_STRIKE_MEM; e++) {
            if (b2 == mk3->pad_strike_b2[pad][e] &&
                b3 == mk3->pad_strike_b3[pad][e] &&
                time_before(jiffies, mk3->pad_strike_seen_jiffies[pad][e] +
                            msecs_to_jiffies(MK3_STRIKE_RETX_MS))) {
                mk3->pad_strike_seen_jiffies[pad][e] = jiffies;
                spin_unlock_irqrestore(&mk3->state_lock, flags);
                return;
            }
        }
        e = mk3->pad_strike_next[pad];
        mk3->pad_strike_next[pad] = (uint8_t)((e + 1) % MK3_STRIKE_MEM);
        mk3->pad_strike_b2[pad][e] = b2;
        mk3->pad_strike_b3[pad][e] = b3;
        mk3->pad_strike_seen_jiffies[pad][e] = jiffies;
        if (mk3->pad_down[pad] && !mk3->pad_release_pending[pad]) {
            /* differing strike while held with no pending release: the
             * pad is still sounding from its accepted strike; replayed
             * bytes cannot be told from a re-press that beat its release */
            spin_unlock_irqrestore(&mk3->state_lock, flags);
            return;
        }
        if (mk3->pad_release_pending[pad]) {
            /* a genuinely new press while a release is pending: the
             * pending release was real (flush it) and this press sounds */
            mk3_pad_release(mk3, pad);
        }
        {
            uint16_t val = mk3_slot_value(b2, b3);

            if (val < mk3->strike_threshold) {
                /* below the crosstalk threshold: keep the bytes in the
                 * retransmission memory (its repeats must still filter)
                 * but do not sound the pad */
                spin_unlock_irqrestore(&mk3->state_lock, flags);
                return;
            }
            channel = (uint8_t)mk3_cfg_channel(&mk3->cfg, idx);
            note = (uint8_t)mk3_cfg_note_or_cc(&mk3->cfg, idx);
            vel = mk3->vel_lut[val];
        }
        mk3->pad_down[pad] = true;
        mk3->pad_pressure[pad] = 0;
        mk3->pad_release_pending[pad] = false;
        mk3->pad_release_pressure_count[pad] = 0;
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
        uint16_t val = mk3_slot_value(b2, b3);

        if (mk3->pad_release_pending[pad]) {
            if (val != mk3->pad_last_press_val[pad]) {
                /* live sample (value moved): the pad is still touched;
                 * slide the flush deadline, and after enough live
                 * samples the pending release is stale -- the pad is
                 * held and its real release will come later */
                unsigned long ext = jiffies +
                                    msecs_to_jiffies(MK3_RELEASE_FLUSH_MS);
                if (time_after(ext, mk3->pad_release_due_jiffies[pad])) {
                    mk3->pad_release_due_jiffies[pad] = ext;
                    mod_timer(&mk3->release_timer, ext);
                }
                if (++mk3->pad_release_pressure_count[pad] >= 3)
                    mk3->pad_release_pending[pad] = false;
            }
            /* byte-identical sample: a firmware retransmission (the
             * stuck-slot state streams one sample forever); it is not
             * evidence the pad is held */
        }
        mk3->pad_last_press_val[pad] = val;
        mk3->pad_pressure[pad] = val;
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

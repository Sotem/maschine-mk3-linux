/* mk3.h - module-private state and interfaces of the mk3 kernel driver. */
#ifndef MK3_MODULE_H
#define MK3_MODULE_H

#include <linux/miscdevice.h>
#include <linux/mutex.h>
#include <linux/spinlock.h>
#include <linux/workqueue.h>
#include <linux/input.h>
#include <linux/hid.h>
#include <linux/usb.h>
#include <sound/core.h>
#include <sound/rawmidi.h>
#include <sound/seq_kernel.h>

#include "mk3_core.h"
#include "mk3_cfg.h"
#include "led_render.h"
#include "curve.h"

/* HID LED reports: 1 report-id byte + data */
#define MK3_R80_WIRE (1 + 62)
#define MK3_R81_WIRE (1 + 41)
#define MK3_LED_WIRE (MK3_R80_WIRE + MK3_R81_WIRE)

struct mk3_device;

/* mk3_drv.c */
void mk3_leds_schedule(struct mk3_device *mk3);
void mk3_note_input(struct mk3_device *mk3, int on, uint8_t note);
void mk3_touch_update(struct mk3_device *mk3, int pos);
void mk3_config_apply(struct mk3_device *mk3, const struct mk3_cfg_blob *blob);
int mk3_device_start(struct mk3_device *mk3);
void mk3_device_stop(struct mk3_device *mk3);
struct mk3_device *mk3_alloc(struct hid_device *hdev);

/* mk3_hid.c */
int mk3_hid_init(void);
void mk3_hid_exit(void);
int mk3_raw_event(struct hid_device *hdev, struct hid_report *report,
                  u8 *data, int size);
void mk3_release_timer_init(struct mk3_device *mk3);

/* mk3_midi.c (seq kernel client) */
int mk3_seq_init(struct mk3_device *mk3);
void mk3_seq_exit(struct mk3_device *mk3);
/* emit a prepared event on one of the driver's ports (safe from atomic) */
void mk3_seq_send(struct mk3_device *mk3, int port, struct snd_seq_event *ev);
/* emit on the Out port (surface events); safe from atomic context */
void mk3_seq_emit(struct mk3_device *mk3, uint8_t type, uint8_t channel,
                   uint8_t a, uint8_t b);
/* emit raw USB-MIDI-cable data on EXT In / Ctrl In (device -> host) */
void mk3_seq_emit_cable(struct mk3_device *mk3, int ctrl_cable,
                        const uint8_t *bytes, int len);
/* port event handler type (snd_seq_port_callback.event_input) */
typedef int (*mk3_port_event_fn)(struct snd_seq_event *ev, int direct,
                                 void *private_data, int atomic, int hop);
/* host MIDI on EXT Out / Ctrl Out -> forward on the cable */
int mk3_cable_out_event(struct snd_seq_event *ev, int direct,
                        void *private_data, int atomic, int hop);
/* per-port cable context (private_data of the EXT/Ctrl Out ports) */
struct mk3_cable_ctx;
struct mk3_cable_ctx *mk3_cable_ctx_new(struct mk3_device *mk3, int cable);

/* mk3_usb.c (interface 3: EXT/Ctrl USB-MIDI cables) */
int mk3_usb_init(void);
void mk3_usb_exit(void);
void mk3_usb_set_device(struct mk3_device *mk3);
/* send raw MIDI bytes on a cable (host -> device); returns 0 or -errno */
int mk3_usb_send_cable(struct mk3_device *mk3, uint8_t cable,
                       const uint8_t *bytes, int len);

/* mk3_input.c */
int mk3_input_init(struct mk3_device *mk3);
void mk3_input_exit(struct mk3_device *mk3);
void mk3_input_button(struct mk3_device *mk3, int ctrl_index, int down);
void mk3_input_pad(struct mk3_device *mk3, int pad, int down);
void mk3_input_axis(struct mk3_device *mk3, uint16_t axis, int value);
void mk3_input_wheel(struct mk3_device *mk3, int delta);

/* mk3_sysfs.c */
int mk3_sysfs_init(struct mk3_device *mk3);
void mk3_sysfs_exit(struct mk3_device *mk3);

/* one MK3 (the control surface owns the state; the usb interface shares it) */
struct mk3_device {
    struct hid_device *hid;

    /* config + derived lookup tables. state_lock guards the config blob,
     * the LUTs, and all decoded input state; it is taken by the HID
     * raw_event IRQ path, the sysfs config push, and the sequencer's LED
     * feedback input. */
    spinlock_t state_lock;
    struct mk3_cfg_blob cfg;
    /* pad event values are 12-bit: (b2 & 0x0f) << 8 | b3 (see mk3_hid.c) */
#define MK3_PAD_VALUE_MAX 4095
    uint8_t vel_lut[MK3_PAD_VALUE_MAX + 1];   /* strike value -> MIDI 0..127 */
    uint8_t press_lut[MK3_PAD_VALUE_MAX + 1];  /* pressure value -> MIDI 0..127 */
    uint8_t pressed[(MK3_CONTROL_COUNT + 7) / 8];
    bool pad_down[MK3_PAD_COUNT];
    uint16_t pad_pressure[MK3_PAD_COUNT];
    /* strikes below this 12-bit value are dropped (crosstalk from
     * neighbouring pads); 0 disables the filter */
    uint16_t strike_threshold;
    unsigned long pad_strike_jiffies[MK3_PAD_COUNT];
    /* deferred release: releases inside the strike guard are held pending
     * instead of dropped. Live pressure samples (varying raw value) slide
     * the flush deadline and cancel the pending once the pad is clearly
     * still touched; byte-identical samples are firmware retransmissions
     * (including the stuck-slot state that streams one sample forever)
     * and do not keep a pending release alive. */
    struct timer_list release_timer;
    bool pad_release_pending[MK3_PAD_COUNT];
    unsigned long pad_release_due_jiffies[MK3_PAD_COUNT];
    uint8_t pad_release_pressure_count[MK3_PAD_COUNT];
    uint16_t pad_last_press_val[MK3_PAD_COUNT];
    /* strike byte memory: the device retransmits strikes byte-identically
     * (velocity + raw sample); genuine re-presses differ. Deep enough
     * that no realistic roll can evict a strike whose retransmission
     * stream is still running. */
#define MK3_STRIKE_MEM 32
    uint8_t pad_strike_b2[MK3_PAD_COUNT][MK3_STRIKE_MEM];
    uint8_t pad_strike_b3[MK3_PAD_COUNT][MK3_STRIKE_MEM];
    unsigned long pad_strike_seen_jiffies[MK3_PAD_COUNT][MK3_STRIKE_MEM];
    uint8_t pad_strike_next[MK3_PAD_COUNT];
    uint8_t prev_buttons[MK3_BUTTON_COUNT / 8];
    bool have_prev;
    uint16_t knobs[MK3_KNOB_COUNT];
    bool knob_seen[MK3_KNOB_COUNT];
    bool strip_touched;
    int strip_pos;
    uint8_t nibble_last;
    bool nibble_seen;

    unsigned long last_input_jiffies;

    /* LED output: rendered from cfg + state unless an override is active;
     * hid_hw_output sleeps, so all LED writes run on the render work */
    struct work_struct render_work;
    bool override;            /* GUI screensaver holds the LEDs */
    uint8_t frame[62 + 41];   /* override frame (r80||r81) */
    /* wire report buffers: heap (device-lifetime) storage, not stack --
     * usbhid DMA-maps them for SET_REPORT */
    uint8_t led_r80[1 + 62];
    uint8_t led_r81[1 + 41];

    /* MIDI / input subsystems */
    struct snd_card *seq_card;  /* card so DAWs enumerate the ports */
    struct snd_rawmidi *rawmidi; /* rawmidi node so DAWs list a MIDI device */
    int seq_client;
    int port_out, port_in;          /* surface */
    int port_ext_in, port_ext_out;  /* cable 0: DIN jacks */
    int port_ctrl_in, port_ctrl_out;/* cable 1: device MIDI mode */
    struct input_dev *input;
    struct miscdevice misc;
    bool misc_added;
};

/* emit a MIDI event on the surface Out port unless the control's MIDI
 * routing is disabled; index = control index */
static inline bool mk3_midi_enabled(struct mk3_device *mk3, int index)
{
    return (mk3->cfg.controls[index].flags & MK3_ROUTE_MIDI) != 0;
}

/* mk3_midi.c: channel pressure from the currently held pads */
void mk3_seq_emit_pressure(struct mk3_device *mk3);

#endif /* MK3_MODULE_H */

// mk3_drv.c - mk3 kernel driver core: lifecycle, LED rendering, config apply.
//
// One module instance drives one Maschine MK3: the HID driver owns the
// control surface (USB interface 4) and the state; the USB driver handles
// interface 3 (EXT/Ctrl MIDI cables) against the same state.
#include <linux/module.h>
#include <linux/slab.h>
#include <linux/jiffies.h>
#ifdef CONFIG_X86
#include <asm/fpu/api.h>
#endif

#include "mk3.h"

/* ---------------- LED rendering ----------------
 * hid_hw_output sleeps (usb interrupt message), so all LED writes happen on
 * a work item. The work re-renders from the current config + pressed state
 * unless a screensaver override is active, then writes reports 0x80/0x81. */
static void mk3_render_leds(struct mk3_device *mk3)
{
    struct mk3_led_state core;
    uint8_t *r80 = mk3->led_r80;
    uint8_t *r81 = mk3->led_r81;
    int strip_pos;
    uint8_t pressed[(MK3_CONTROL_COUNT + 7) / 8];
    struct mk3_cfg_blob *cfg;
    unsigned long flags;
    bool override;

    spin_lock_irqsave(&mk3->state_lock, flags);
    override = mk3->override;
    if (override) {
        memcpy(r80 + 1, mk3->frame, 62);
        memcpy(r81 + 1, mk3->frame + 62, 41);
        spin_unlock_irqrestore(&mk3->state_lock, flags);
    } else {
        cfg = kmalloc(sizeof *cfg, GFP_ATOMIC);
        if (!cfg) {
            spin_unlock_irqrestore(&mk3->state_lock, flags);
            return;
        }
        memcpy(cfg, &mk3->cfg, sizeof *cfg);
        memcpy(pressed, mk3->pressed, sizeof pressed);
        strip_pos = mk3->strip_touched ? mk3->strip_pos : -1;
        spin_unlock_irqrestore(&mk3->state_lock, flags);
        mk3_resolve_leds(cfg, pressed, 1, strip_pos, &core);
        kfree(cfg);
        memcpy(r80 + 1, core.r80, sizeof core.r80);
        memcpy(r81 + 1, core.r81, sizeof core.r81);
    }
    r80[0] = 0x80;
    r81[0] = 0x81;
    if (mk3->hid) {
        int ret = hid_hw_output_report(mk3->hid, r80, sizeof mk3->led_r80);
        if (ret < 0)
            pr_err_ratelimited("mk3: led r80 write failed: %d\n", ret);
        ret = hid_hw_output_report(mk3->hid, r81, sizeof mk3->led_r81);
        if (ret < 0)
            pr_err_ratelimited("mk3: led r81 write failed: %d\n", ret);
    }
}

static void mk3_render_work(struct work_struct *work)
{
    struct mk3_device *mk3 = container_of(work, struct mk3_device, render_work);
    mk3_render_leds(mk3);
}

void mk3_leds_schedule(struct mk3_device *mk3)
{
    schedule_work(&mk3->render_work);
}

/* ---------------- host MIDI LED feedback ---------------- */

/* note on/off against a pad's configured note lights/releases that pad,
 * exactly as mk3-gui's ALSA In port did. Runs from the sequencer's port
 * event_input callback (process context). */
void mk3_note_input(struct mk3_device *mk3, int on, uint8_t note)
{
    unsigned long flags;
    int i;

    spin_lock_irqsave(&mk3->state_lock, flags);
    for (i = 0; i < MK3_CONTROL_COUNT; i++) {
        if (mk3_controls[i].kind == MK3_K_PAD &&
            mk3_cfg_note_or_cc(&mk3->cfg, i) == note) {
            if (on)
                mk3->pressed[i / 8] |= (uint8_t)(1u << (i % 8));
            else
                mk3->pressed[i / 8] &= (uint8_t)~(1u << (i % 8));
        }
    }
    spin_unlock_irqrestore(&mk3->state_lock, flags);
    mk3_leds_schedule(mk3);
}

void mk3_touch_update(struct mk3_device *mk3, int pos)
{
    unsigned long flags;

    spin_lock_irqsave(&mk3->state_lock, flags);
    if (pos >= 0) {
        mk3->strip_touched = true;
        mk3->strip_pos = pos;
    } else {
        mk3->strip_touched = false;
    }
    spin_unlock_irqrestore(&mk3->state_lock, flags);
}

/* ---------------- config apply ----------------
 * sysfs config push (process context): the LUT math needs the FPU, so the
 * curves are computed first and the blob + LUTs swap atomically under the
 * state lock. */
void mk3_config_apply(struct mk3_device *mk3, const struct mk3_cfg_blob *blob)
{
    uint8_t *vel, *press;
    unsigned long flags;
    int v;

    /* 4096-entry LUTs are too large for the kernel stack */
    vel = kmalloc(2 * (MK3_PAD_VALUE_MAX + 1), GFP_KERNEL);
    if (!vel)
        return;
    press = vel + MK3_PAD_VALUE_MAX + 1;

#ifdef CONFIG_X86
    kernel_fpu_begin();
#endif
    {
        struct mk3_curve cv = { blob->globals.curve_p1x, blob->globals.curve_p1y,
                               blob->globals.curve_p2x, blob->globals.curve_p2y };
        for (v = 0; v <= MK3_PAD_VALUE_MAX; v++) {
            /* the curve is normalized (in/max), so the velocity and
             * pressure LUTs are the same mapping over the 12-bit range */
            vel[v] = mk3_apply_curve(v, MK3_PAD_VALUE_MAX, &cv);
            press[v] = vel[v];
        }
    }
#ifdef CONFIG_X86
    kernel_fpu_end();
#endif

    spin_lock_irqsave(&mk3->state_lock, flags);
    memcpy(&mk3->cfg, blob, sizeof *blob);
    memcpy(mk3->vel_lut, vel, MK3_PAD_VALUE_MAX + 1);
    memcpy(mk3->press_lut, press, MK3_PAD_VALUE_MAX + 1);
    spin_unlock_irqrestore(&mk3->state_lock, flags);
    kfree(vel);
    mk3_leds_schedule(mk3);
}

/* ---------------- lifecycle ---------------- */

struct mk3_device *mk3_alloc(struct hid_device *hdev)
{
    struct mk3_device *mk3;

    mk3 = devm_kzalloc(&hdev->dev, sizeof *mk3, GFP_KERNEL);
    if (!mk3)
        return NULL;
    mk3->hid = hdev;
    mk3->seq_client = -1;
    mk3->seq_card = NULL;
    mk3->rawmidi = NULL;
    spin_lock_init(&mk3->state_lock);
    INIT_WORK(&mk3->render_work, mk3_render_work);
    mk3_release_timer_init(mk3);
    mk3->last_input_jiffies = jiffies;
    mk3_cfg_defaults(&mk3->cfg);
    mk3_config_apply(mk3, &mk3->cfg);
    hid_set_drvdata(hdev, mk3);
    return mk3;
}

static void mk3_free(struct mk3_device *mk3)
{
    cancel_work_sync(&mk3->render_work);
}

int mk3_device_start(struct mk3_device *mk3)
{
    int ret;

    ret = mk3_input_init(mk3);
    if (ret)
        return ret;
    ret = mk3_seq_init(mk3);
    if (ret)
        goto err_seq;
    ret = mk3_sysfs_init(mk3);
    if (ret)
        goto err_sysfs;
    return 0;

err_sysfs:
    mk3_seq_exit(mk3);
err_seq:
    mk3_input_exit(mk3);
    return ret;
}

void mk3_device_stop(struct mk3_device *mk3)
{
    /* the flush timer emits on the seq client; stop it before the
     * sequencer is torn down */
    timer_delete_sync(&mk3->release_timer);
    mk3_sysfs_exit(mk3);
    mk3_seq_exit(mk3);
    mk3_input_exit(mk3);
    mk3_free(mk3);
}

static int __init mk3_init(void)
{
    int ret;

    ret = mk3_usb_init();
    if (ret)
        return ret;
    ret = mk3_hid_init();
    if (ret) {
        mk3_usb_exit();
        return ret;
    }
    return 0;
}

static void __exit mk3_exit(void)
{
    mk3_hid_exit();
    mk3_usb_exit();
}

module_init(mk3_init);
module_exit(mk3_exit);

MODULE_LICENSE("Dual MIT/GPL");
MODULE_AUTHOR("sotem");
MODULE_DESCRIPTION("Native Instruments Maschine MK3 kernel driver: HID control surface -> kernel ALSA sequencer, EXT/Ctrl USB-MIDI, config-driven LEDs");
MODULE_VERSION("0.1.0");

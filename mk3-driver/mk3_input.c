// mk3_input.c - evdev exposure: buttons as stable key codes (usable as
// desktop shortcuts via hwdb), pads as key events, knobs and the touch
// strip as ABS axes, encoder rotation as REL_HWHEEL.
#include <linux/input.h>
#include <linux/module.h>

#include "mk3.h"

int mk3_input_init(struct mk3_device *mk3)
{
    struct input_dev *input;
    int ret;
    int i;

    input = input_allocate_device();
    if (!input)
        return -ENOMEM;

    input->name = "Maschine MK3 Control Surface";
    input->id.bustype = BUS_USB;
    input->id.vendor = MK3_VID;
    input->id.product = MK3_PID;
    input->dev.parent = &mk3->hid->dev;

    __set_bit(EV_KEY, input->evbit);
    __set_bit(EV_ABS, input->evbit);
    __set_bit(EV_REL, input->evbit);
    for (i = 0; i < MK3_CONTROL_COUNT; i++) {
        const struct mk3_control *c = &mk3_controls[i];
        if (c->kind == MK3_K_BUTTON || c->kind == MK3_K_ENCODER)
            __set_bit(c->evdev, input->keybit);
        else if (c->kind == MK3_K_PAD)
            __set_bit(c->evdev, input->keybit);
        else if (c->kind == MK3_K_KNOB || c->kind == MK3_K_STRIP)
            __set_bit(c->evdev, input->absbit);
    }
    __set_bit(MK3_EV_REL_HWHEEL, input->relbit);
    input_set_abs_params(input, MK3_EV_ABS_X, 0, MK3_KNOB_MAX, 0, 0);
    input_set_abs_params(input, MK3_EV_ABS_Y, 0, MK3_KNOB_MAX, 0, 0);
    input_set_abs_params(input, MK3_EV_ABS_Z, 0, MK3_KNOB_MAX, 0, 0);
    input_set_abs_params(input, MK3_EV_ABS_RX, 0, MK3_KNOB_MAX, 0, 0);
    input_set_abs_params(input, MK3_EV_ABS_RY, 0, MK3_KNOB_MAX, 0, 0);
    input_set_abs_params(input, MK3_EV_ABS_RZ, 0, MK3_KNOB_MAX, 0, 0);
    input_set_abs_params(input, MK3_EV_ABS_THROTTLE, 0, MK3_KNOB_MAX, 0, 0);
    input_set_abs_params(input, MK3_EV_ABS_RUDDER, 0, MK3_KNOB_MAX, 0, 0);
    input_set_abs_params(input, MK3_EV_ABS_WHEEL, 0, 127, 0, 0);

    ret = input_register_device(input);
    if (ret) {
        input_free_device(input);
        return ret;
    }
    mk3->input = input;
    return 0;
}

void mk3_input_exit(struct mk3_device *mk3)
{
    if (mk3->input) {
        input_unregister_device(mk3->input);
        mk3->input = NULL;
    }
}

/* Called with state_lock held (atomic context): input_report_* are
 * atomic-safe. */
void mk3_input_button(struct mk3_device *mk3, int ctrl_index, int down)
{
    if (mk3->input && ctrl_index >= 0 && ctrl_index < MK3_CONTROL_COUNT) {
        input_report_key(mk3->input, mk3_controls[ctrl_index].evdev, down);
        input_sync(mk3->input);
    }
}

void mk3_input_pad(struct mk3_device *mk3, int pad, int down)
{
    int idx = mk3_control_index_of(MK3_K_PAD, (uint8_t)pad);

    if (mk3->input && idx >= 0) {
        input_report_key(mk3->input, mk3_controls[idx].evdev, down);
        input_sync(mk3->input);
    }
}

void mk3_input_axis(struct mk3_device *mk3, uint16_t axis, int value)
{
    if (mk3->input) {
        input_report_abs(mk3->input, axis, value);
        input_sync(mk3->input);
    }
}

void mk3_input_wheel(struct mk3_device *mk3, int delta)
{
    if (mk3->input && delta) {
        input_report_rel(mk3->input, MK3_EV_REL_HWHEEL, delta);
        input_sync(mk3->input);
    }
}

// mk3_usb.c - USB driver for the MK3 MIDI streaming interface (interface 3,
// bulk IN 0x82 / OUT 0x02). Cable 0 = EXT (rear DIN jacks), cable 1 = Ctrl
// (control surface in device MIDI mode). Replaces the snd-usb-audio DIN
// port; wins the interface via the udev driver_override rule.
#include <linux/module.h>
#include <linux/usb.h>

#include "mk3.h"

static struct usb_device_id mk3_usb_ids[] = {
    { USB_DEVICE_INTERFACE_NUMBER(MK3_VID, MK3_PID, MK3_IF_MIDI) },
    { }
};
MODULE_DEVICE_TABLE(usb, mk3_usb_ids);

/* port callback private data: which mk3 and which cable a sink port feeds */
struct mk3_cable_ctx {
    struct mk3_device *mk3;
    int cable;          /* MK3_CABLE_EXT or MK3_CABLE_CTRL */
};

static struct mk3_device *g_usb_mk3;   /* set by the HID probe */
static struct usb_interface *g_usb_ifc;
static struct urb *g_in_urb;

void mk3_usb_set_device(struct mk3_device *mk3)
{
    g_usb_mk3 = mk3;
    /* start polling the bulk-in endpoint once both sides are up */
    if (mk3 && g_in_urb && g_usb_ifc) {
        g_in_urb->context = mk3;
        if (usb_submit_urb(g_in_urb, GFP_KERNEL))
            dev_err(&g_usb_ifc->dev, "mk3: bulk in submit failed\n");
    }
}

/* bulk IN: 4-byte USB-MIDI packets, demux by cable number + CIN */
static void mk3_bulk_in_complete(struct urb *urb)
{
    struct mk3_device *mk3 = urb->context;
    uint8_t *buf = urb->transfer_buffer;
    int i, ret;

    if (!urb->status && mk3) {
        for (i = 0; i + MK3_MIDI_PKTSZ <= urb->actual_length;
             i += MK3_MIDI_PKTSZ) {
            uint8_t cable = buf[i] >> 4;
            uint8_t cin = buf[i] & 0x0F;
            int n = mk3_cin_bytes(cin);
            if (cable > MK3_CABLE_CTRL || n == 0)
                continue;
            mk3_seq_emit_cable(mk3, cable == MK3_CABLE_CTRL,
                               buf + i + 1, n);
        }
    }
    if (urb->status == -ENOENT || urb->status == -ECONNRESET ||
        urb->status == -ESHUTDOWN)
        return;
    ret = usb_submit_urb(urb, GFP_ATOMIC);
    if (ret && ret != -ENODEV)
        dev_err(&urb->dev->dev, "mk3: bulk in resubmit failed: %d\n", ret);
}

static int mk3_usb_probe(struct usb_interface *ifc,
                         const struct usb_device_id *id)
{
    struct usb_device *udev = interface_to_usbdev(ifc);
    struct usb_endpoint_descriptor *bulk_in, *bulk_out;
    struct urb *urb;
    uint8_t *buf;
    int ret;

    ret = usb_find_common_endpoints(ifc->cur_altsetting, &bulk_in, &bulk_out,
                                    NULL, NULL);
    if (ret) {
        dev_err(&ifc->dev, "mk3: missing bulk endpoints: %d\n", ret);
        return ret;
    }
    urb = usb_alloc_urb(0, GFP_KERNEL);
    if (!urb)
        return -ENOMEM;
    buf = kmalloc(64, GFP_KERNEL);
    if (!buf) {
        usb_free_urb(urb);
        return -ENOMEM;
    }
    usb_fill_bulk_urb(urb, udev, usb_rcvbulkpipe(udev, MK3_EP_MIDI_IN),
                      buf, 64, mk3_bulk_in_complete, NULL);
    usb_set_intfdata(ifc, urb);
    g_usb_ifc = ifc;
    g_in_urb = urb;
    dev_info(&ifc->dev, "mk3: MIDI streaming interface claimed (EXT + Ctrl cables)\n");
    return 0;
}

static void mk3_usb_disconnect(struct usb_interface *ifc)
{
    struct urb *urb = usb_get_intfdata(ifc);
    void *buf;

    if (urb) {
        usb_poison_urb(urb);
        usb_kill_urb(urb);
        buf = urb->transfer_buffer;
        usb_free_urb(urb);
        kfree(buf);
    }
    usb_set_intfdata(ifc, NULL);
    g_usb_ifc = NULL;
    g_in_urb = NULL;
    g_usb_mk3 = NULL;
}

static struct usb_driver mk3_usb_driver = {
    .name = "mk3",
    .id_table = mk3_usb_ids,
    .probe = mk3_usb_probe,
    .disconnect = mk3_usb_disconnect,
};

int mk3_usb_init(void)
{
    return usb_register(&mk3_usb_driver);
}

void mk3_usb_exit(void)
{
    usb_deregister(&mk3_usb_driver);
}

static void mk3_bulk_out_complete(struct urb *urb)
{
    if (urb->transfer_buffer)
        kfree(urb->transfer_buffer);
    usb_free_urb(urb);
}

/* host -> device: pack MIDI bytes into USB-MIDI packets and bulk-out them.
 * Called from the sequencer's port event_input (process context). */
int mk3_usb_send_cable(struct mk3_device *mk3, uint8_t cable,
                       const uint8_t *bytes, int len)
{
    struct usb_device *udev;
    struct urb *urb;
    uint8_t *buf;
    static const uint8_t cin_for_status[16] = {
        [0x8] = 0x8, [0x9] = 0x9, [0xA] = 0xA, [0xB] = 0xB,
        [0xC] = 0xC, [0xD] = 0xD, [0xE] = 0xE,
        [0xF] = 0xF,
    };
    int i = 0, pkt = 0;

    if (!g_usb_ifc || cable > MK3_CABLE_CTRL)
        return -ENODEV;
    udev = interface_to_usbdev(g_usb_ifc);
    if (len <= 0 || len > 32)
        return -EINVAL;
    buf = kmalloc(4 * 8, GFP_KERNEL);
    if (!buf)
        return -ENOMEM;
    while (i < len && pkt < 8) {
        uint8_t status = bytes[i];
        uint8_t cin, nbytes;
        if (status & 0x80)
            cin = cin_for_status[(status >> 4) & 0xF];
        else
            cin = 0xF;   /* bare data byte: single-byte packet */
        nbytes = (uint8_t)mk3_cin_bytes(cin);
        if (nbytes == 0)
            nbytes = 1;
        buf[pkt * 4] = (uint8_t)((cable << 4) | cin);
        buf[pkt * 4 + 1] = status;
        buf[pkt * 4 + 2] = (uint8_t)(i + 1 < len ? bytes[i + 1] : 0);
        buf[pkt * 4 + 3] = (uint8_t)(i + 2 < len ? bytes[i + 2] : 0);
        i += nbytes;
        pkt++;
    }
    urb = usb_alloc_urb(0, GFP_KERNEL);
    if (!urb) {
        kfree(buf);
        return -ENOMEM;
    }
    usb_fill_bulk_urb(urb, udev, usb_sndbulkpipe(udev, MK3_EP_MIDI_OUT),
                      buf, pkt * 4, mk3_bulk_out_complete, NULL);
    return usb_submit_urb(urb, GFP_KERNEL);
}

/* host MIDI on the EXT Out / Ctrl Out ports -> USB cable */
int mk3_cable_out_event(struct snd_seq_event *ev, int direct,
                        void *private_data, int atomic, int hop)
{
    struct mk3_cable_ctx *ctx = private_data;
    uint8_t bytes[3];
    int len = 0;
    int ret;

    if (!ctx || !ctx->mk3)
        return 0;
    switch (ev->type) {
    case SNDRV_SEQ_EVENT_NOTEON:
        bytes[0] = (uint8_t)(0x90 | (ev->data.note.channel & 0xF));
        bytes[1] = (uint8_t)ev->data.note.note;
        bytes[2] = (uint8_t)ev->data.note.velocity;
        len = 3;
        break;
    case SNDRV_SEQ_EVENT_NOTEOFF:
        bytes[0] = (uint8_t)(0x80 | (ev->data.note.channel & 0xF));
        bytes[1] = (uint8_t)ev->data.note.note;
        bytes[2] = 0;
        len = 3;
        break;
    case SNDRV_SEQ_EVENT_CONTROLLER:
        bytes[0] = (uint8_t)(0xB0 | (ev->data.control.channel & 0xF));
        bytes[1] = (uint8_t)ev->data.control.param;
        bytes[2] = (uint8_t)ev->data.control.value;
        len = 3;
        break;
    case SNDRV_SEQ_EVENT_CHANPRESS:
        bytes[0] = (uint8_t)(0xD0 | (ev->data.control.channel & 0xF));
        bytes[1] = (uint8_t)ev->data.control.value;
        len = 2;
        break;
    case SNDRV_SEQ_EVENT_PITCHBEND:
        bytes[0] = (uint8_t)(0xE0 | (ev->data.control.channel & 0xF));
        {
            int v = ev->data.control.value + 8192;
            bytes[1] = (uint8_t)(v & 0x7F);
            bytes[2] = (uint8_t)((v >> 7) & 0x7F);
        }
        len = 3;
        break;
    case SNDRV_SEQ_EVENT_PGMCHANGE:
        bytes[0] = (uint8_t)(0xC0 | (ev->data.control.channel & 0xF));
        bytes[1] = (uint8_t)ev->data.control.value;
        len = 2;
        break;
    default:
        return 0;
    }
    ret = mk3_usb_send_cable(ctx->mk3, (uint8_t)ctx->cable, bytes, len);
    if (!ret && ctx->cable == MK3_CABLE_CTRL) {
        /* echo host control MIDI on the Ctrl Out port so subscribers
         * (GUI IC socket) observe host -> device traffic */
        struct snd_seq_event echo;

        memset(&echo, 0, sizeof echo);
        echo.type = ev->type;
        echo.data = ev->data;
        mk3_seq_send(ctx->mk3, ctx->mk3->port_ctrl_out, &echo);
    }
    return ret;
}

/* allocate the per-port cable context used as port private data */
struct mk3_cable_ctx *mk3_cable_ctx_new(struct mk3_device *mk3, int cable)
{
    struct mk3_cable_ctx *ctx = kzalloc(sizeof *ctx, GFP_KERNEL);
    if (ctx) {
        ctx->mk3 = mk3;
        ctx->cable = cable;
    }
    return ctx;
}

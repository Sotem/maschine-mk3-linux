// mk3_midi.c - ALSA sequencer kernel client: six ports (surface Out/In,
// EXT In/Out, Ctrl In/Out). The client is kernel-created, so it shows as
// type=kernel and hardware-only DAWs enumerate it.
//
// Out carries decoded surface events (notes/CCs/channel pressure).
// In applies LED feedback: note on/off against a pad's configured note
// lights/releases that pad's LED.
#include <linux/module.h>
#include <sound/core.h>
#include <sound/rawmidi.h>
#include <sound/seq_kernel.h>
#include <sound/asequencer.h>

#include "mk3.h"

/* host MIDI arriving on the In port -> pad LED feedback */
static int mk3_port_in_event(struct snd_seq_event *ev, int direct,
                             void *private_data, int atomic, int hop)
{
    struct mk3_device *mk3 = private_data;

    if (!mk3)
        return 0;
    if (ev->type == SNDRV_SEQ_EVENT_NOTEON)
        mk3_note_input(mk3, 1, (uint8_t)ev->data.note.note);
    else if (ev->type == SNDRV_SEQ_EVENT_NOTEOFF)
        mk3_note_input(mk3, 0, (uint8_t)ev->data.note.note);
    return 0;
}

static int mk3_attach_port(struct mk3_device *mk3, int *port, const char *name,
                           unsigned int caps, unsigned int type,
                           mk3_port_event_fn handler, void *private_data)
{
    struct snd_seq_port_callback cb = { };
    struct snd_seq_port_callback *cbp = NULL;

    if (handler) {
        cb.owner = THIS_MODULE;
        cb.private_data = private_data;
        cb.event_input = handler;
        cbp = &cb;
    }
    *port = snd_seq_event_port_attach(mk3->seq_client, cbp, caps, type,
                                      0, 0, (char *)name);
    return *port < 0 ? *port : 0;
}

/* rawmidi ops: the node must have valid callbacks, a NULL ops pointer
 * oopses the kernel in open_substream */
static int mk3_rawmidi_open(struct snd_rawmidi_substream *ss)
{
    return 0;
}

static int mk3_rawmidi_close(struct snd_rawmidi_substream *ss)
{
    return 0;
}

/* host -> device MIDI (app writes): note on/off drives pad LED feedback */
static void mk3_rawmidi_out_trigger(struct snd_rawmidi_substream *ss, int up)
{
    struct mk3_device *mk3 = ss->rmidi->private_data;
    uint8_t buf[32];
    int n, i;

    if (!up || !mk3)
        return;
    while ((n = snd_rawmidi_transmit_peek(ss, buf, sizeof buf)) > 0) {
        for (i = 0; i < n; i++) {
            uint8_t st = buf[i];
            if ((st & 0xF0) == 0x90 && i + 2 < n) {
                if (buf[i + 2])
                    mk3_note_input(mk3, 1, buf[i + 1]);
                else
                    mk3_note_input(mk3, 0, buf[i + 1]);
                i += 2;
            } else if ((st & 0xF0) == 0x80 && i + 2 < n) {
                mk3_note_input(mk3, 0, buf[i + 1]);
                i += 2;
            }
        }
        snd_rawmidi_transmit_ack(ss, n);
    }
}

/* device -> host MIDI (app reads): fed by mk3_rawmidi_emit */
static void mk3_rawmidi_in_trigger(struct snd_rawmidi_substream *ss, int up)
{
}

static const struct snd_rawmidi_ops mk3_rawmidi_out_ops = {
    .open = mk3_rawmidi_open,
    .close = mk3_rawmidi_close,
    .trigger = mk3_rawmidi_out_trigger,
};

static const struct snd_rawmidi_ops mk3_rawmidi_in_ops = {
    .open = mk3_rawmidi_open,
    .close = mk3_rawmidi_close,
    .trigger = mk3_rawmidi_in_trigger,
};

/* the card outlives the HID device while a rawmidi reader (PipeWire,
 * DAWs) keeps the node open; the module reference taken in mk3_seq_init
 * is returned when the deferred free completes */
static void mk3_card_private_free(struct snd_card *card)
{
    module_put(THIS_MODULE);
}

int mk3_seq_init(struct mk3_device *mk3)
{
    unsigned int src_caps = SNDRV_SEQ_PORT_CAP_READ | SNDRV_SEQ_PORT_CAP_SUBS_READ;
    unsigned int sink_caps = SNDRV_SEQ_PORT_CAP_WRITE | SNDRV_SEQ_PORT_CAP_SUBS_WRITE;
    unsigned int type = SNDRV_SEQ_PORT_TYPE_MIDI_GENERIC |
                         SNDRV_SEQ_PORT_TYPE_HARDWARE |
                         SNDRV_SEQ_PORT_TYPE_APPLICATION;
    struct mk3_cable_ctx *ext_ctx, *ctrl_ctx;
    int ret;

    ext_ctx = mk3_cable_ctx_new(mk3, MK3_CABLE_EXT);
    ctrl_ctx = mk3_cable_ctx_new(mk3, MK3_CABLE_CTRL);
    if (!ext_ctx || !ctrl_ctx) {
        kfree(ext_ctx);
        kfree(ctrl_ctx);
        return -ENOMEM;
    }

    /* attach the client to its own sound card: DAWs (Bitwig) only
     * enumerate card-backed seq ports, cardless kernel clients are
     * invisible to them. Card id and names must not clash with the
     * snd-usb-audio card, which is also derived from the device name
     * ("Maschine MK3"); "MK3-Linux" is unique. */
    ret = snd_card_new(&mk3->hid->dev, -1, "mk3midi", THIS_MODULE, 0,
                       &mk3->seq_card);
    if (ret < 0) {
        kfree(ext_ctx);
        kfree(ctrl_ctx);
        return ret;
    }
    __module_get(THIS_MODULE);
    mk3->seq_card->private_data = mk3;
    mk3->seq_card->private_free = mk3_card_private_free;
    strcpy(mk3->seq_card->shortname, "MK3-Linux");
    strcpy(mk3->seq_card->longname,
           "MK3-Linux (Native Instruments Maschine MK3, mk3 driver)");

    /* rawmidi node (midiC<card>D0): DAWs enumerate MIDI via these device
     * nodes, a card with only seq ports stays invisible to them. The
     * surface Out events are mirrored into it by mk3_rawmidi_emit.
     * Must be created before the card registers. */
    ret = snd_rawmidi_new(mk3->seq_card, "Maschine MK3", 0, 1, 1,
                          &mk3->rawmidi);
    if (ret < 0) {
        snd_card_free(mk3->seq_card);
        mk3->seq_card = NULL;
        kfree(ext_ctx);
        kfree(ctrl_ctx);
        return ret;
    }
    mk3->rawmidi->info_flags |= SNDRV_RAWMIDI_INFO_OUTPUT |
                                 SNDRV_RAWMIDI_INFO_INPUT;
    mk3->rawmidi->private_data = mk3;
    /* DAWs display this name for the node; snd_rawmidi_new leaves it empty */
    snprintf(mk3->rawmidi->name, sizeof mk3->rawmidi->name,
             "%s MIDI %d", mk3->seq_card->shortname, 1);
    /* OUTPUT = host -> device (LED feedback), INPUT = device -> host */
    snd_rawmidi_set_ops(mk3->rawmidi, SNDRV_RAWMIDI_STREAM_OUTPUT,
                        &mk3_rawmidi_out_ops);
    snd_rawmidi_set_ops(mk3->rawmidi, SNDRV_RAWMIDI_STREAM_INPUT,
                        &mk3_rawmidi_in_ops);

    ret = snd_card_register(mk3->seq_card);
    if (ret < 0) {
        snd_card_free(mk3->seq_card);
        mk3->seq_card = NULL;
        kfree(ext_ctx);
        kfree(ctrl_ctx);
        return ret;
    }

    /* -1: dynamic client slot (fixed slots like 0 are taken by ALSA) */
    mk3->seq_client = snd_seq_create_kernel_client(mk3->seq_card, -1,
                                                   "MK3-Linux");
    if (mk3->seq_client < 0) {
        snd_card_free(mk3->seq_card);
        mk3->seq_card = NULL;
        kfree(ext_ctx);
        kfree(ctrl_ctx);
        return mk3->seq_client;
    }

    ret = mk3_attach_port(mk3, &mk3->port_out, "MK3 Out", src_caps, type, NULL, NULL);
    if (ret)
        goto err;
    ret = mk3_attach_port(mk3, &mk3->port_in, "MK3 In", sink_caps, type,
                          mk3_port_in_event, mk3);
    if (ret)
        goto err;
    ret = mk3_attach_port(mk3, &mk3->port_ext_in, "MK3 EXT In", src_caps, type, NULL, NULL);
    if (ret)
        goto err;
    ret = mk3_attach_port(mk3, &mk3->port_ext_out, "MK3 EXT Out", sink_caps, type,
                          mk3_cable_out_event, ext_ctx);
    if (ret)
        goto err;
    ret = mk3_attach_port(mk3, &mk3->port_ctrl_in, "MK3 Ctrl In", src_caps, type, NULL, NULL);
    if (ret)
        goto err;
    ret = mk3_attach_port(mk3, &mk3->port_ctrl_out, "MK3 Ctrl Out",
                          sink_caps | SNDRV_SEQ_PORT_CAP_READ |
                          SNDRV_SEQ_PORT_CAP_SUBS_READ, type,
                          mk3_cable_out_event, ctrl_ctx);
    if (ret)
        goto err;
    return 0;

err:
    kfree(ext_ctx);
    kfree(ctrl_ctx);
    snd_seq_delete_kernel_client(mk3->seq_client);
    mk3->seq_client = -1;
    snd_card_free(mk3->seq_card);
    mk3->seq_card = NULL;
    return ret;
}

void mk3_seq_exit(struct mk3_device *mk3)
{
    if (mk3->seq_client >= 0) {
        snd_seq_delete_kernel_client(mk3->seq_client);
        mk3->seq_client = -1;
    }
    if (mk3->seq_card) {
        /* non-blocking: snd_card_free would wait for rawmidi readers
         * (PipeWire) to close, deadlocking the HID disconnect path */
        snd_card_free_when_closed(mk3->seq_card);
        mk3->seq_card = NULL;
        mk3->rawmidi = NULL;
    }
}

/* emit a MIDI event on a source port; safe from atomic context.
 * The event is zeroed (fixed length, tick time, queue 0 = direct) and
 * addressed to all subscribers, matching the userspace snd_seq_ev_set_*
 * helpers. */
void mk3_seq_send(struct mk3_device *mk3, int port,
                  struct snd_seq_event *ev)
{
    int ret;

    if (mk3->seq_client < 0 || port < 0)
        return;
    ev->source.port = port;
    ev->dest.client = SNDRV_SEQ_ADDRESS_SUBSCRIBERS;
    /* direct dispatch to subscribers; queue 0 is not a valid queue */
    ev->queue = SNDRV_SEQ_QUEUE_DIRECT;
    /* dispatch instead of enqueue: the enqueue path takes the client's
     * ioctl mutex in the caller's context, which is the HID URB
     * completion (atomic) here */
    ret = snd_seq_kernel_client_dispatch(mk3->seq_client, ev, 1, 0);
    if (ret < 0)
        pr_err_ratelimited("mk3: seq dispatch failed: %d\n", ret);
}

static void mk3_rawmidi_emit(struct mk3_device *mk3, uint8_t type,
                             uint8_t channel, uint8_t a, uint8_t b);

/* emit a MIDI event on the surface Out port; safe from atomic context */
void mk3_seq_emit(struct mk3_device *mk3, uint8_t type, uint8_t channel,
                  uint8_t a, uint8_t b)
{
    struct snd_seq_event ev;

    memset(&ev, 0, sizeof ev);
    ev.type = type;
    switch (type) {
    case SNDRV_SEQ_EVENT_NOTEON:
    case SNDRV_SEQ_EVENT_NOTEOFF:
        ev.data.note.channel = channel;
        ev.data.note.note = a;
        ev.data.note.velocity = b;
        break;
    case SNDRV_SEQ_EVENT_CONTROLLER:
        ev.data.control.channel = channel;
        ev.data.control.param = a;
        ev.data.control.value = b;
        break;
    case SNDRV_SEQ_EVENT_CHANPRESS:
        ev.data.control.channel = channel;
        ev.data.control.value = a;
        break;
    case SNDRV_SEQ_EVENT_PITCHBEND:
        ev.data.control.channel = channel;
        ev.data.control.value = (int)a;
        break;
    case SNDRV_SEQ_EVENT_PGMCHANGE:
        ev.data.control.channel = channel;
        ev.data.control.value = a;
        break;
    default:
        return;
    }
    mk3_seq_send(mk3, mk3->port_out, &ev);
    mk3_rawmidi_emit(mk3, type, channel, a, b);
}

/* mirror a surface event into the rawmidi output stream so rawmidi
 * readers (DAWs) receive it; no-op when nobody has the node open */
static void mk3_rawmidi_emit(struct mk3_device *mk3, uint8_t type,
                             uint8_t channel, uint8_t a, uint8_t b)
{
    struct snd_rawmidi_substream *ss;
    uint8_t buf[3];
    int len = 0;

    if (!mk3->rawmidi)
        return;
    switch (type) {
    case SNDRV_SEQ_EVENT_NOTEON:
        buf[0] = (uint8_t)(0x90 | (channel & 0xF));
        buf[1] = a;
        buf[2] = b;
        len = 3;
        break;
    case SNDRV_SEQ_EVENT_NOTEOFF:
        buf[0] = (uint8_t)(0x80 | (channel & 0xF));
        buf[1] = a;
        buf[2] = 0;
        len = 3;
        break;
    case SNDRV_SEQ_EVENT_CONTROLLER:
        buf[0] = (uint8_t)(0xB0 | (channel & 0xF));
        buf[1] = a;
        buf[2] = b;
        len = 3;
        break;
    case SNDRV_SEQ_EVENT_CHANPRESS:
        buf[0] = (uint8_t)(0xD0 | (channel & 0xF));
        buf[1] = a;
        len = 2;
        break;
    case SNDRV_SEQ_EVENT_PITCHBEND:
        buf[0] = (uint8_t)(0xE0 | (channel & 0xF));
        {
            int v = (int)a + 8192;
            buf[1] = (uint8_t)(v & 0x7F);
            buf[2] = (uint8_t)((v >> 7) & 0x7F);
        }
        len = 3;
        break;
    case SNDRV_SEQ_EVENT_PGMCHANGE:
        buf[0] = (uint8_t)(0xC0 | (channel & 0xF));
        buf[1] = a;
        len = 2;
        break;
    default:
        return;
    }
    ss = list_first_entry_or_null(
        &mk3->rawmidi->streams[SNDRV_RAWMIDI_STREAM_INPUT].substreams,
        struct snd_rawmidi_substream, list);
    if (!ss || !ss->opened || !ss->runtime)
        return;
    snd_rawmidi_receive(ss, buf, len);
}

/* channel pressure: max 12-bit pressure across held pads through the LUT */
void mk3_seq_emit_pressure(struct mk3_device *mk3)
{
    uint16_t maxp = 0;
    int p;

    for (p = 0; p < MK3_PAD_COUNT; p++)
        if (mk3->pad_down[p] && mk3->pad_pressure[p] > maxp)
            maxp = mk3->pad_pressure[p];
    mk3_seq_emit(mk3, SNDRV_SEQ_EVENT_CHANPRESS,
                 (uint8_t)mk3->cfg.globals.global_channel,
                 mk3->press_lut[maxp], 0);
}

/* ---------------- EXT / Ctrl cables ---------------- */

/* raw MIDI byte-stream state machine for device -> host cable data:
 * running status, channel voice messages, sysex forwarded as var events. */
struct mk3_midi_parse {
    int port;                 /* seq port id for this cable */
    uint8_t status;           /* running status */
    uint8_t data[2];
    int ndata;
};

static void mk3_parse_flush(struct mk3_device *mk3, struct mk3_midi_parse *st)
{
    struct snd_seq_event ev;
    uint8_t ch = st->status & 0x0F;

    if (!st->status)
        return;
    memset(&ev, 0, sizeof ev);
    ev.type = 0;
    switch (st->status & 0xF0) {
    case 0x90:
        if (st->data[1] == 0) {
            ev.type = SNDRV_SEQ_EVENT_NOTEOFF;
            ev.data.note.channel = ch;
            ev.data.note.note = st->data[0];
            ev.data.note.velocity = 0;
        } else {
            ev.type = SNDRV_SEQ_EVENT_NOTEON;
            ev.data.note.channel = ch;
            ev.data.note.note = st->data[0];
            ev.data.note.velocity = st->data[1];
        }
        break;
    case 0x80:
        ev.type = SNDRV_SEQ_EVENT_NOTEOFF;
        ev.data.note.channel = ch;
        ev.data.note.note = st->data[0];
        ev.data.note.velocity = st->data[1];
        break;
    case 0xB0:
        ev.type = SNDRV_SEQ_EVENT_CONTROLLER;
        ev.data.control.channel = ch;
        ev.data.control.param = st->data[0];
        ev.data.control.value = st->data[1];
        break;
    case 0xD0:
        ev.type = SNDRV_SEQ_EVENT_CHANPRESS;
        ev.data.control.channel = ch;
        ev.data.control.value = st->data[0];
        break;
    case 0xE0:
        ev.type = SNDRV_SEQ_EVENT_PITCHBEND;
        ev.data.control.channel = ch;
        ev.data.control.value =
            (st->data[0] | (st->data[1] << 7)) - 8192;
        break;
    case 0xC0:
        ev.type = SNDRV_SEQ_EVENT_PGMCHANGE;
        ev.data.control.channel = ch;
        ev.data.control.value = st->data[0];
        break;
    default:
        st->status = 0;
        st->ndata = 0;
        return;
    }
    mk3_seq_send(mk3, st->port, &ev);
    st->ndata = 0;   /* keep status: MIDI running status */
}

static void mk3_parse_byte(struct mk3_device *mk3, struct mk3_midi_parse *st,
                           uint8_t b)
{
    if (b >= 0xF8)                       /* realtime: ignored */
        return;
    if (b >= 0x80) {
        mk3_parse_flush(mk3, st);
        st->status = b;
        st->ndata = 0;
        return;
    }
    if (!st->status)
        return;
    switch (st->status & 0xF0) {
    case 0xC0: case 0xD0:
        st->data[0] = b;
        mk3_parse_flush(mk3, st);
        break;
    case 0x90: case 0x80: case 0xB0: case 0xE0:
        if (st->ndata < 2) {
            st->data[st->ndata++] = b;
            if (st->ndata == 2)
                mk3_parse_flush(mk3, st);
        }
        break;
    }
}

/* raw cable MIDI bytes (device -> host) -> events on EXT In / Ctrl In */
void mk3_seq_emit_cable(struct mk3_device *mk3, int ctrl_cable,
                        const uint8_t *bytes, int len)
{
    struct mk3_midi_parse st = {
        .port = ctrl_cable ? mk3->port_ctrl_in : mk3->port_ext_in,
    };
    int i;

    if (mk3->seq_client < 0 || st.port < 0)
        return;
    for (i = 0; i < len; i++)
        mk3_parse_byte(mk3, &st, bytes[i]);
    mk3_parse_flush(mk3, &st);
}

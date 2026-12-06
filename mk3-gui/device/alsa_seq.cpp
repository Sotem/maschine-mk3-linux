// alsa_seq.cpp - C++ port of unified_driver/mk3_seq.c.
#include "alsa_seq.hpp"

#include <cstdio>
#include <cstring>

namespace mk3 {

alsa_seq::~alsa_seq() { close(); }

bool alsa_seq::open(const char* client_name)
{
    if (snd_seq_open(&seq_, "default", SND_SEQ_OPEN_DUPLEX, SND_SEQ_NONBLOCK) < 0) {
        fprintf(stderr, "mk3-gui: snd_seq_open failed\n");
        return false;
    }
    snd_seq_set_client_name(seq_, client_name);
    return true;
}

void alsa_seq::close()
{
    if (seq_) {
        snd_seq_close(seq_);
        seq_ = nullptr;
    }
}

int alsa_seq::port_source(const char* name)
{
    return snd_seq_create_simple_port(
        seq_, name,
        SND_SEQ_PORT_CAP_READ | SND_SEQ_PORT_CAP_SUBS_READ,
        SND_SEQ_PORT_TYPE_MIDI_GENERIC | SND_SEQ_PORT_TYPE_HARDWARE |
        SND_SEQ_PORT_TYPE_APPLICATION);
}

int alsa_seq::port_sink(const char* name)
{
    return snd_seq_create_simple_port(
        seq_, name,
        SND_SEQ_PORT_CAP_WRITE | SND_SEQ_PORT_CAP_SUBS_WRITE,
        SND_SEQ_PORT_TYPE_MIDI_GENERIC | SND_SEQ_PORT_TYPE_HARDWARE |
        SND_SEQ_PORT_TYPE_APPLICATION);
}

int alsa_seq::client_id_by_name(const char* name)
{
    snd_seq_client_info_t* info;
    snd_seq_client_info_alloca(&info);
    snd_seq_client_info_set_client(info, -1);
    while (snd_seq_query_next_client(seq_, info) >= 0) {
        if (strcmp(snd_seq_client_info_get_name(info), name) == 0)
            return snd_seq_client_info_get_client(info);
        snd_seq_client_info_set_client(info, snd_seq_client_info_get_client(info));
    }
    return -1;
}

int alsa_seq::client_with_port(const char* client_name, const char* port_name)
{
    // client names can collide (the snd-usb-audio card and the mk3 driver
    // are both "Maschine MK3"); the driver is the one exposing port_name
    snd_seq_client_info_t* info;
    snd_seq_client_info_alloca(&info);
    snd_seq_client_info_set_client(info, -1);
    while (snd_seq_query_next_client(seq_, info) >= 0) {
        int id = snd_seq_client_info_get_client(info);
        if (strcmp(snd_seq_client_info_get_name(info), client_name) == 0 &&
            port_id_by_name(id, port_name) >= 0)
            return id;
        snd_seq_client_info_set_client(info, id);
    }
    return -1;
}

int alsa_seq::port_id_by_name(int client, const char* name)
{
    snd_seq_port_info_t* pinfo;
    snd_seq_port_info_alloca(&pinfo);
    snd_seq_port_info_set_client(pinfo, client);
    snd_seq_port_info_set_port(pinfo, -1);
    while (snd_seq_query_next_port(seq_, pinfo) >= 0) {
        if (strcmp(snd_seq_port_info_get_name(pinfo), name) == 0)
            return snd_seq_port_info_get_port(pinfo);
    }
    return -1;
}

bool alsa_seq::connect_from(int my_port, int src_client, int src_port)
{
    snd_seq_port_subscribe_t* sub;
    snd_seq_port_subscribe_alloca(&sub);
    snd_seq_addr_t sender = {(unsigned char)src_client, (unsigned char)src_port};
    snd_seq_addr_t dest = {(unsigned char)snd_seq_client_id(seq_),
                           (unsigned char)my_port};
    snd_seq_port_subscribe_set_sender(sub, &sender);
    snd_seq_port_subscribe_set_dest(sub, &dest);
    return snd_seq_subscribe_port(seq_, sub) >= 0;
}

bool alsa_seq::send(int port, const msg& m)
{
    snd_seq_event_t ev;
    snd_seq_ev_clear(&ev);
    snd_seq_ev_set_source(&ev, port);
    snd_seq_ev_set_subs(&ev);
    snd_seq_ev_set_direct(&ev);

    switch (m.type) {
    case msg_type::noteon:     snd_seq_ev_set_noteon(&ev, m.channel, m.a, m.b); break;
    case msg_type::noteoff:    snd_seq_ev_set_noteoff(&ev, m.channel, m.a, m.b); break;
    case msg_type::polyat:     snd_seq_ev_set_keypress(&ev, m.channel, m.a, m.b); break;
    case msg_type::cc:         snd_seq_ev_set_controller(&ev, m.channel, m.a, m.b); break;
    case msg_type::chanat:     snd_seq_ev_set_chanpress(&ev, m.channel, m.a); break;
    case msg_type::pitchbend:  snd_seq_ev_set_pitchbend(&ev, m.channel, (int16_t)m.a); break;
    case msg_type::pgm:        snd_seq_ev_set_pgmchange(&ev, m.channel, m.a); break;
    default: return false;
    }
    return snd_seq_event_output_direct(seq_, &ev) >= 0;
}

bool alsa_seq::send_sysex(int port, const uint8_t* bytes, size_t len)
{
    snd_seq_event_t ev;
    snd_seq_ev_clear(&ev);
    snd_seq_ev_set_sysex(&ev, (int)len, (void*)(uintptr_t)bytes);
    snd_seq_ev_set_source(&ev, port);
    snd_seq_ev_set_subs(&ev);
    snd_seq_ev_set_direct(&ev);
    return snd_seq_event_output_direct(seq_, &ev) >= 0;
}

int alsa_seq::poll_fds(struct pollfd* fds, int max)
{
    if (pollfd_count_ == 0) {
        int n = snd_seq_poll_descriptors_count(seq_, POLLIN);
        if (n > (int)(sizeof pollfds_ / sizeof pollfds_[0]))
            n = (int)(sizeof pollfds_ / sizeof pollfds_[0]);
        pollfd_count_ = snd_seq_poll_descriptors(seq_, pollfds_, n, POLLIN);
    }
    int n = pollfd_count_ < max ? pollfd_count_ : max;
    memcpy(fds, pollfds_, (size_t)n * sizeof *fds);
    return n;
}

int alsa_seq::read(const callback& cb)
{
    snd_seq_event_t* ev = nullptr;
    int count = 0;
    while (snd_seq_event_input(seq_, &ev) >= 0) {
        if (!ev) break;
        seq_event se;
        se.port = ev->dest.port;
        bool have = true;
        switch (ev->type) {
        case SND_SEQ_EVENT_NOTEON:
            se.m.type = msg_type::noteon;
            se.m.channel = ev->data.note.channel;
            se.m.a = ev->data.note.note;
            se.m.b = ev->data.note.velocity;
            break;
        case SND_SEQ_EVENT_NOTEOFF:
            se.m.type = msg_type::noteoff;
            se.m.channel = ev->data.note.channel;
            se.m.a = ev->data.note.note;
            se.m.b = ev->data.note.velocity;
            break;
        case SND_SEQ_EVENT_KEYPRESS:
            se.m.type = msg_type::polyat;
            se.m.channel = ev->data.note.channel;
            se.m.a = ev->data.note.note;
            se.m.b = ev->data.note.velocity;
            break;
        case SND_SEQ_EVENT_CONTROLLER:
            se.m.type = msg_type::cc;
            se.m.channel = ev->data.control.channel;
            se.m.a = ev->data.control.param;
            se.m.b = ev->data.control.value;
            break;
        case SND_SEQ_EVENT_CHANPRESS:
            se.m.type = msg_type::chanat;
            se.m.channel = ev->data.control.channel;
            se.m.a = ev->data.control.value;
            break;
        case SND_SEQ_EVENT_PITCHBEND:
            se.m.type = msg_type::pitchbend;
            se.m.channel = ev->data.control.channel;
            se.m.a = (uint16_t)(int16_t)ev->data.control.value;
            break;
        case SND_SEQ_EVENT_PGMCHANGE:
            se.m.type = msg_type::pgm;
            se.m.channel = ev->data.control.channel;
            se.m.a = ev->data.control.value;
            break;
        case SND_SEQ_EVENT_SYSEX:
            se.m.type = msg_type::sysex;
            se.ext = (const uint8_t*)ev->data.ext.ptr;
            se.ext_len = ev->data.ext.len;
            break;
        default:
            have = false;
            break;
        }
        if (have && cb)
            cb(se);
        snd_seq_free_event(ev);
        ev = nullptr;
        count++;
    }
    return count;
}

} // namespace mk3

#include <errno.h>
#include <poll.h>
#include <stdbool.h>
#include <stdio.h>

#include "midiThread.h"

#define MIDI_POLL_TIMEOUT_MS 50

/**
 * Subscribe the local input to an eligible ALSA source.
 *
 * Skip the system and local clients and require the source to support read subscriptions. An existing subscription is accepted.
 *
 * @param data Worker state containing the sequencer and destination port.
 * @param port_info ALSA description of the candidate source port.
 */
static void subscribe_to_port(const MidiThreadData *data, const snd_seq_port_info_t *port_info)
{
    int client = snd_seq_port_info_get_client(port_info);
    unsigned int capabilities = snd_seq_port_info_get_capability(port_info);
    unsigned int required = SND_SEQ_PORT_CAP_READ | SND_SEQ_PORT_CAP_SUBS_READ;

    if (client == SND_SEQ_CLIENT_SYSTEM || client == snd_seq_client_id(data->seq_handle) ||
        (capabilities & required) != required) {
        return;
    }

    int port = snd_seq_port_info_get_port(port_info);
    int err = snd_seq_connect_from(data->seq_handle, data->local_port, client, port);
    // A port can appear in both the initial scan and the announce stream.
    if (err < 0 && err != -EBUSY) {
        fprintf(stderr, "Error subscribing to %d:%d: %s\n", client, port, snd_strerror(err));
    }
}

/**
 * Discover eligible MIDI sources already present when the sequencer opens.
 *
 * @param data Worker state containing the open sequencer and local input port.
 */
static void scan_and_subscribe_ports(const MidiThreadData *data)
{
    snd_seq_client_info_t *client_info;
    snd_seq_port_info_t *port_info;
    snd_seq_client_info_alloca(&client_info);
    snd_seq_port_info_alloca(&port_info);

    snd_seq_client_info_set_client(client_info, -1);
    while (snd_seq_query_next_client(data->seq_handle, client_info) >= 0) {
        snd_seq_port_info_set_client(port_info, snd_seq_client_info_get_client(client_info));
        snd_seq_port_info_set_port(port_info, -1);
        while (snd_seq_query_next_port(data->seq_handle, port_info) >= 0) {
            subscribe_to_port(data, port_info);
        }
    }
}

int midi_init(MidiThreadData *data, MidiQueue *queue)
{
    snd_seq_t *seq_handle;
    int err = snd_seq_open(&seq_handle, "default", SND_SEQ_OPEN_INPUT, SND_SEQ_NONBLOCK);
    if (err < 0) {
        fprintf(stderr, "Error opening sequencer: %s\n", snd_strerror(err));
        return err;
    }

    err = snd_seq_set_client_name(seq_handle, "BSynth");
    if (err < 0) {
        fprintf(stderr, "Error naming MIDI client: %s\n", snd_strerror(err));
        goto close_sequencer;
    }

    int local_port = snd_seq_create_simple_port(seq_handle, "Input Port",
                                                SND_SEQ_PORT_CAP_WRITE | SND_SEQ_PORT_CAP_SUBS_WRITE,
                                                SND_SEQ_PORT_TYPE_MIDI_GENERIC);
    if (local_port < 0) {
        err = local_port;
        fprintf(stderr, "Error creating sequencer port: %s\n", snd_strerror(err));
        goto close_sequencer;
    }

    // Listen before scanning so a port created during the scan is also discovered.
    err = snd_seq_connect_from(seq_handle, local_port, SND_SEQ_CLIENT_SYSTEM,
                               SND_SEQ_PORT_SYSTEM_ANNOUNCE);
    if (err < 0) {
        fprintf(stderr, "Error subscribing to sequencer announcements: %s\n", snd_strerror(err));
        goto close_sequencer;
    }

    data->seq_handle = seq_handle;
    data->local_port = local_port;
    data->queue = queue;
    atomic_init(&data->stop_requested, false);
    scan_and_subscribe_ports(data);
    printf("MIDI sequencer port created (client %d, port %d).\n",
           snd_seq_client_id(seq_handle), local_port);
    return 0;

close_sequencer:
    snd_seq_close(seq_handle);
    return err;
}

/**
 * Translate ALSA note events and handle system port-start announcements.
 *
 * A note-on with zero velocity travels through the queue as a note-off.
 *
 * @param data Worker state containing the note queue and sequencer.
 * @param event ALSA event borrowed for the duration of this call.
 */
static void handle_event(const MidiThreadData *data, const snd_seq_event_t *event)
{
    switch (event->type) {
        case SND_SEQ_EVENT_NOTEON:
            midi_queue_push(data->queue, (MidiNoteEvent){
                .note = event->data.note.note,
                .velocity = event->data.note.velocity,
            });
            break;
        case SND_SEQ_EVENT_NOTEOFF:
            midi_queue_push(data->queue, (MidiNoteEvent){.note = event->data.note.note});
            break;
        case SND_SEQ_EVENT_PORT_START: {
            if (event->source.client != SND_SEQ_CLIENT_SYSTEM ||
                event->source.port != SND_SEQ_PORT_SYSTEM_ANNOUNCE) {
                break;
            }
            snd_seq_port_info_t *port_info;
            snd_seq_port_info_alloca(&port_info);
            if (snd_seq_get_any_port_info(data->seq_handle, event->data.addr.client,
                                          event->data.addr.port, port_info) >= 0) {
                subscribe_to_port(data, port_info);
            }
            break;
        }
    }
}

void *midi_thread_func(void *arg)
{
    MidiThreadData *data = arg;
    snd_seq_t *seq_handle = data->seq_handle;
    int count = snd_seq_poll_descriptors_count(seq_handle, POLLIN);
    if (count <= 0) {
        fprintf(stderr, "No MIDI input poll descriptors available.\n");
        return data;
    }

    struct pollfd descriptors[count];
    int err = snd_seq_poll_descriptors(seq_handle, descriptors, count, POLLIN);
    if (err <= 0) {
        fprintf(stderr, "Could not get MIDI input poll descriptors.\n");
        return data;
    }
    count = err;

    while (!atomic_load_explicit(&data->stop_requested, memory_order_relaxed)) {
        // Read first to drain events already buffered by ALSA before polling the fd.
        snd_seq_event_t *event;
        err = snd_seq_event_input(seq_handle, &event);
        if (err >= 0) {
            handle_event(data, event);
            snd_seq_free_event(event);
        } else if (err == -EAGAIN) {
            int ready = poll(descriptors, count, MIDI_POLL_TIMEOUT_MS);
            if (ready < 0) {
                if (errno == EINTR) {
                    continue;
                }
                perror("Polling MIDI input");
                return data;
            }
            unsigned short events;
            if (ready > 0 &&
                (snd_seq_poll_descriptors_revents(seq_handle, descriptors, count, &events) < 0 ||
                 (events & (POLLERR | POLLHUP | POLLNVAL)))) {
                fprintf(stderr, "MIDI input poll reported a device error.\n");
                return data;
            }
        } else if (err == -ENOSPC) {
            midi_queue_request_reset(data->queue);
            fprintf(stderr, "MIDI input overrun. Some events were lost.\n");
        } else if (err != -EINTR) {
            fprintf(stderr, "Error reading MIDI input: %s\n", snd_strerror(err));
            return data;
        }
    }

    return NULL;
}

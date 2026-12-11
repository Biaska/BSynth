#ifndef MIDITHREAD_H
#define MIDITHREAD_H

#include <alsa/asoundlib.h>
#include <stdatomic.h>
#include "midiQueue.h"

typedef struct {
    snd_seq_t *seq_handle;
    int local_port;
    MidiQueue *queue;
    atomic_bool stop_requested;
} MidiThreadData;

int midi_init(MidiThreadData *data, MidiQueue *queue);
void *midi_thread_func(void *arg);

#endif

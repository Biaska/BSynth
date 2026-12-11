#ifndef MIDITHREAD_H
#define MIDITHREAD_H

#include <alsa/asoundlib.h>
#include <stdatomic.h>
#include "sineSynth.h"

typedef struct {
    snd_seq_t *seq_handle;
    int local_port;
    SineSynth *synth;
    atomic_bool stop_requested;
} MidiThreadData;

int midi_init(MidiThreadData *data, SineSynth *synth);
void *midi_thread_func(void *arg);

#endif

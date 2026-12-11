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

/**
 * Open the nonblocking ALSA MIDI input and subscribe to announcements and existing sources.
 *
 * Call on the main thread before starting the MIDI worker.
 *
 * @param data Output worker state. On success, the caller closes its sequencer after joining the worker.
 * @param queue Initialized note queue that remains valid for the lifetime of the worker.
 * @return Zero on success or a negative ALSA error code.
 */
int midi_init(MidiThreadData *data, MidiQueue *queue);
/**
 * Run the MIDI worker until a stop is requested or an input error occurs.
 *
 * Publish note events to the audio callback and subscribe to newly announced MIDI sources.
 *
 * @param arg Pointer to initialized MidiThreadData.
 * @return NULL after a requested stop, or arg if the worker exits on an error.
 */
void *midi_thread_func(void *arg);

#endif

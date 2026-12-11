#ifndef MIDIQUEUE_H
#define MIDIQUEUE_H

#include <stdbool.h>
#include <stdint.h>
#include <stdatomic.h>

#define MIDI_QUEUE_CAPACITY 256u

typedef struct {
    uint8_t note;
    uint8_t velocity; // Zero represents note-off.
} MidiNoteEvent;

// The MIDI worker advances write_index. The audio callback advances read_index.
// Each index counts events across ring laps and wraps as an unsigned integer.
typedef struct {
    MidiNoteEvent events[MIDI_QUEUE_CAPACITY];
    atomic_uint read_index;
    atomic_uint write_index;
    atomic_bool reset_pending;
} MidiQueue;

/**
 * Initialize an empty MIDI queue with no reset pending.
 *
 * Call on the main thread before starting the MIDI worker or audio stream.
 *
 * @param queue Queue storage that must remain valid until both threads stop.
 */
void midi_queue_init(MidiQueue *queue);

/**
 * Append one note event to the FIFO without blocking.
 *
 * Call only from the MIDI worker. A full queue triggers a reset and drops
 * this event. Further events are dropped until the callback acknowledges
 * the reset.
 *
 * @param queue Initialized queue shared with the audio callback.
 * @param event MIDI note and velocity. Zero velocity represents note-off.
 */
void midi_queue_push(MidiQueue *queue, MidiNoteEvent event);

/**
 * Signal that note events were lost and the callback must release all notes.
 *
 * Call only from the MIDI worker, for example after an ALSA input overrun.
 * The callback discards pending events when it acknowledges the reset.
 *
 * @param queue Initialized queue shared with the audio callback.
 */
void midi_queue_request_reset(MidiQueue *queue);

/**
 * Copy one FIFO snapshot without blocking.
 *
 * Call only from the audio callback. Events published after the snapshot
 * are left for a later call.
 *
 * @param queue Initialized queue shared with the MIDI worker.
 * @param events Output buffer with room for MIDI_QUEUE_CAPACITY events.
 * @return The number of events copied, or -1 if a reset was acknowledged.
 *         On -1, the output buffer is untouched and the caller must release
 *         all notes, including stolen notes.
 */
int midi_queue_read(MidiQueue *queue, MidiNoteEvent events[static MIDI_QUEUE_CAPACITY]);

#endif

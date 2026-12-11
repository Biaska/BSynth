#include "midiQueue.h"

// Keep the checks active in release builds too.
#undef NDEBUG
#include <assert.h>
#include <limits.h>
#include <stdio.h>

/**
 * Verify FIFO order, index wraparound, and recovery from lost events.
 *
 * @return Zero on success. A failed assertion terminates the test.
 */
int main(void)
{
    MidiQueue queue;
    MidiNoteEvent events[MIDI_QUEUE_CAPACITY];
    midi_queue_init(&queue);
    assert(midi_queue_read(&queue, events) == 0);

    // Fill the queue across both kinds of wrap, then verify FIFO order.
    atomic_store(&queue.read_index, UINT_MAX - 1);
    atomic_store(&queue.write_index, UINT_MAX - 1);
    for (unsigned int i = 0; i < MIDI_QUEUE_CAPACITY; ++i) {
        midi_queue_push(&queue, (MidiNoteEvent){i % 128, i / 128});
    }
    assert(midi_queue_read(&queue, events) == MIDI_QUEUE_CAPACITY);
    for (unsigned int i = 0; i < MIDI_QUEUE_CAPACITY; ++i) {
        assert(events[i].note == i % 128);
        assert(events[i].velocity == i / 128);
    }

    // Fill every slot, then drop a note-off to trigger a reset.
    for (unsigned int i = 0; i < MIDI_QUEUE_CAPACITY; ++i) {
        midi_queue_push(&queue, (MidiNoteEvent){69, 100});
    }
    midi_queue_push(&queue, (MidiNoteEvent){69, 0});
    assert(midi_queue_read(&queue, events) == -1);
    assert(midi_queue_read(&queue, events) == 0);

    // Simulate an ALSA overrun with events on either side of the reset request.
    midi_queue_push(&queue, (MidiNoteEvent){70, 100});
    midi_queue_request_reset(&queue);
    midi_queue_push(&queue, (MidiNoteEvent){71, 100});
    assert(midi_queue_read(&queue, events) == -1);

    // Once the callback acknowledges the reset, note delivery resumes in order.
    midi_queue_push(&queue, (MidiNoteEvent){72, 100});
    midi_queue_push(&queue, (MidiNoteEvent){72, 0});
    assert(midi_queue_read(&queue, events) == 2);
    assert(events[0].note == 72 && events[0].velocity == 100);
    assert(events[1].note == 72 && events[1].velocity == 0);

    puts("MIDI queue FIFO, wraparound, overflow, and reset passed.");
    return 0;
}

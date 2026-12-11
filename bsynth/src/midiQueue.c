#include "midiQueue.h"

_Static_assert(ATOMIC_INT_LOCK_FREE == 2 && ATOMIC_BOOL_LOCK_FREE == 2,
               "MIDI queue needs lock-free atomics in the audio callback");
// A power-of-two capacity keeps slot numbering continuous at unsigned wrap.
_Static_assert((MIDI_QUEUE_CAPACITY & (MIDI_QUEUE_CAPACITY - 1)) == 0,
               "MIDI queue capacity must be a power of two");

void midi_queue_init(MidiQueue *queue)
{
    atomic_init(&queue->read_index, 0);
    atomic_init(&queue->write_index, 0);
    atomic_init(&queue->reset_pending, false);
}

void midi_queue_request_reset(MidiQueue *queue)
{
    atomic_store_explicit(&queue->reset_pending, true, memory_order_release);
}

void midi_queue_push(MidiQueue *queue, MidiNoteEvent event)
{
    if (atomic_load_explicit(&queue->reset_pending, memory_order_acquire)) {
        return;
    }

    unsigned int write = atomic_load_explicit(&queue->write_index, memory_order_relaxed);
    // Acquire the slots the callback has finished reading before reusing them.
    unsigned int read = atomic_load_explicit(&queue->read_index, memory_order_acquire);
    if (write - read == MIDI_QUEUE_CAPACITY) {
        midi_queue_request_reset(queue);
        return;
    }

    queue->events[write % MIDI_QUEUE_CAPACITY] = event;
    // Publish the slot contents before making the event visible to the callback.
    atomic_store_explicit(&queue->write_index, write + 1, memory_order_release);
}

int midi_queue_read(MidiQueue *queue, MidiNoteEvent events[static MIDI_QUEUE_CAPACITY])
{
    bool reset = atomic_load_explicit(&queue->reset_pending, memory_order_acquire);
    // Capture the published write position once to bound the work per buffer.
    unsigned int write = atomic_load_explicit(&queue->write_index, memory_order_acquire);
    if (reset) {
        // Free the queued slots before allowing the MIDI worker to resume.
        atomic_store_explicit(&queue->read_index, write, memory_order_release);
        atomic_store_explicit(&queue->reset_pending, false, memory_order_release);
        return -1;
    }

    unsigned int read = atomic_load_explicit(&queue->read_index, memory_order_relaxed);
    unsigned int count = write - read;
    for (unsigned int i = 0; i < count; ++i) {
        events[i] = queue->events[(read + i) % MIDI_QUEUE_CAPACITY];
    }
    // The callback has its own copy, so the producer can reuse these slots.
    atomic_store_explicit(&queue->read_index, write, memory_order_release);
    return (int)count;
}

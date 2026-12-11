#ifndef SYNTH_H
#define SYNTH_H

#include "leaf/leaf.h"

#define MAX_VOICES 8

// Enum for oscillator types
typedef enum
{
    OSC_SINE,
    OSC_SQUARE,
    OSC_SAW
} OscillatorType;

// Function pointer for oscillator tick function
typedef float (*OscillatorTickFn)(tCycle osc);
typedef void  (*OscillatorFreeFn)(tCycle *osc);
typedef void  (*OscillatorInitFn)(void *osc, LEAF *leaf);
typedef void  (*OscillatorSetFreqFn)(void *osc, float freq);
typedef void  (*OscillatorSetSampleRateFn)(void *osc, float sr);
typedef void  (*OscillatorSetPhaseFn)(void *osc, float phase);

// Struct for oscillator voice handling
typedef struct
{
    LEAF *leaf;                             // LEAF instance
    tSimplePoly poly;                       // Poly Handler
    void *oscillators[MAX_VOICES];          // Generic oscillator pointers
    OscillatorTickFn tick;                  // Tick function for specific osc
    OscillatorFreeFn free;                  // Osc free function
    OscillatorInitFn init;                  // Osc init function
    OscillatorSetSampleRateFn setSample;    // Osc set sample function
    OscillatorSetFreqFn setFreq;            // Osc set freq function
    OscillatorSetPhaseFn setPhase;          // Osc set phase function
} Synth;

/**
 * Allocate the experimental synth and attempt to initialize its selected waveform.
 *
 * @param leaf Initialized LEAF instance used for the voice allocator and oscillators.
 * @param sampleRate Requested sample rate in hertz. Currently unused.
 * @param oscType Initial oscillator waveform.
 * @return Pointer to the allocated draft synth. Allocation failure is currently unchecked.
 * @warning The draft stores invalid oscillator handle addresses during initialization.
 */
Synth *synth_init(LEAF *leaf, int sampleRate, OscillatorType oscType);
/**
 * Attempt to release the draft synth and its LEAF resources.
 *
 * @param synth Draft synth to destroy.
 * @warning Cleanup can dereference invalid oscillator handle addresses.
 */
void synth_free(Synth *synth);
/**
 * Read the held-note count reported by the draft voice allocator.
 *
 * @param synth Draft synth with an initialized LEAF voice allocator.
 * @return The number of held notes capped at the configured voice limit.
 */
int synth_getNumActiveVoices(Synth *synth);
/**
 * Attempt to render the draft synth by summing the sounding oscillators.
 *
 * @param synth Draft synth to render.
 * @return The intended summed output sample.
 * @warning The draft oscillator handles and callback types can make rendering unsafe.
 */
float synth_tick(Synth *synth);
/**
 * Select draft waveform callbacks and attempt to initialize the voice oscillators.
 *
 * @param synth Draft synth with its LEAF instance already set.
 * @param oscType Waveform to select. Unrecognized values leave the synth as it was.
 * @warning The draft stores addresses of local handles and leaves existing oscillators allocated.
 */
void synth_setOscillatorType(Synth *synth, OscillatorType oscType);
/**
 * Assign a note through LEAF and attempt to set the assigned oscillator frequency.
 *
 * @param synth Draft synth receiving the note.
 * @param note MIDI pitch from 0 to 127. The caller must supply a valid pitch.
 * @param velocity MIDI note-on velocity passed to the voice allocator.
 * @warning Retuning can dereference invalid oscillator handle addresses.
 */
void synth_noteOn(Synth *synth, int note, uint8_t velocity);
/**
 * Release a note through LEAF and attempt to set the returned voice frequency to zero.
 *
 * @param synth Draft synth receiving the release.
 * @param note MIDI pitch from 0 to 127. The caller must supply a valid pitch.
 * @warning The draft uses the LEAF return value as an array index without checking it.
 */
void synth_noteOff(Synth *synth, int note);

#endif // SYNTH_H

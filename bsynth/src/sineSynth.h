#ifndef SINESYNTH_H
#define SINESYNTH_H

#include "leaf/leaf.h"

#define MAX_VOICES 8

// Function pointer for oscillator tick function
typedef float (*OscillatorTickFn)(tCycle osc);
typedef void  (*OscillatorFreeFn)(tCycle *osc);
typedef void  (*OscillatorInitFn)(tCycle *osc, LEAF *leaf);
typedef void  (*OscillatorSetFreqFn)(tCycle osc, float freq);
typedef void  (*OscillatorSetSampleRateFn)(tCycle osc, float sr);
typedef void  (*OscillatorSetPhaseFn)(tCycle osc, float phase);

// Struct for oscillator voice handling
typedef struct
{
    LEAF *leaf;                             // LEAF instance
    tSimplePoly poly;                       // Poly Handler
    tCycle *oscillators;         // Generic oscillator pointers
    OscillatorTickFn tick;                  // Tick function for specific osc
    OscillatorFreeFn free;                  // Osc free function
    OscillatorInitFn init;                  // Osc init function
    OscillatorSetSampleRateFn setSample;    // Osc set sample function
    OscillatorSetFreqFn setFreq;            // Osc set freq function
    OscillatorSetPhaseFn setPhase;          // Osc set phase function
} SineSynth;


/**
 * Allocate a sine synth and initialize its LEAF voice allocator and oscillators.
 *
 * Call before starting audio. The oscillator handles are shared across instances, so use one live instance at a time.
 *
 * @param leaf Initialized LEAF instance that must outlive the synth.
 * @param sampleRate Requested sample rate in hertz. The oscillators currently use the rate from leaf.
 * @return The initialized synth or NULL if allocating the synth struct fails.
 */
SineSynth *synth_init(LEAF *leaf, int sampleRate);
/**
 * Release the LEAF voices and heap-allocated synth after audio stops.
 *
 * @param synth Initialized synth to destroy.
 */
void synth_free(SineSynth *synth);
/**
 * Read the LEAF count used to normalize the output mix.
 *
 * @param synth Initialized synth owned by the calling thread.
 * @return The number of held notes capped at the configured voice limit.
 */
int synth_getNumActiveVoices(SineSynth *synth);
/**
 * Advance every sounding oscillator by one sample and sum their outputs.
 *
 * @param synth Initialized synth owned by the calling thread.
 * @return The summed sample before mix gain is applied.
 */
float synth_tick(SineSynth *synth);
/**
 * Configure the sine oscillator callbacks and initialize all voice oscillators.
 *
 * @param synth Synth being initialized with its LEAF instance already set.
 */
void synth_setOscillators(SineSynth *synth);
/**
 * Start a MIDI note and tune the voice assigned by LEAF.
 *
 * During playback, call only from the audio callback.
 *
 * @param synth Initialized synth.
 * @param note MIDI pitch from 0 to 127. Values outside this range are ignored.
 * @param velocity MIDI note-on velocity passed to the voice allocator.
 */
void synth_noteOn(SineSynth *synth, int note, uint8_t velocity);
/**
 * Release a MIDI note and retune its voice if LEAF restores a stolen note.
 *
 * During playback, call only from the audio callback.
 *
 * @param synth Initialized synth.
 * @param note MIDI pitch from 0 to 127. Values outside this range are ignored.
 */
void synth_noteOff(SineSynth *synth, int note);

#endif // SINESYNTH_H

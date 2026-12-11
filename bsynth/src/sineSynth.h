#ifndef SINESYNTH_H
#define SINESYNTH_H

#include "leaf/leaf.h"

#define MAX_VOICES 8

/* Each oscillator has a ramp whose target includes the MIDI velocity gain. */
typedef struct
{
    float gain;
    float target;
    float step;
    int samplesRemaining;
} SineVoiceEnvelope;

typedef struct
{
    tSimplePoly poly;
    tCycle oscillators[MAX_VOICES];
    SineVoiceEnvelope envelopes[MAX_VOICES];
    int attackSamples;
    int releaseSamples;
} SineSynth;

/**
 * Allocate and initialize a sine synth before starting audio.
 *
 * @param leaf Initialized LEAF instance that must outlive the synth.
 * @param sampleRate Positive stream and LEAF sample rate in hertz.
 * @return Initialized synth, or NULL for an invalid rate or failed heap allocation.
 */
SineSynth *synth_init(LEAF *leaf, int sampleRate);

/**
 * Release the LEAF objects and heap-allocated synth after audio stops.
 *
 * @param synth Initialized synth to destroy.
 */
void synth_free(SineSynth *synth);

/**
 * Render one mono sample, including any voice release tails.
 *
 * @param synth Initialized synth owned by the calling thread.
 * @return Mixed sample scaled by 0.8 divided by the maximum voice count.
 */
float synth_tick(SineSynth *synth);

/**
 * Start a note on the voice assigned by LEAF. Call from the audio callback during playback.
 *
 * @param synth Initialized synth.
 * @param note MIDI pitch from 0 to 127. Other values are ignored.
 * @param velocity MIDI velocity from 0 to 127. Zero releases the note. Other values are ignored.
 */
void synth_noteOn(SineSynth *synth, int note, uint8_t velocity);

/**
 * Release a note or start a recovered note on that voice. Call from the audio callback during playback.
 *
 * @param synth Initialized synth.
 * @param note MIDI pitch from 0 to 127. Other values are ignored.
 */
void synth_noteOff(SineSynth *synth, int note);

#endif

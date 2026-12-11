#include "sineSynth.h"
#include <math.h>
#include <stdlib.h>

/**
 * Set up a linear ramp from the gain already reached by the voice.
 *
 * @param envelope Envelope to update.
 * @param target Desired gain between zero and one.
 * @param samples Positive number of samples in the ramp.
 */
static void rampGain(SineVoiceEnvelope *envelope, float target, int samples)
{
    envelope->target = target;
    envelope->step = (target - envelope->gain) / samples;
    envelope->samplesRemaining = samples;
}

/**
 * Tune a voice and ramp to the assigned note's velocity.
 *
 * @param synth Initialized synth.
 * @param voice Validated voice index.
 * @param note Assigned MIDI pitch.
 */
static void startVoice(SineSynth *synth, int voice, int note)
{
    /* Keep phase and gain continuous when LEAF reuses a sounding voice. */
    float frequency = 440.0f * powf(2.0f, (note - 69) / 12.0f);
    float velocityGain = tSimplePoly_getVelocity(synth->poly, voice) / 127.0f;
    tCycle_setFreq(synth->oscillators[voice], frequency);
    rampGain(&synth->envelopes[voice], velocityGain, synth->attackSamples);
}

SineSynth *synth_init(LEAF *leaf, int sampleRate)
{
    if (sampleRate <= 0)
    {
        return NULL;
    }

    /* Zero-initialize the envelopes so every voice starts silent. */
    SineSynth *synth = calloc(1, sizeof(*synth));
    if (synth == NULL)
    {
        return NULL;
    }

    /* Round the 5 ms attack and 50 ms release up to whole samples. */
    synth->attackSamples = 1 + (sampleRate - 1) / 200;
    synth->releaseSamples = 1 + (sampleRate - 1) / 20;
    tSimplePoly_init(&synth->poly, MAX_VOICES, leaf);
    for (int i = 0; i < MAX_VOICES; ++i)
    {
        tCycle_init(&synth->oscillators[i], leaf);
    }
    return synth;
}

void synth_free(SineSynth *synth)
{
    /* Return the oscillators and allocator to LEAF before freeing the synth. */
    for (int i = 0; i < MAX_VOICES; ++i)
    {
        tCycle_free(&synth->oscillators[i]);
    }
    tSimplePoly_free(&synth->poly);
    free(synth);
}

float synth_tick(SineSynth *synth)
{
    float sample = 0.0f;
    for (int i = 0; i < MAX_VOICES; ++i)
    {
        /* Render the current gain, including release tails after LEAF frees a slot. */
        SineVoiceEnvelope *envelope = &synth->envelopes[i];
        if (envelope->gain > 0.0f)
        {
            sample += tCycle_tick(synth->oscillators[i]) * envelope->gain;
        }

        /* Land exactly on the target so a completed release stays silent. */
        if (envelope->samplesRemaining > 0)
        {
            --envelope->samplesRemaining;
            envelope->gain = envelope->samplesRemaining == 0
                ? envelope->target : envelope->gain + envelope->step;
        }
    }

    /* Budget for eight simultaneous peaks, with 20% headroom at any note count. */
    return sample * (0.8f / MAX_VOICES);
}

void synth_noteOn(SineSynth *synth, int note, uint8_t velocity)
{
    if (note < 0 || note > 127 || velocity > 127)
    {
        return;
    }
    if (velocity == 0)
    {
        synth_noteOff(synth, note);
        return;
    }

    /* LEAF can decline a note-on, including duplicate note-ons. */
    int voice = tSimplePoly_noteOn(synth->poly, note, velocity);
    if (voice >= 0 && voice < MAX_VOICES)
    {
        startVoice(synth, voice, note);
    }
}

void synth_noteOff(SineSynth *synth, int note)
{
    if (note < 0 || note > 127)
    {
        return;
    }

    /* Save the index before note-off because LEAF returns -1 when it restores a note. */
    int voice = tSimplePoly_findVoiceAssignedToNote(synth->poly, note);
    tSimplePoly_noteOff(synth->poly, note);
    if (voice >= 0 && voice < MAX_VOICES)
    {
        /* Recovered notes use their original velocity. Free voices keep their pitch through release. */
        int recoveredNote = tSimplePoly_getPitchAndCheckActive(synth->poly, voice);
        if (recoveredNote >= 0)
        {
            startVoice(synth, voice, recoveredNote);
        }
        else
        {
            rampGain(&synth->envelopes[voice], 0.0f, synth->releaseSamples);
        }
    }
}

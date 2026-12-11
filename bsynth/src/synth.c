#include "synth.h"
#include <math.h>
#include <stdlib.h>

/**
 * Convert a MIDI pitch to its equal-tempered frequency.
 *
 * @param midiNote MIDI pitch number.
 * @return Frequency in hertz with MIDI note 69 at 440 Hz.
 */
static float midiToHz(int midiNote)
{
    return 440.0f * powf(2.0f, (midiNote - 69) / 12.0f);
}

void synth_setOscillatorType(Synth *synth, OscillatorType oscType)
{
    // Assign function pointers based on the oscillator type
    switch (oscType)
    {
    case OSC_SINE:
        synth->tick = (OscillatorTickFn)tCycle_tick;
        synth->init = (OscillatorInitFn)tCycle_init;
        synth->free = (OscillatorFreeFn)tCycle_free;
        synth->setFreq = (OscillatorSetFreqFn)tCycle_setFreq;
        synth->setSample = (OscillatorSetSampleRateFn)tCycle_setSampleRate;
        synth->setPhase = (OscillatorSetPhaseFn)tCycle_setPhase;
        break;
    case OSC_SQUARE:
        synth->tick = (OscillatorTickFn)tSquare_tick;
        synth->init = (OscillatorInitFn)tSquare_init;
        synth->free = (OscillatorFreeFn)tSquare_free;
        synth->setFreq = (OscillatorSetFreqFn)tSquare_setFreq;
        synth->setSample = (OscillatorSetSampleRateFn)tSquare_setSampleRate;
        synth->setPhase = (OscillatorSetPhaseFn)tSquare_setPhase;
        break;
    case OSC_SAW:
        synth->tick = (OscillatorTickFn)tSawtooth_tick;
        synth->init = (OscillatorInitFn)tSawtooth_init;
        synth->free = (OscillatorFreeFn)tSawtooth_free;
        synth->setFreq = (OscillatorSetFreqFn)tSawtooth_setFreq;
        synth->setSample = (OscillatorSetSampleRateFn)tSawtooth_setSampleRate;
        synth->setPhase = (OscillatorSetPhaseFn)tSawtooth_setPhase;
        break;

    default:
        return;
    }

    // Initialize all voices with the selected oscillator type
    for (int i = 0; i < MAX_VOICES; i++)
    {
        if (oscType == OSC_SINE)
        {
            tCycle osc;
            synth->init(&osc, synth->leaf);
            synth->oscillators[i] = &osc;
        } else if (oscType == OSC_SQUARE)
        {
            tSquare osc;
            synth->init(&osc, synth->leaf);
            synth->oscillators[i] = &osc;
        } else if (oscType == OSC_SAW) {
            tSawtooth osc;
            synth->init(&osc, synth->leaf);
            synth->oscillators[i] = &osc;
        }

    }
}

Synth *synth_init(LEAF *leaf, int sampleRate, OscillatorType oscType)
{
    Synth *synth = (Synth *)malloc(sizeof(Synth));
    synth->leaf = leaf;
    tSimplePoly_init(&synth->poly, MAX_VOICES, leaf);
    synth_setOscillatorType(synth, oscType);
    return synth;
}

void synth_free(Synth *synth)
{
    for (int i = 0; i<MAX_VOICES; i++)
    {
        if (synth->oscillators[i])
        {
            synth->free(synth->oscillators[i]);
        }
    }

        tSimplePoly_free(&synth->poly);
    free(synth);
}

int synth_getNumActiveVoices(Synth *synth)
{
    return tSimplePoly_getNumActiveVoices(synth->poly);
}

float synth_tick(Synth *synth)
{
    float sample = 0.0f;
    for (int i = 0; i < MAX_VOICES; i++)
    {
        if (tSimplePoly_isOn(synth->poly, i))
        {
            sample += synth->tick(synth->oscillators[i]);
        }
    }
    return sample;
}

void synth_noteOn(Synth *synth, int note, uint8_t velocity)
{
    int voice = tSimplePoly_noteOn(synth->poly, note, velocity);
    if (voice >= 0 && synth->setFreq)
    {
        float freq = midiToHz(note);
        synth->setFreq(synth->oscillators[voice], freq);
    }
}

void synth_noteOff(Synth *synth, int note)
{
    int voice = tSimplePoly_noteOff(synth->poly, note);
    synth->setFreq(synth->oscillators[voice], 0);
}

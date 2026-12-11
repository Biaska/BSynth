#include "sineSynth.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

/**
 * Supply a deterministic random value to LEAF.
 *
 * @return The constant 0.5.
 */
static float fixedRandom(void)
{
    return 0.5f;
}

/**
 * Check attack, velocity scaling, fixed gain, and release at MIDI pitch zero.
 *
 * @param synth Freshly initialized synth running at 48 kHz.
 * @return One if the rendered audio and gain match expectations, zero otherwise.
 */
static int checkEnvelope(SineSynth *synth)
{
    /* Pitch zero must sound, with a full attack over 240 samples at 48 kHz. */
    synth_noteOn(synth, 0, 64);
    int voice = tSimplePoly_findVoiceAssignedToNote(synth->poly, 0);
    if (voice < 0 || voice >= MAX_VOICES || synth_tick(synth) != 0.0f)
    {
        return 0;
    }
    for (int i = 1; i < 240; ++i)
    {
        synth_tick(synth);
    }

    /* A single sustained note uses the same per-voice mix gain as a full chord. */
    float expectedGain = 64.0f / 127.0f;
    if (synth->envelopes[voice].gain != expectedGain ||
        synth->envelopes[voice].samplesRemaining != 0)
    {
        return 0;
    }
    float peak = 0.0f;
    for (int i = 0; i < 6000; ++i)
    {
        peak = fmaxf(peak, fabsf(synth_tick(synth)));
    }
    if (fabsf(peak - expectedGain * (0.8f / MAX_VOICES)) > 0.0001f)
    {
        return 0;
    }

    /* A zero-velocity note-on releases the voice at its current frequency. */
    synth_noteOn(synth, 0, 0);
    peak = 0.0f;
    for (int i = 0; i < 2399; ++i)
    {
        peak = fmaxf(peak, fabsf(synth_tick(synth)));
    }
    if (peak <= 0.0f || synth->envelopes[voice].gain <= 0.0f ||
        synth->envelopes[voice].samplesRemaining != 1)
    {
        return 0;
    }
    synth_tick(synth);
    return synth->envelopes[voice].gain == 0.0f && synth_tick(synth) == 0.0f;
}

/**
 * Verify the envelope and mix, then check pitch and velocity after voice recovery.
 *
 * @return EXIT_SUCCESS when voice recovery and tuning match expectations, or EXIT_FAILURE otherwise.
 */
int main(void)
{
    enum { SAMPLE_RATE = 48000, FIRST_NOTE = 69 };
    static char memory[500000];
    LEAF leaf;
    LEAF_init(&leaf, SAMPLE_RATE, memory, sizeof(memory), fixedRandom);
    SineSynth *synth = synth_init(&leaf, SAMPLE_RATE);

    if (synth == NULL)
    {
        return EXIT_FAILURE;
    }
    if (!checkEnvelope(synth))
    {
        fputs("Envelope timing, velocity gain, or mix gain failed.\n", stderr);
        synth_free(synth);
        return EXIT_FAILURE;
    }

    /* Give the stolen note a different velocity to verify its gain is restored. */
    for (int note = FIRST_NOTE; note < FIRST_NOTE + MAX_VOICES; ++note)
    {
        synth_noteOn(synth, note, 64);
    }

    int stolenVoice = tSimplePoly_findVoiceAssignedToNote(synth->poly, FIRST_NOTE);
    int newNote = FIRST_NOTE + MAX_VOICES;
    synth_noteOn(synth, newNote, 100);
    if (stolenVoice < 0 || stolenVoice >= MAX_VOICES ||
        tSimplePoly_findVoiceAssignedToNote(synth->poly, FIRST_NOTE) >= 0 ||
        tSimplePoly_findVoiceAssignedToNote(synth->poly, newNote) != stolenVoice)
    {
        fputs("The ninth note did not steal the first note's voice.\n", stderr);
        synth_free(synth);
        return EXIT_FAILURE;
    }

    synth_noteOff(synth, newNote);
    int recoveredVoice = tSimplePoly_findVoiceAssignedToNote(synth->poly, FIRST_NOTE);
    float frequency = synth->oscillators[stolenVoice]->freq;
    float recoveredGain = synth->envelopes[stolenVoice].target;
    int releasedVoice = tSimplePoly_findVoiceAssignedToNote(synth->poly, newNote);
    synth_free(synth);

    if (recoveredVoice != stolenVoice || releasedVoice >= 0 ||
        !(fabsf(frequency - 440.0f) < 0.01f) ||
        recoveredGain != 64.0f / 127.0f)
    {
        fprintf(stderr, "Expected the stolen A4 at 440 Hz and velocity 64, got %.3f Hz and gain %.3f.\n",
                frequency, recoveredGain);
        return EXIT_FAILURE;
    }

    puts("Envelope, mix gain, and stolen voice recovery passed.");
    return EXIT_SUCCESS;
}

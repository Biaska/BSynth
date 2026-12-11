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
 * Verify that releasing the ninth note restores the stolen A4 at 440 Hz.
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

    for (int note = FIRST_NOTE; note < FIRST_NOTE + MAX_VOICES; ++note)
    {
        synth_noteOn(synth, note, 100);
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
    int releasedVoice = tSimplePoly_findVoiceAssignedToNote(synth->poly, newNote);
    synth_free(synth);

    if (recoveredVoice != stolenVoice || releasedVoice >= 0 ||
        !(fabsf(frequency - 440.0f) < 0.01f))
    {
        fprintf(stderr, "Expected the stolen A4 to return at 440 Hz, got %.3f Hz.\n", frequency);
        return EXIT_FAILURE;
    }

    puts("Voice stealing and pitch recovery passed.");
    return EXIT_SUCCESS;
}

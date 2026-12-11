#include "leaf/leaf.h"
#include <portaudio.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <pthread.h>

#include "midiThread.h"
#include "sineSynth.h"

#define MEM_SIZE 500000
#define AUDIO_BUFFER_SIZE 128
#define SAMPLE_RATE 48000

typedef struct {
    SineSynth *synth;
    MidiQueue queue;
} AudioData;

/**
 * Provide a random value for LEAF.
 *
 * @return A value from 0.0 through 1.0.
 */
float randomNumber()
{
    return (float)rand() / (float)RAND_MAX;
}


/**
 * Apply queued MIDI events and render one mono output buffer.
 *
 * This callback owns the synth during playback. On queue reset it releases all notes before rendering.
 *
 * @param inputBuffer Unused input buffer for this output-only stream.
 * @param outputBuffer PortAudio buffer for mono float samples.
 * @param framesPerBuffer Number of frames to render.
 * @param timeInfo PortAudio timing information. Unused.
 * @param statusFlags PortAudio callback flags. Unused.
 * @param userData Pointer to AudioData that remains valid while the stream is open.
 * @return paContinue to keep the stream running.
 */
static int audioCallback(const void *inputBuffer,
                         void *outputBuffer,
                         unsigned long framesPerBuffer,
                         const PaStreamCallbackTimeInfo *timeInfo,
                         PaStreamCallbackFlags statusFlags,
                         void *userData)
{
    float *out = (float *)outputBuffer;
    AudioData *data = userData;
    SineSynth *synth = data->synth;
    MidiNoteEvent events[MIDI_QUEUE_CAPACITY];
    int count = midi_queue_read(&data->queue, events);
    if (count < 0) {
        // Release stolen notes as well as currently sounding voices.
        for (int note = 0; note < 128; ++note) {
            synth_noteOff(synth, note);
        }
    }

    for (int i = 0; i < count; ++i) {
        if (events[i].velocity == 0) {
            synth_noteOff(synth, events[i].note);
        } else {
            synth_noteOn(synth, events[i].note, events[i].velocity);
        }
    }

    for (unsigned long i = 0; i < framesPerBuffer; i++)
    {
        int activeVoices = synth_getNumActiveVoices(synth);
        float sample = synth_tick(synth);

        // Prevent clipping
        if (activeVoices > 0)
        {
            sample /= activeVoices;
        }

        *out++ = sample;
    }

    return paContinue;
}

/**
 * Print a PortAudio error when an operation fails.
 *
 * @param operation Name of the operation being checked.
 * @param err PortAudio status code.
 * @return Zero on success or one on failure.
 */
static int report_audio_error(const char *operation, PaError err)
{
    if (err == paNoError) {
        return 0;
    }
    fprintf(stderr, "%s: %s\n", operation, Pa_GetErrorText(err));
    return 1;
}

/**
 * Start the synth, audio stream, and MIDI worker, then wait for Enter or end of input.
 *
 * Join the MIDI worker and close the audio stream before freeing the synth.
 *
 * @return EXIT_SUCCESS after a clean shutdown or EXIT_FAILURE if an operation fails.
 */
int main(void)
{
    LEAF leaf;
    char mem[MEM_SIZE];
    LEAF_init(&leaf, SAMPLE_RATE, mem, MEM_SIZE, &randomNumber);
    SineSynth *synth = synth_init(&leaf, SAMPLE_RATE);
    if (synth == NULL) {
        fprintf(stderr, "Could not allocate synth.\n");
        return EXIT_FAILURE;
    }

    int failed = 1;
    AudioData audio_data = {.synth = synth};
    midi_queue_init(&audio_data.queue);
    MidiThreadData midi_data;
    if (midi_init(&midi_data, &audio_data.queue) < 0) {
        goto free_synth;
    }

    if (report_audio_error("Initializing PortAudio", Pa_Initialize())) {
        goto close_midi;
    }

    PaStream *stream;
    PaError err = Pa_OpenDefaultStream(&stream, 0, 1, paFloat32, SAMPLE_RATE,
                                       AUDIO_BUFFER_SIZE, audioCallback, &audio_data);
    if (report_audio_error("Opening audio stream", err)) {
        goto terminate_audio;
    }

    if (report_audio_error("Starting audio stream", Pa_StartStream(stream))) {
        goto close_stream;
    }

    pthread_t midi_thread;
    int thread_error = pthread_create(&midi_thread, NULL, midi_thread_func, &midi_data);
    if (thread_error != 0) {
        fprintf(stderr, "Creating MIDI thread: %s\n", strerror(thread_error));
        goto stop_audio;
    }

    printf("Playing sound. Press Enter to stop.\n");
    getchar();

    atomic_store_explicit(&midi_data.stop_requested, true, memory_order_relaxed);
    void *midi_result;
    thread_error = pthread_join(midi_thread, &midi_result);
    if (thread_error != 0) {
        fprintf(stderr, "Joining MIDI thread: %s\n", strerror(thread_error));
        // Its resources may still be in use, so let the process reclaim them.
        return EXIT_FAILURE;
    }
    failed = midi_result != NULL;

stop_audio:
    failed |= report_audio_error("Stopping audio stream", Pa_StopStream(stream));
close_stream:
    failed |= report_audio_error("Closing audio stream", Pa_CloseStream(stream));
terminate_audio:
    failed |= report_audio_error("Terminating PortAudio", Pa_Terminate());
close_midi:
    err = snd_seq_close(midi_data.seq_handle);
    if (err < 0) {
        fprintf(stderr, "Closing MIDI sequencer: %s\n", snd_strerror(err));
        failed = 1;
    }
free_synth:
    synth_free(synth);
    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}

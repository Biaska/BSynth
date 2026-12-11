# BSynth project context

Last reviewed: 2026-12-10. This is a snapshot of the source files reviewed, not a claim that the program builds or runs on the current machine.

## Goal and current state

BSynth is a small software synthesizer intended for Linux on a Raspberry Pi. A USB MIDI controller supplies notes, LEAF supplies oscillators and voice allocation, and PortAudio writes mono audio. The connected application currently uses eight sine voices. The README lists more waveforms, effects, and MIDI recording as future work.

The repository contains a newer `synth.c`/`synth.h` experiment for sine, square, and saw oscillators. `main` still uses `sineSynth.c`/`sineSynth.h`; the newer files are unfinished and unsafe to substitute as written.

## Data flow

```text
USB MIDI device -> ALSA sequencer -> midiThread.c -> synth_noteOn / synth_noteOff
                                                   |
                                                   v
                                       LEAF tSimplePoly + tCycle voices
                                                   |
                                                   v
output device <- mono float samples <- synth_tick <- PortAudio callback
```

`sineSynthesizer.c` initializes a 500,000-byte LEAF memory pool, the sine synth, an ALSA sequencer connection, a POSIX MIDI thread, and a PortAudio output stream. PortAudio requests 128-frame buffers at 48 kHz. The callback mixes the active voices and divides by the reported active-voice count. The program waits for Enter, then stops audio.

`sineSynth.c` owns the synth functions. `tSimplePoly` assigns MIDI notes to up to eight voices; each voice has a LEAF `tCycle` sine oscillator. Note-on converts MIDI pitch to hertz and sets oscillator frequency. The oscillator handles currently live in a file-global array, so multiple `SineSynth` instances would share them. The `sampleRate` argument to `synth_init` is currently unused.

## Repository map

| Path | Purpose |
| --- | --- |
| `README.md` | Project goal and planned features; setup instructions are incomplete. |
| `bsynth/src/sineSynthesizer.c` | Current entry point and PortAudio callback. |
| `bsynth/src/sineSynth.[ch]` | Current sine synth and LEAF voice allocation. |
| `bsynth/src/midiThread.[ch]` | ALSA port scan, subscriptions, and MIDI event loop. |
| `bsynth/src/synth.[ch]` | Unfinished multiple-waveform design; not linked into the current application. |
| `bsynth/src/midi.c` | Earlier standalone MIDI exploration with its own `main`. |
| `bsynth/src/leaf/` | Bundled LEAF DSP source, headers, tests, and its Linux Makefile. |
| `bsynth/src/sineSynthesizer` | Existing binary artifact; do not treat it as proof the source currently builds. |

## Technologies and build shape

- C application using GCC-style compilation, POSIX threads, ALSA sequencer MIDI, PortAudio output, and the bundled LEAF DSP library. LEAF also contains C++ test sources, which are separate from the application.
- There is no top-level application Makefile or CMake target. A sample GCC link command is in `sineSynthesizer.c`; LEAF has its own `bsynth/src/leaf/Makefile` for `libleaf.a`.
- The LEAF Makefile uses `vpath`, so its `leaf.c` entry can resolve to `Src/leaf.c`. The file's location alone is not a Makefile defect.
- Linux development headers/libraries for ALSA and PortAudio and a C toolchain are needed to build. A clean Linux build and a run with MIDI/audio devices have not been verified in this review.

## Known issues, in priority order

1. **Thread ownership:** The MIDI thread mutates `tSimplePoly` and oscillator state while the PortAudio callback reads and ticks the same state. This is a C data race. Prefer a bounded MIDI event queue, with the audio callback as the only thread that changes synth state. Do not solve this by blocking the audio callback on a mutex.
2. **Invalid note-off index:** In `sineSynth.c`, `tSimplePoly_noteOff` can return `-1` when LEAF recovers a stolen note; the code then indexes `oscillators[-1]`. The draft `synth.c` has the same unchecked-index problem. Check the result and handle retuning on voice recovery.
3. **Uninitialized MIDI port:** `MidiThreadData.local_port` is read by the MIDI thread but is never set in `main`. MIDI initialization should return both the sequencer handle and local port number.
4. **Incomplete hot plug:** The code handles ALSA client/port start events but does not subscribe to the ALSA system announce port. New ports also need capability checks before subscription.
5. **Shutdown and errors:** The MIDI thread has an endless blocking loop; `main` does not stop or join it or close the ALSA handle before freeing the synth. Startup error paths also skip cleanup.
6. **Sound and gain:** There is no amplitude envelope or velocity scaling, so note edges can click. Gain is divided by LEAF's note-stack count, which may differ from the number of rendered voices during stealing; abrupt changes can cause audible jumps.
7. **Draft synth safety:** `synth.c` stores addresses of loop-local oscillator handles, casts incompatible function pointer types, and does not free existing oscillators when changing type. It needs redesign before integration.
8. **Extensibility:** Sine oscillator handles are global, constants such as voice count are duplicated, and the current sine-only function pointers add little value. Put per-voice state and configuration inside a synth instance before adding effects or waveform selection.

## Suggested next sequence

1. Add a reproducible top-level Linux build and a small non-hardware synth test harness.
2. Fix note-off bounds, MIDI port initialization, and orderly startup/shutdown.
3. Give the audio thread sole ownership of synth state via a bounded MIDI event queue.
4. Add per-voice envelopes, velocity gain, and an explicit mix gain policy.
5. Rework waveform selection using correctly typed LEAF handles; then add effects and more parameters.

Keep this document aligned with the source as those steps land. Record build commands and actual test results once a Linux environment is available.

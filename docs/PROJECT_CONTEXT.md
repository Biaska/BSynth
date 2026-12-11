# BSynth project context

Last reviewed: 2026-12-10. The build and hardware-free test described below were verified on Linux.

## Goal and current state

BSynth is a small software synthesizer intended for Linux on a Raspberry Pi. A USB MIDI controller supplies notes, LEAF supplies oscillators and voice allocation, and PortAudio writes mono audio. The connected application currently uses eight sine voices. The README lists more waveforms, effects, and MIDI recording as future work.

The repository contains a newer `synth.c`/`synth.h` experiment for sine, square, and saw oscillators. `main` still uses `sineSynth.c`/`sineSynth.h`; the newer files are unfinished and unsafe to substitute as written.

## Data flow

```text
USB MIDI device -> ALSA sequencer -> MIDI worker -> bounded MIDI note queue
                                                            |
                                                            v
output device <- mono float samples <- PortAudio callback -> LEAF voices
```

`sineSynthesizer.c` initializes a 500,000-byte LEAF memory pool, the sine synth, an ALSA sequencer connection, a POSIX MIDI thread, and a PortAudio output stream. PortAudio requests 128-frame buffers at 48 kHz. The callback mixes the active voices and divides by the reported active-voice count. The main thread owns resource setup and teardown. MIDI initialization stores the ALSA sequencer handle and the local input port together, subscribes to system port announcements, and scans for existing MIDI sources. The MIDI worker starts after the audio stream is ready. It reads ALSA in nonblocking mode and polls for up to 50 ms when idle so it can check the stop request even without MIDI traffic. Enter or end of input initiates shutdown. Main requests a MIDI stop and joins the worker, stops and closes audio, closes the sequencer, then frees the synth. Startup failures release the resources acquired before the failure.

During playback the PortAudio callback is the sole owner of synth state. The MIDI worker translates ALSA note events into a single-producer, single-consumer queue with 256 slots and lock-free C11 atomics. Note-off and note-on with zero velocity both enter the queue with zero velocity. At the start of each buffer the callback takes a FIFO snapshot and applies those events before rendering samples. If the queue overflows or ALSA reports an input overrun, the producer drops note events until the callback discards the pending batch and releases all notes, including stolen notes. Held keys may need to be played again after this reset.

`sineSynth.c` owns the synth functions. `tSimplePoly` assigns MIDI notes to up to eight voices; each voice has a LEAF `tCycle` sine oscillator. Note-on converts MIDI pitch to hertz and sets oscillator frequency. The oscillator handles currently live in a file-global array, so multiple `SineSynth` instances would share them. The `sampleRate` argument to `synth_init` is currently unused.

## Repository map

| Path | Purpose |
| --- | --- |
| `README.md` | Project goal and planned features; setup instructions are incomplete. |
| `bsynth/src/sineSynthesizer.c` | Current entry point and PortAudio callback. |
| `bsynth/src/sineSynth.[ch]` | Current sine synth and LEAF voice allocation. |
| `bsynth/src/midiThread.[ch]` | ALSA port scan, subscriptions, and MIDI event production. |
| `bsynth/src/midiQueue.[ch]` | Bounded note queue from the MIDI worker to the audio callback. |
| `bsynth/src/synth.[ch]` | Unfinished multiple-waveform design; not linked into the current application. |
| `bsynth/src/midi.c` | Earlier standalone MIDI exploration with its own `main`. |
| `bsynth/src/leaf/` | Bundled LEAF DSP source, headers, tests, and its Linux Makefile. |
| `bsynth/src/sineSynthesizer` | Existing binary artifact; do not treat it as proof the source currently builds. |

## Technologies and build shape

- C application using GCC-style compilation, POSIX threads, ALSA sequencer MIDI, PortAudio output, and the bundled LEAF DSP library. LEAF also contains C++ test sources, which are separate from the application.
- Run `make` from the repository root to build `build/sineSynthesizer` and `make test` to run the voice-stealing and MIDI queue regressions. The root Makefile uses the bundled LEAF Makefile and places generated files under `build/`.
- The LEAF Makefile uses `vpath`, so its `leaf.c` entry can resolve to `Src/leaf.c`. The file's location alone is not a Makefile defect.
- The application build needs a C toolchain, GNU Make, and ALSA and PortAudio development headers and libraries. The test needs GNU Make and a C toolchain. The application linked and both regressions passed on Linux. A hardware-free callback check also verified overflow silence and resumed note input. This environment has no `/dev/snd`, so it can exercise the ALSA-open failure path. Controller discovery, hot plug, and normal audio shutdown on a Raspberry Pi remain unverified.

## Known issues, in priority order

1. **Sound and gain:** There is no amplitude envelope or velocity scaling, so note edges can click. Gain is divided by LEAF's note-stack count capped at the configured voice limit. Abrupt changes can cause audible jumps.
2. **Draft synth safety:** `synth.c` stores addresses of loop-local oscillator handles, casts incompatible function pointer types, does not free existing oscillators when changing type, and indexes oscillator handles with an unchecked note-off result. It needs redesign before integration.
3. **Extensibility:** Sine oscillator handles are global, constants such as voice count are duplicated, and the current sine-only function pointers add little value. Put per-voice state and configuration inside a synth instance before adding effects or waveform selection.

## Suggested next sequence

The current sine synth checks LEAF voice indices and retunes recovered notes. The regression fills eight voices, forces a steal, and checks that releasing the ninth note restores the original voice at 440 Hz.

1. Add per-voice envelopes, velocity gain, and an explicit mix gain policy.
2. Rework waveform selection using correctly typed LEAF handles; then add effects and more parameters.

Keep this document aligned with the source as those steps land. Record build commands and actual test results once a Linux environment is available.

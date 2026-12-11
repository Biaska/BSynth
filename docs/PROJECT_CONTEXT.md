# BSynth project context

Last reviewed: 2026-12-10. The build and hardware-free test described below were verified on Linux.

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

`sineSynthesizer.c` initializes a 500,000-byte LEAF memory pool, the sine synth, an ALSA sequencer connection, a POSIX MIDI thread, and a PortAudio output stream. PortAudio requests 128-frame buffers at 48 kHz. The callback mixes the active voices and divides by the reported active-voice count. The main thread owns resource setup and teardown. MIDI initialization stores the ALSA sequencer handle and the local input port together, subscribes to system port announcements, and scans for existing MIDI sources. The MIDI worker starts after the audio stream is ready. It reads ALSA in nonblocking mode and polls for up to 50 ms when idle so it can check the stop request even without MIDI traffic. Enter or end of input initiates shutdown. Main requests a MIDI stop and joins the worker, stops and closes audio, closes the sequencer, then frees the synth. Startup failures release the resources acquired before the failure.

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
- Run `make` from the repository root to build `build/sineSynthesizer` and `make test` to run the voice-stealing regression. The root Makefile uses the bundled LEAF Makefile and places generated files under `build/`.
- The LEAF Makefile uses `vpath`, so its `leaf.c` entry can resolve to `Src/leaf.c`. The file's location alone is not a Makefile defect.
- The application build needs a C toolchain, GNU Make, and ALSA and PortAudio development headers and libraries. The test needs GNU Make and a C toolchain. The application linked and the voice-stealing test passed on Linux. This environment has no `/dev/snd`, so it can exercise the ALSA-open failure path. Controller discovery, hot plug, and normal audio shutdown on a Raspberry Pi remain unverified.

## Known issues, in priority order

1. **Thread ownership:** The MIDI thread mutates `tSimplePoly` and oscillator state while the PortAudio callback reads and ticks the same state. This is a C data race. Prefer a bounded MIDI event queue, with the audio callback as the only thread that changes synth state. Do not solve this by blocking the audio callback on a mutex.
2. **Sound and gain:** There is no amplitude envelope or velocity scaling, so note edges can click. Gain is divided by LEAF's note-stack count, which may differ from the number of rendered voices during stealing; abrupt changes can cause audible jumps.
3. **Draft synth safety:** `synth.c` stores addresses of loop-local oscillator handles, casts incompatible function pointer types, does not free existing oscillators when changing type, and indexes oscillator handles with an unchecked note-off result. It needs redesign before integration.
4. **Extensibility:** Sine oscillator handles are global, constants such as voice count are duplicated, and the current sine-only function pointers add little value. Put per-voice state and configuration inside a synth instance before adding effects or waveform selection.

## Suggested next sequence

The current sine synth checks LEAF voice indices and retunes recovered notes. The regression fills eight voices, forces a steal, and checks that releasing the ninth note restores the original voice at 440 Hz.

1. Give the audio thread sole ownership of synth state via a bounded MIDI event queue.
2. Add per-voice envelopes, velocity gain, and an explicit mix gain policy.
3. Rework waveform selection using correctly typed LEAF handles; then add effects and more parameters.

Keep this document aligned with the source as those steps land. Record build commands and actual test results once a Linux environment is available.

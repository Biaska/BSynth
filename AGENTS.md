# BSynth agent notes

Read [docs/PROJECT_CONTEXT.md](docs/PROJECT_CONTEXT.md) before changing the audio or MIDI code. It records the current architecture, known defects, and next steps.

- The intended target is Linux on a Raspberry Pi. The application is C; `bsynth/src/leaf/` is a bundled third-party DSP library.
- `bsynth/src/sineSynthesizer.c`, `sineSynth.c`, and `midiThread.c` form the current application. `synth.c` is unfinished and is not used by `main`.
- Keep the PortAudio callback bounded: no allocation, blocking I/O, logging, or locks. Prefer passing MIDI events to the audio thread so one thread owns synth state.
- Check LEAF voice indices before indexing oscillator arrays, including after note-off and voice stealing.
- Build and test on Linux when possible. If the required environment is unavailable, state what was checked and what remains unverified.
- Keep this file short; update the project context document when architecture or known issues change.

# Clock drift

The clock of the audio source and the clock of the output are never exactly the same. The difference is corrected here, in the buffer of the node (`core/stream_buffer.hpp`), and not in the DSP library, which stays deterministic.

- `push()` takes frames as they arrive; `pop()` is called by the clock of the output and returns audio at the nominal rate of the source (44.1, 48, 88.2 or 96 kHz).
- The fill right after each arrival is compared with a target (60 ms). A slow proportional and integral loop reads the buffer a little faster or slower, at most 500 ppm by default.
- A windowed-sinc interpolator does the reading, flat up to 15 kHz.
- While the buffer fills, and after it runs dry, it gives silence and counts it. Audio that does not fit is dropped and counted.
- The values are in `StreamBufferConfig`. The object is not thread safe: the caller protects `push()` against `pop()`.

## Simulated figures

Evidence level: **simulation on a PC** (`tests/test_stream_buffer.cpp`): packets of 10 ms with up to 5 ms of jitter, output in blocks of 64 frames, 600 s.

- Drifts from -200 to +300 ppm: over the last 100 s the mean correction is within 1 ppm of the drift and moves less than 40 ppm around it, with no underrun and nothing dropped.
- Reading error while correcting, 100 Hz to 15 kHz: below -92 dB of the tone.

Not tried on hardware. The buffer is not yet connected to a network receiver or to the MPX generator.

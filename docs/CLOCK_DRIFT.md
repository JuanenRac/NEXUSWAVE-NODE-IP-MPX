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

## Network input

`core/network_input.hpp` sits in front of the buffer. The decoder of the wire format, `core/rtp_receiver.hpp` (RTP, RFC 3550, with linear audio L16 and L24 as in RFC 3551 and RFC 3190), hands it each packet with the position of its first frame in the stream, counted in frames at the nominal rate of the source.

- A gap of up to 200 ms between packets is filled with silence, so the buffer keeps the place of the lost audio and the fill does not sag. A longer gap is taken as a restart of the stream: nothing is inserted and the stream is followed from the new position.
- A packet that arrives after its place has passed, or twice, is dropped; a packet that overlaps the one before adds only the frames that are new. The position wraps around at 2^32 frames.
- `BufferedAudioSource` reads the buffer as the audio source of the MPX generator. It never blocks: it returns the frames that are ready and the generator takes the rest as silence. It is written against the interface of the DSP library, which the firmware supplies as `AudioSource` and `StereoFrame`.
- Counters: packets, lost frames, late packets, overlapping frames and restarts.

Simulated figures (`tests/test_network_input.cpp`): a source 200 ppm fast, 5 ms of jitter and one packet in fifty lost, over 400 s. The correction stays within 20 ppm of the drift over the last 100 s, with no underrun and nothing dropped, and the frames concealed are exactly those that went missing.

`core/audio_chain.hpp` joins the receiver, the input, the buffer, the rate conversion and the MPX generator, and `core/udp_input.hpp` hands it the datagrams of a UDP socket (settings in `config/audio_input.conf`; off by default). `tests/test_audio_chain.cpp` measures the tone and the pilot in the composite, with the packets handed over directly and through a socket on the loopback.

Reordering, two network paths and parity repair stand in front of this: see [ROBUSTNESS.md](ROBUSTNESS.md).

Not tried on hardware. The RTP packets in the tests are synthetic, the firmware starts the chain but has no analog output and RTP carries no authentication.

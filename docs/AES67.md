# Audio over RTP in the form of AES67: the receiver of this node

The receiver is portable C++17 (`core/`), the same in the firmware for the ESP32-P4 and in `tools/mpx_chain.cpp` on a computer. **Evidence: simulator** (host tests and the loopback). Not run on a board, not tried with AES67 equipment, not certified.

## Switches (`config/audio_input.conf`)

| Key | As delivered | What it does |
|---|---|---|
| `udp_listen` | off | opens the audio port |
| `multicast` | off | joins `udp_group` (and `udp_group_b`), groups of 239.0.0.0/8 |
| `jitter_stats` | on | measures the jitter of the arrivals; changes nothing of the audio |
| `reorder_wait_ms` | 0 (off) | waits for missing packets and puts late ones back in order |
| `path_b` | off | a second path with the same stream |
| `fec` | off | repair with the parity packets of this project (not the one of any standard) |
| `max_gap_ms` | 200 | gaps filled with silence; 0: none |

On the chip the file is built into the image: only listening can be switched on in a built image (setting `audio_listen`). The other switches need a new build; the web panel does not have them yet.

## Covered

RTP with L16 and L24, dynamic payload type, 1 to 8 channels (the first two are played), 44100, 48000, 88200 or 96000 Hz, any packet time, unicast or multicast, SDP reading, silence for lost packets, reordering and duplicates, drift of the clock of the sender followed by resampling (up to 500 ppm), counts of loss, reordering, duplicates and jitter.

## Not covered

PTP (IEEE 1588): the clock reference of a description is reported and not followed, so there is no alignment with other equipment and no fixed link offset. Also RTCP, SAP discovery, SIP, sending, and ST 2022-7 as a standard. The jitter includes up to one block (10 ms) added by reading the socket once per block.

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
| `rtcp` | off | takes sender reports on the port above the audio and answers with receiver reports every 5 s |
| `ptp`, `ptp_domain` | off, 0 | follows a PTPv2 grandmaster in software |
| `link_offset_ms` | 0 (off) | plays each packet this long after its timestamp (needs `ptp`) |
| `sap`, `sap_session` | off, empty | takes the description announced with this session name (needs `multicast`) |

On the chip the file is built into the image, and the settings of the node change it without a new build. They are on the serial port and in the web panel, empty as delivered (the image decides), and are read when the node starts:

| Setting of the node | Value | Key of the file |
|---|---|---|
| `audio_listen` | `0`, `1` | `udp_listen` |
| `audio_multicast`, `audio_group` | `0`/`1`, a group | `multicast`, `udp_group` |
| `audio_redundancy`, `audio_group_b` | `0`/`1`, a group | `path_b`, `udp_group_b` (the repair stage gets a 20 ms wait when none is set) |
| `audio_rtcp` | `0`, `1` | `rtcp` |
| `audio_ptp`, `audio_ptp_domain` | `0`/`1`, 0 to 127 | `ptp`, `ptp_domain` |
| `audio_link_offset_ms` | a number | `link_offset_ms` |
| `audio_sap`, `audio_sap_session` | `0`/`1`, a name | `sap`, `sap_session` |
| `audio_jitter_stats` | `0`, `1` | `jitter_stats` |

A combination that is not valid is refused as a whole and the image settings stay; the log says so. The Studio and the apps use these names.

## Clock, delay, reports, announcements, two paths

* **PTP** (`core/ptp.hpp`): follower only, two-step or one-step Sync and end-to-end delay, timestamps taken by the program. Accuracy from tens of microseconds to some milliseconds, never that of hardware timestamping; it is not a certified profile and does not replace a PTP grandmaster. It was tried on a computer against the leader of NEXUSWAVE-TOOLS over the loopback.
* **Link offset**: with a locked clock and a sender whose timestamps are that clock (`mediaclk:direct=0`), the audio held follows the offset. The precision is one block, about 10 ms: it is not sample accurate alignment between receivers.
* **RTCP** (`core/rtcp.hpp`): receiver reports with loss, highest sequence number and jitter.
* **SAP** (`core/sap.hpp`): only the session named in `sap_session` is taken.
* **Two paths**: both descriptions of `a=group:DUP` are taken, the idea of ST 2022-7; not tried against equipment that follows it.
* **Clipped samples**: when the buffer ran dry, audio stopped and started again at full level and the pre-emphasis turned that step into a peak. The buffer now fades out and in over 1 ms, which in simulation leaves far fewer clipped samples, not none. A sender that stalls still makes gaps.

## Covered

RTP with L16 and L24, dynamic payload type, 1 to 8 channels (the first two are played), 44100, 48000, 88200 or 96000 Hz, any packet time, unicast or multicast, SDP reading, silence for lost packets, reordering and duplicates, drift of the clock of the sender followed by resampling (up to 500 ppm), counts of loss, reordering, duplicates and jitter.

## Not covered

Hardware timestamping of PTP and the profiles of AES67 and ST 2059, sample accurate alignment between receivers, SIP, sending, ST 2022-7 as a standard, and authentication of anything that comes from the network. None of the new parts has run on a board. The jitter includes up to one block (10 ms) added by reading the socket once per block.

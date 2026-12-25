# Robustness of the audio over IP

What stands between the sockets and the decoder of RTP audio: `core/stream_protection.hpp`. It is **off by default** (`reorder_wait_ms = 0`). The settings are in `config/audio_input.conf`.

## What it does

- **Jitter and reordering.** Jitter is absorbed by the audio buffer (`target_ms`, see [CLOCK_DRIFT.md](CLOCK_DRIFT.md)). A packet in order goes on at once, so nothing is added to the delay. When one is missing, the later ones wait at most `reorder_wait_ms`, then it is counted as lost and its place is filled with silence.
- **Duplicates.** A packet that comes twice is used once.
- **Two paths** (`path_b = on`). The sender sends the same packets (same source identifier, numbering and timestamps) to two ports. The first copy wins, so the loss of one path is not heard. A path silent for `path_timeout_ms` is reported as down. `reorder_wait_ms` has to cover the difference of delay between the paths.
- **Forward error correction** (`fec = on`). Parity packets rebuild one missing packet of their group. A group is a row of consecutive packets (against single losses) or a column, every L-th packet (against bursts of up to L); both together repair more. `reorder_wait_ms` has to cover the time until the parity packet arrives: the length of the group times the duration of a packet, plus jitter.

`reorder_wait_ms` must be smaller than `target_ms`, or the audio buffer would run dry while waiting.

## Format of the parity packets

A format of this project: it is **not** RFC 5109 nor SMPTE 2022-1, and no third-party sender produces it. The reference sender is in NEXUSWAVE-NETWORK. A parity packet is an RTP packet with its own payload type (`fec_payload_type`, 97) and its own numbering, and the source identifier of the audio. Its payload, big-endian:

| Bytes | Field |
|---|---|
| 0-1 | first sequence number protected |
| 2 | step between protected packets |
| 3 | number of protected packets, 2 or more |
| 4-5 | XOR of their payload lengths |
| 6-7 | zero |
| 8-11 | XOR of their timestamps |
| 12- | XOR of their payloads, shorter ones padded with zeros |

A group must be narrower than `window_packets`.

## Addresses

The node listens on loopback, private (10/8, 172.16/12, 192.168/16) or link-local addresses; `0.0.0.0` only with `udp_any_interface = on`. Public, multicast and broadcast addresses and ports below 1024 are refused, and datagrams from senders without a local address are dropped. `udp_source` limits the sender to one address. RTP carries no authentication or encryption, and a sender address can be forged: use a network that is trusted. Multicast is not supported.

## Measured in simulation

Evidence level: **simulation on a PC** (`tests/test_impairments.cpp`, seeded, the same result on every run). 300 s of 5 ms packets of L24 stereo at 48 kHz; base delay 2 ms plus up to 2 ms of jitter unless said. No socket and no real network.

| Scenario | Wait / target (ms) | Lost after protection | Packets rebuilt | Mean correction over the last 100 s (ppm) |
|---|---|---|---|---|
| clean, sender +100 ppm | off / 60 | 0 % | 0 | 100.1 |
| 2 % reordered (+12 ms), 2 % duplicated, sender -100 ppm | 30 / 60 | 0 % | 0 | -100.7 |
| 1 % loss | off / 60 | 1.030 % | 0 | 100.5 |
| 1 % loss, row parity of 5 | 40 / 60 | 0.065 % | 564 | 100.4 |
| 1 % loss in bursts of 4, column parity 5 x 5 (sender +100 ppm) | 150 / 180 | 0.190 % | 538 | 103.1 |
| two paths, 2 % loss each, sender -50 ppm | 30 / 60 | 0.050 % | 0 | -50.0 |
| two paths, one dies at 100 s, sender +50 ppm | 30 / 60 | 0 % | 0 | 50.1 |
| two paths, 2 % loss, 2 % reordered, 1 % duplicated, 8 ms jitter, row parity of 5, sender +200 ppm | 45 / 80 | 0 % | 637 | 200.1 |

In all of them the buffer never ran dry or overflowed and every delivered and rebuilt payload was byte for byte the one sent. The correction of a single instant moves around its mean (up to about 150 ppm with this jitter, about 400 ppm with the long waits of the column parity).

## Limits

- Not tried on a board or on a real network. Whether the chip keeps real time with two paths is not known.
- A packet that comes before the first one received is dropped.
- A jump of the numbering larger than the window restarts the stream when a second packet confirms it; the first is lost.
- The state of the two paths goes out in the readings of the node (`path_a_up`, `path_b_up`, `path_a_missed`, `path_b_missed`, `path_differential_ms` of `audio.mpx.status`, off by default with the readings), and `sync_error_us` while it plays by the common clock. The missed packets are counted as they leave the window, so they are a window behind.

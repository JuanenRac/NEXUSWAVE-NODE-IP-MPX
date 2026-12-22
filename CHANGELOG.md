# Changelog

## [Unreleased]

### Added

- Status of the audio chain that the node would publish (`core/chain_status.hpp`): the fields of the chain status of the server contract (level in dBFS, clock drift in ppm, RTP received, lost and reordered, peak limiter enabled and active, RDS programme identification and name), a check that refuses what the contract would refuse, its JSON text written without the locale, and `make_chain_status`, which fills it from the RTP counters, the speed correction of the stream buffer and the state of the limiter. Checked on a PC against a copy of the server schema kept in `tests/contract` with its digest (`tests/test_chain_status.cpp`, `tests/test_chain_contract.py`). No message is sent yet: the status is not connected to MQTT.
- The decoder of the RTP packets that carry the audio (`core/rtp_receiver.hpp`): it checks the version, the padding and the extension, skips the list of sources, accepts one payload type with L16 or L24 (big-endian, one or two channels), follows the sequence number extended to 32 bits across its wrap-around to count loss, reordering and duplicates, hands the timestamp as the position of each packet to the audio input from the network, and keeps the first source unless told to follow a new one. Tried only with synthetic packets (loss, reordering, duplicates, sequence and timestamp wrap-around) in simulation on a PC; no socket yet.
- The audio library is carried as a copy with a lock: `core/dsp/` holds the headers of NEXUSWAVE-AUDIO-DSP and `audio_dsp.lock` records its version and the digest of each file. `tools/sync_audio_dsp.py` refreshes the copy (`--check` compares it with the library, `--verify` compares it with the lock) and a test fails when the copy was edited by hand.
- The audio input from the network: packets are put in order by their position in the stream, a missing stretch of up to 200 ms is replaced by silence, late and repeated packets are dropped, and an audio source with the interface of the MPX generator reads from the buffer. Tried only with synthetic packets in simulation on a PC (`docs/CLOCK_DRIFT.md`).
- A buffer of the received audio that follows the drift between the clock of the source and the clock of the output, tried only in simulation on a PC (`docs/CLOCK_DRIFT.md`).

### Changed

- The banner has the same composition as in the sister ecosystem: the emblem on the left, the name, the group and the technologies.
- The project manifest states its level of evidence (`evidence`: `simulator`, the clock drift correction has been tried only in simulation on a PC; nothing has been tried on real hardware) and whether the repository depends on hardware (`hardware_bound`: `true`).

### Changed

- The name and e-mail of the author are now in the file headers and in an author section of the README in the eight languages.
- The shared validator requires `evidence` and `hardware_bound` in the project manifest.
- The workflows use the newer pinned versions of the actions they call.

## [0.0.1]

- Repository skeleton: manifest, documentation in eight languages, shared checks and CI.
- IP audio to stereo MPX and RDS node: first minimal structure with its tests.

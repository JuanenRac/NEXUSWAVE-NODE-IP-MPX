# Changelog

## [Unreleased]

### Added

- The audio input from the network: packets are put in order by their position in the stream, a missing stretch of up to 200 ms is replaced by silence, late and repeated packets are dropped, and an audio source with the interface of the MPX generator reads from the buffer. Tried only with synthetic packets in simulation on a PC (`docs/CLOCK_DRIFT.md`); no wire format or socket yet.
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

# Changelog

## [Unreleased]

### Added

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

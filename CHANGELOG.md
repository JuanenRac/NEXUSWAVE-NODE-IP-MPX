# Changelog

## [Unreleased]

- Network audio with a link offset: the node now plays each sample at its moment of the PTP clock, so that all the receivers of a stream are in step whatever their network delay, packet time or moment of rendering, and follows its output clock the same way. New key `link_align` (on; off keeps the earlier behaviour of holding the amount of audio). In simulation the difference between four receivers went from 7 ms to 0.03 ms. Not tried on a board or with a PTP grandmaster.
- Two network paths: only the copy that is used steers the link offset (the slower path used to pull it), and the node counts for each path the packets it never brought and how long it arrived after the other.
- Readings of the node: `sync_error_us`, `path_a_up`, `path_b_up`, `path_a_missed`, `path_b_missed` and `path_differential_ms` in `audio.mpx.status`.
- Test of receivers on a common clock with loss, reordering, two paths and one of them cut (`tests/test_sync.cpp`).
- Common base copied from NEXUSWAVE-FIRMWARE: the node has the settings `power_fallback` and `power_fallback_delay_s` (used by a node that controls a transmitter) and the web panel has their texts in eight languages. Host tests only.
- The locked copy of NEXUSWAVE-AUDIO-DSP is refreshed: the audio low-pass filter and the composite clipper use less processor time with the same output, bit for bit (checked on a PC).

## [0.0.6] - Network audio switches, traffic messages and emergency warnings

- The locked copy of NEXUSWAVE-AUDIO-DSP is refreshed: an emergency alarm or test ends by itself after `ews_max_min` minutes of RDS on air (30 as delivered, 0 sets no limit). Tried on a PC only.

- Traffic messages (TMC) and emergency warnings (EWS): the locked copy of NEXUSWAVE-AUDIO-DSP is refreshed, so the RDS settings sent to the node or the chain take their keys; both off as delivered, and a restart never brings a warning back. Tried on a PC only, with no receiver.

- Common base copied from NEXUSWAVE-FIRMWARE: the settings of the web panel are grouped by area (the audio on the network among them) with names in eight languages, and everything that is on or off is chosen from a list. Tried on a PC, not on a board.
- Common base updated to the one of the other nodes: the web panel also switches the simulation and shows lists of names as they are sent.

## [0.0.5] - AES67 and a new broker port for the FM chain

- `deploy/install_chain.py --link-studio`: its broker now listens on 127.0.0.1:18885 (18883 is used by other software that may share the computer), and nothing is changed when the port is taken. A link made by an earlier version is moved to the new port.
- README (eight languages): the sections on what the repository does today and the number of automated tests are up to date.
- CI: a push starts the workflows only on `main`, so a pull request is no longer checked twice.
- Network audio input: a PTPv2 follower in software, a link offset, RTCP receiver reports, announced descriptions (SAP), two paths of a duplicated stream, and switches for all of them in the serial port and the web panel (empty as delivered). Fades of 1 ms when the buffer runs dry or starts again, which leaves far fewer clipped samples at those points (in simulation; not none). Software timestamps: not the accuracy of hardware PTP. Host tests and the loopback only, not on a board or with AES67 equipment.
- Firmware base updated: readings and alarms of the node over MQTT and in the web panel (see NEXUSWAVE-FIRMWARE).
- Network audio input, toward AES67 (without PTP): multicast groups of 239.0.0.0/8 (switch `multicast`, off), a reader of SDP descriptions (`mpx_chain --sdp`), streams of up to 8 channels of which the first two are played, and the interarrival jitter of the arrivals (switch `jitter_stats`). Tried on the loopback and in host tests, not with AES67 equipment or on a board.
- Firmware: room for 64 waiting datagrams and 128 read per block, so that packets of 1 ms or less are not dropped, and the audio port is tried again when the network is not up yet. Not run on a board.

## [0.0.4] - Whole FM chain on a computer and level meters

- Level meters of the simulated chain: while linked to the server it publishes its status every `meters_ms` marked as simulated, with peak and RMS of the input left and right, silence, clipped samples, and the deviation, pilot and RDS read back from the composite by a locked copy of the analyser of NEXUSWAVE-NODE-MONITOR. The journal shows the input levels. Contract copy updated.
- The node and the chain on a computer take the order `rds.apply` of NEXUSWAVE-STUDIO: the RDS settings are checked with the rules of the DSP library, put in use in the modulator and kept for the next start (the settings store on the chip, a file on a computer). Tried with host tests and a double of the client and of the broker; not on a board.
- The modulator is given the time only from a synchronised clock, so the clock time group (4A) goes on air only then; the chain has the key `rds_clock`.
- `deploy/install_chain.py`: the service is left stopped and does not start with the computer; `--check` also answers for a stopped one. `--link-studio` runs a broker of its own on the loopback and sets NEXUSWAVE-SERVER to it when it has none, and `--unlink-studio` undoes it.
- The copy of NEXUSWAVE-AUDIO-DSP is refreshed to its single RDS engine: groups 14A and 14B, scrolling name, and RadioText in every second group when there is no other network to announce. The status of the chain says the programme identification and name in use.
- The whole chain can be run on a computer or a compute module (`tools/mpx_chain.cpp`): a tone, a WAV or raw audio file or an RTP stream, the audio processor, stereo and RDS, and the composite to the standard output, a file or a 192 kHz sound device. `deploy/install_chain.py` installs it as a service with NEXUSWAVE-NODE-MONITOR measuring it. No output is used as delivered, everything it reports is marked as simulated, and no transmitter is involved. Tried in simulation on a PC; not on a compute module or with a sound device. See `docs/CHAIN.md`.
- The audio processor of NEXUSWAVE-AUDIO-DSP can be put before the pre-emphasis of the audio chain (`processor` in `config/audio_input.conf`), off by default.
- The node can publish the readings of its audio chain over MQTT, off by default (`mqtt readings <ms>` on the serial port): `audio/mpx/status` (level of the composite, clock drift, packet loss, buffer fill) and the status of the chain on `chain`, only while its audio port is open. Tried with synthetic packets and a double of the client on a PC; not on a broker or a board.
- Common base copied from NEXUSWAVE-FIRMWARE: the MQTT link can publish the readings of a node.
- Common base copied from NEXUSWAVE-FIRMWARE: a package sent to the node arrives through the web panel (HTTPS, signed in) and the plain HTTP port 80 is gone; the address of the broker (`mqtt_uri`) is changed on the serial port only.
- Common base copied from NEXUSWAVE-FIRMWARE: a web panel over HTTPS, off by default, with a password set on the serial port and no factory password (status, settings, pin map, restart, eight languages), and the pin map of the board with every pin marked as not confirmed. Compiled, not run on a board.
- MQTT link of the common base (copied from NEXUSWAVE-FIRMWARE): capabilities, heartbeat and health reports, and orders checked (topic, envelope, destination, time limit), carried out once and answered with `ack`, `nack`, `done` or `failed`. TLS and an account are required unless `mqtt plaintext 1` or `mqtt anonymous 1` (serial port). New setting `ntp_server`, empty by default. The ESP32 client has not run on a board.
- The node takes `identify` and `restart`; its health report says that there is no audio output. The status of the chain is not published from the chip yet.
- Common base of the nodes, copied from NEXUSWAVE-FIRMWARE: a node can add its own commands to the serial console.
- The project manifest and the texts of the README files (eight languages) describe what the repository does today in place of calling it a skeleton.
- README (eight languages): the quick facts give the number of automated tests. The list of repositories includes NEXUSWAVE-IOS.
- README (eight languages): the RDS settings sent from Studio, the chain on a computer and the number of automated tests.

## [0.0.3] - Audio over IP receive chain and node firmware

- README in eight languages brought up to date with what is on `main`, generated from NEXUSWAVE-DOCS.

### Added

- Protection of the received stream (`core/stream_protection.hpp`, off by default): two network paths that carry the same stream are merged and the first copy of each packet is used; late packets are put back in order; lost ones are rebuilt from parity packets over rows and columns (`core/fec.hpp`, a format of this project); what cannot be had within `reorder_wait_ms` is counted as lost and concealed with silence. See `docs/ROBUSTNESS.md`.
- Seeded simulation of a bad network with its measured figures (`tests/test_impairments.cpp`): loss, bursts, reordering, duplicates, a path that dies and a sender clock that drifts. Simulation on a PC only; nothing has been tried on hardware.
- The second UDP path, the accepted sender (`udp_source`) and the settings of the protection in `config/audio_input.conf`.

### Changed

- Unsafe network settings are refused: public, multicast and broadcast addresses, ports below 1024, and `0.0.0.0` unless `udp_any_interface = on`. Datagrams whose sender is not a loopback, private or link-local address are dropped and counted. A file that had `udp_bind = 0.0.0.0` now needs `udp_any_interface = on`.
- The clock recovery measures the audio held once for packets that are handed over together, so waiting for a lost packet does not disturb the speed correction.
- The copy of NEXUSWAVE-AUDIO-DSP is refreshed (audio processor with named profiles and meters, updated peak limiter); the node does not use the processor yet.

- Screenshots in the eight READMEs, taken from the running software (`docs/screenshots/`); the captions say where the data comes from. The `Screenshots` workflow of NEXUSWAVE-DOCS takes them again.

### Added

- The common base of the nodes, copied from NEXUSWAVE-FIRMWARE: settings that are kept, identity and status, signed updates by direct package or from GitHub (both off by default) and rollback, with tests on a simulated node (`docs/NODE_BASICS.md`). Nothing has been tried on hardware.
- Build workflow that packs the ESP32-P4 images unsigned, one per chip revision family (not run on a board).
- Waveshare ESP32-P4-ETH: Ethernet through its IP101 PHY with DHCP or a fixed address, settings changed on the serial port, a self-test that needs the PHY to answer, and the two ways of updating wired in (both off by default). Steps to write the board in `docs/FLASHING.md`. Not tried on the board.
- The audio chain is put together (`core/audio_chain.hpp`): the RTP packets go through the input from the network and the buffer that follows the clock drift, then the rate conversion, into the real MPX generator of the locked library copy. One thread may receive while another renders; before the audio arrives, and when the stream stops, the pilot and the RDS stay on air.
- UDP input of the RTP packets (`core/udp_input.hpp`, plain BSD sockets, never blocking), off by default and bound to the loopback unless another address is set. Its settings and those of the stream are in `config/audio_input.conf`, read by `core/audio_input_config.hpp`.
- Host tests of the whole chain with synthetic RTP packets, also sent through a real UDP socket on the loopback (`tests/test_audio_chain.cpp`). Nothing has been tried on hardware.
- The firmware starts the chain: the buffer and the MPX generator run on the chip and the composite is thrown away (there is no output of audio or RF). The audio port stays closed until the setting `audio_listen` is `1`, and the log gives the share of real time the computing takes.
- The copy of NEXUSWAVE-AUDIO-DSP is refreshed (RDS alternative frequencies and clock time).

## [0.0.2] - First release

- The firmware did not build: `sdkconfig.defaults` now declares 8 MB of flash, the smallest size that holds the partition table (the board is not chosen yet).

- Manual build workflow (`.github/workflows/firmware-build.yml`): the ESP32-P4 application and complete images, with `SHA256SUMS`, a build manifest and a build-provenance attestation. It signs and publishes nothing; the images have not run on a board.

- The repository structure figure lists the folders the repository has now.
### Added

- The copy of the firmware base is updated: a topic is now refused (empty) when the node identifier or the channel holds `+`, `#` or a control character. A test checks that the chain topic is still built and that those characters are refused.
- Tests of the limits and faults of the core (`tests/test_limits_and_faults.cpp`): the timeout edge, the priority and the recovery of the source supervisor, the value on each side of every limit of the stream buffer and RTP settings (including settings that are not a number), a refused setting that keeps the previous one, and the sizes of an RTP datagram (empty payload, padding and extension that end exactly at the end or one byte beyond). Simulation on a PC only.
- READMEs regenerated from the shared source: the description now also mentions the publication of the audio chain status that a node makes over MQTT.
- Publication of the audio chain status over MQTT as a model that needs no network (`core/chain_publisher.hpp`, `config/chain.conf`): topic `nexuswave/<node_id>/chain`, QoS 1, retained, the JSON of the chain status, one message every `chain_period_ms` (250 to 60000, default 1000, a setting of the file together with `chain_publish`, off by default, and `node_id`). The MQTT client is an interface that the caller gives; a status of another node or one the contract would refuse is not sent, and a client that does not take the message is counted and tried again at the next period. Tried only with a double of the client in simulation on a PC (`tests/test_chain_publisher.cpp`); the payloads it sends are checked against the server schema. No real broker and nothing tried on hardware.
- The chain status is filled from the real peak limiter and from the level measured on the composite (`ChainMeter` in `core/chain_status.hpp`): the level is the highest absolute value that the generator wrote since the last status, and the limiter is active when its gain was lowered for at least one sample since then.
- Status of the audio chain that the node would publish (`core/chain_status.hpp`, the model and its JSON are those of the locked copy of the library): the fields of the chain status of the server contract (level in dBFS, clock drift in ppm, RTP received, lost and reordered, peak limiter enabled and active, RDS programme identification and name), a check that refuses what the contract would refuse, its JSON text written without the locale, and `make_chain_status`, which fills it from the RTP counters, the speed correction of the stream buffer and the state of the limiter. Checked on a PC against a copy of the server schema kept in `tests/contract` with its digest (`tests/test_chain_status.cpp`, `tests/test_chain_contract.py`).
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
# Changelog

## [Unreleased]

- Web panel of the node: every password field has a button that shows what is typed and hides it again.

- Common base copied from NEXUSWAVE-FIRMWARE: the node has the settings `power_fallback` and `power_fallback_delay_s` (used by a node that controls a transmitter) and the web panel has their texts in eight languages. Host tests only.
- The locked copy of NEXUSWAVE-AUDIO-DSP is refreshed: the audio low-pass filter and the composite clipper use less processor time with the same output, bit for bit (checked on a PC).

## [0.0.6] - Network audio switches, traffic messages and emergency warnings

- The locked copy of NEXUSWAVE-AUDIO-DSP is refreshed: an emergency alarm or test ends by itself after `ews_max_min` minutes of RDS on air (30 as delivered, 0 sets no limit). Tried on a PC only.

- Traffic messages (TMC) and emergency warnings (EWS): the locked copy of NEXUSWAVE-AUDIO-DSP is refreshed, so the RDS settings sent to the node or the chain take their keys; both off as delivered, and a restart never brings a warning back. Tried on a PC only, with no receiver.

- Common base copied from NEXUSWAVE-FIRMWARE: the settings of the web panel are grouped by area (the audio on the network among them) with names in eight languages, and everything that is on or off is chosen from a list. Tried on a PC, not on a board.
- Common base updated to the one of the other nodes: the web panel also switches the simulation and shows lists of names as they are sent.

## [0.0.5] - AES67 and a new broker port for the FM chain

- `deploy/install_chain.py --link-studio`: its broker now listens on 127.0.0.1:18885 (18883 is used by other software that may share the computer), and nothing is changed when the port is taken. A link made by an earlier version is moved to the new port.
- README (eight languages): the sections on what the repository does today and the number of automated tests are up to date.
- CI: a push starts the workflows only on `main`, so a pull request is no longer checked twice.
- Network audio input: a PTPv2 follower in software, a link offset, RTCP receiver reports, announced descriptions (SAP), two paths of a duplicated stream, and switches for all of them in the serial port and the web panel (empty as delivered). Fades of 1 ms when the buffer runs dry or starts again, which leaves far fewer clipped samples at those points (in simulation; not none). Software timestamps: not the accuracy of hardware PTP. Host tests and the loopback only, not on a board or with AES67 equipment.
- Firmware base updated: readings and alarms of the node over MQTT and in the web panel (see NEXUSWAVE-FIRMWARE).
- Network audio input, toward AES67 (without PTP): multicast groups of 239.0.0.0/8 (switch `multicast`, off), a reader of SDP descriptions (`mpx_chain --sdp`), streams of up to 8 channels of which the first two are played, and the interarrival jitter of the arrivals (switch `jitter_stats`). Tried on the loopback and in host tests, not with AES67 equipment or on a board.
- Firmware: room for 64 waiting datagrams and 128 read per block, so that packets of 1 ms or less are not dropped, and the audio port is tried again when the network is not up yet. Not run on a board.

## [0.0.4] - Whole FM chain on a computer and level meters

- Level meters of the simulated chain: while linked to the server it publishes its status every `meters_ms` marked as simulated, with peak and RMS of the input left and right, silence, clipped samples, and the deviation, pilot and RDS read back from the composite by a locked copy of the analyser of NEXUSWAVE-NODE-MONITOR. The journal shows the input levels. Contract copy updated.
- The node and the chain on a computer take the order `rds.apply` of NEXUSWAVE-STUDIO: the RDS settings are checked with the rules of the DSP library, put in use in the modulator and kept for the next start (the settings store on the chip, a file on a computer). Tried with host tests and a double of the client and of the broker; not on a board.
- The modulator is given the time only from a synchronised clock, so the clock time group (4A) goes on air only then; the chain has the key `rds_clock`.
- `deploy/install_chain.py`: the service is left stopped and does not start with the computer; `--check` also answers for a stopped one. `--link-studio` runs a broker of its own on the loopback and sets NEXUSWAVE-SERVER to it when it has none, and `--unlink-studio` undoes it.
- The copy of NEXUSWAVE-AUDIO-DSP is refreshed to its single RDS engine: groups 14A and 14B, scrolling name, and RadioText in every second group when there is no other network to announce. The status of the chain says the programme identification and name in use.
- The whole chain can be run on a computer or a compute module (`tools/mpx_chain.cpp`): a tone, a WAV or raw audio file or an RTP stream, the audio processor, stereo and RDS, and the composite to the standard output, a file or a 192 kHz sound device. `deploy/install_chain.py` installs it as a service with NEXUSWAVE-NODE-MONITOR measuring it. No output is used as delivered, everything it reports is marked as simulated, and no transmitter is involved. Tried in simulation on a PC; not on a compute module or with a sound device. See `docs/CHAIN.md`.
- The audio processor of NEXUSWAVE-AUDIO-DSP can be put before the pre-emphasis of the audio chain (`processor` in `config/audio_input.conf`), off by default.
- The node can publish the readings of its audio chain over MQTT, off by default (`mqtt readings <ms>` on the serial port): `audio/mpx/status` (level of the composite, clock drift, packet loss, buffer fill) and the status of the chain on `chain`, only while its audio port is open. Tried with synthetic packets and a double of the client on a PC; not on a broker or a board.
- Common base copied from NEXUSWAVE-FIRMWARE: the MQTT link can publish the readings of a node.
- Common base copied from NEXUSWAVE-FIRMWARE: a package sent to the node arrives through the web panel (HTTPS, signed in) and the plain HTTP port 80 is gone; the address of the broker (`mqtt_uri`) is changed on the serial port only.
- Common base copied from NEXUSWAVE-FIRMWARE: a web panel over HTTPS, off by default, with a password set on the serial port and no factory password (status, settings, pin map, restart, eight languages), and the pin map of the board with every pin marked as not confirmed. Compiled, not run on a board.
- MQTT link of the common base (copied from NEXUSWAVE-FIRMWARE): capabilities, heartbeat and health reports, and orders checked (topic, envelope, destination, time limit), carried out once and answered with `ack`, `nack`, `done` or `failed`. TLS and an account are required unless `mqtt plaintext 1` or `mqtt anonymous 1` (serial port). New setting `ntp_server`, empty by default. The ESP32 client has not run on a board.
- The node takes `identify` and `restart`; its health report says that there is no audio output. The status of the chain is not published from the chip yet.
- Common base of the nodes, copied from NEXUSWAVE-FIRMWARE: a node can add its own commands to the serial console.
- The project manifest and the texts of the README files (eight languages) describe what the repository does today in place of calling it a skeleton.
- README (eight languages): the quick facts give the number of automated tests. The list of repositories includes NEXUSWAVE-IOS.
- README (eight languages): the RDS settings sent from Studio, the chain on a computer and the number of automated tests.

## [0.0.3] - Audio over IP receive chain and node firmware

- README in eight languages brought up to date with what is on `main`, generated from NEXUSWAVE-DOCS.

### Added

- Protection of the received stream (`core/stream_protection.hpp`, off by default): two network paths that carry the same stream are merged and the first copy of each packet is used; late packets are put back in order; lost ones are rebuilt from parity packets over rows and columns (`core/fec.hpp`, a format of this project); what cannot be had within `reorder_wait_ms` is counted as lost and concealed with silence. See `docs/ROBUSTNESS.md`.
- Seeded simulation of a bad network with its measured figures (`tests/test_impairments.cpp`): loss, bursts, reordering, duplicates, a path that dies and a sender clock that drifts. Simulation on a PC only; nothing has been tried on hardware.
- The second UDP path, the accepted sender (`udp_source`) and the settings of the protection in `config/audio_input.conf`.

### Changed

- Unsafe network settings are refused: public, multicast and broadcast addresses, ports below 1024, and `0.0.0.0` unless `udp_any_interface = on`. Datagrams whose sender is not a loopback, private or link-local address are dropped and counted. A file that had `udp_bind = 0.0.0.0` now needs `udp_any_interface = on`.
- The clock recovery measures the audio held once for packets that are handed over together, so waiting for a lost packet does not disturb the speed correction.
- The copy of NEXUSWAVE-AUDIO-DSP is refreshed (audio processor with named profiles and meters, updated peak limiter); the node does not use the processor yet.

- Screenshots in the eight READMEs, taken from the running software (`docs/screenshots/`); the captions say where the data comes from. The `Screenshots` workflow of NEXUSWAVE-DOCS takes them again.

### Added

- The common base of the nodes, copied from NEXUSWAVE-FIRMWARE: settings that are kept, identity and status, signed updates by direct package or from GitHub (both off by default) and rollback, with tests on a simulated node (`docs/NODE_BASICS.md`). Nothing has been tried on hardware.
- Build workflow that packs the ESP32-P4 images unsigned, one per chip revision family (not run on a board).
- Waveshare ESP32-P4-ETH: Ethernet through its IP101 PHY with DHCP or a fixed address, settings changed on the serial port, a self-test that needs the PHY to answer, and the two ways of updating wired in (both off by default). Steps to write the board in `docs/FLASHING.md`. Not tried on the board.
- The audio chain is put together (`core/audio_chain.hpp`): the RTP packets go through the input from the network and the buffer that follows the clock drift, then the rate conversion, into the real MPX generator of the locked library copy. One thread may receive while another renders; before the audio arrives, and when the stream stops, the pilot and the RDS stay on air.
- UDP input of the RTP packets (`core/udp_input.hpp`, plain BSD sockets, never blocking), off by default and bound to the loopback unless another address is set. Its settings and those of the stream are in `config/audio_input.conf`, read by `core/audio_input_config.hpp`.
- Host tests of the whole chain with synthetic RTP packets, also sent through a real UDP socket on the loopback (`tests/test_audio_chain.cpp`). Nothing has been tried on hardware.
- The firmware starts the chain: the buffer and the MPX generator run on the chip and the composite is thrown away (there is no output of audio or RF). The audio port stays closed until the setting `audio_listen` is `1`, and the log gives the share of real time the computing takes.
- The copy of NEXUSWAVE-AUDIO-DSP is refreshed (RDS alternative frequencies and clock time).

## [0.0.2] - First release

- The firmware did not build: `sdkconfig.defaults` now declares 8 MB of flash, the smallest size that holds the partition table (the board is not chosen yet).

- Manual build workflow (`.github/workflows/firmware-build.yml`): the ESP32-P4 application and complete images, with `SHA256SUMS`, a build manifest and a build-provenance attestation. It signs and publishes nothing; the images have not run on a board.

- The repository structure figure lists the folders the repository has now.
### Added

- The copy of the firmware base is updated: a topic is now refused (empty) when the node identifier or the channel holds `+`, `#` or a control character. A test checks that the chain topic is still built and that those characters are refused.
- Tests of the limits and faults of the core (`tests/test_limits_and_faults.cpp`): the timeout edge, the priority and the recovery of the source supervisor, the value on each side of every limit of the stream buffer and RTP settings (including settings that are not a number), a refused setting that keeps the previous one, and the sizes of an RTP datagram (empty payload, padding and extension that end exactly at the end or one byte beyond). Simulation on a PC only.
- READMEs regenerated from the shared source: the description now also mentions the publication of the audio chain status that a node makes over MQTT.
- Publication of the audio chain status over MQTT as a model that needs no network (`core/chain_publisher.hpp`, `config/chain.conf`): topic `nexuswave/<node_id>/chain`, QoS 1, retained, the JSON of the chain status, one message every `chain_period_ms` (250 to 60000, default 1000, a setting of the file together with `chain_publish`, off by default, and `node_id`). The MQTT client is an interface that the caller gives; a status of another node or one the contract would refuse is not sent, and a client that does not take the message is counted and tried again at the next period. Tried only with a double of the client in simulation on a PC (`tests/test_chain_publisher.cpp`); the payloads it sends are checked against the server schema. No real broker and nothing tried on hardware.
- The chain status is filled from the real peak limiter and from the level measured on the composite (`ChainMeter` in `core/chain_status.hpp`): the level is the highest absolute value that the generator wrote since the last status, and the limiter is active when its gain was lowered for at least one sample since then.
- Status of the audio chain that the node would publish (`core/chain_status.hpp`, the model and its JSON are those of the locked copy of the library): the fields of the chain status of the server contract (level in dBFS, clock drift in ppm, RTP received, lost and reordered, peak limiter enabled and active, RDS programme identification and name), a check that refuses what the contract would refuse, its JSON text written without the locale, and `make_chain_status`, which fills it from the RTP counters, the speed correction of the stream buffer and the state of the limiter. Checked on a PC against a copy of the server schema kept in `tests/contract` with its digest (`tests/test_chain_status.cpp`, `tests/test_chain_contract.py`).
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

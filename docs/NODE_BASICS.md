# What this node has from the common base

Settings that are kept, identity and status, signed updates (direct package and GitHub, both off by default) and rollback, copied from NEXUSWAVE-FIRMWARE (`firmware_base.lock`; change them there). The keys and the format are described in `docs/NODE_BASICS.md` of that repository.

The build workflow makes the images of the Waveshare ESP32-P4-ETH without signing them: Ethernet by DHCP or a fixed address, a serial console for the settings and the two ways of updating. Nothing has been tried on real hardware. Steps to write the board: `docs/FLASHING.md`.

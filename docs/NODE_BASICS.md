# What this node has from the common base

Settings that are kept, identity and status, signed updates (direct package and GitHub, both off by default) and rollback, copied from NEXUSWAVE-FIRMWARE (`firmware_base.lock`; change them there). The keys and the format are described in `docs/NODE_BASICS.md` of that repository.

The build workflow makes the ESP32-P4 image without signing it. The board is not chosen: no network is brought up, no port is opened and nothing has been tried on real hardware.

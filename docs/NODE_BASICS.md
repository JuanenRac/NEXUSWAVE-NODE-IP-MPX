# What this node has from the common base

Settings that are kept, identity and status, signed updates (direct package and GitHub, both off by default) and rollback, copied from NEXUSWAVE-FIRMWARE (`firmware_base.lock`; change them there). The keys and the format are described in `docs/NODE_BASICS.md` of that repository.

The build workflow makes the images of the Waveshare ESP32-P4-ETH without signing them: Ethernet by DHCP or a fixed address, a serial console for the settings and the two ways of updating. There is also a web panel over HTTPS (status, settings, pin map, signed update, restart; the address of the broker only on the serial port; no plain HTTP port), off by default and only with a password set on the serial port (`panel password <secret>`, then `set web_panel 1`); no request of it switches RF on. Nothing has been tried on real hardware. Steps to write the board: `docs/FLASHING.md`.
